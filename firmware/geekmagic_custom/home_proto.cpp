#include "home_proto.h"
#include <Arduino.h>
#include <bearssl/bearssl.h>
#include <stdio.h>
#include <string.h>

// AES, SHA-256 i MD5 pochodzą z BearSSL, które i tak jest w firmware (HTTPS). Używamy tych samych
// wersji co TLS (br_aes_ct), żeby nie dołączać kolejnych; ECB i GCM są zbudowane na szyfrowaniu bloku.
namespace {

// ---------------------------------------------------------------- kryptografia

// CBC; iv == nullptr: każdy blok osobno z zerowym IV, czyli ECB.
void aes(const uint8_t key[16], const uint8_t* iv, uint8_t* d, size_t n, bool enc) {
  uint8_t v[16];
  if (iv) memcpy(v, iv, 16);
  const size_t step = iv ? n : 16;
  if (enc) {
    br_aes_ct_cbcenc_keys k;
    br_aes_ct_cbcenc_init(&k, key, 16);
    for (size_t i = 0; i < n; i += step) {
      if (!iv) memset(v, 0, 16);
      br_aes_ct_cbcenc_run(&k, v, d + i, step);
    }
  } else {
    br_aes_ct_cbcdec_keys k;
    br_aes_ct_cbcdec_init(&k, key, 16);
    for (size_t i = 0; i < n; i += step) {
      if (!iv) memset(v, 0, 16);
      br_aes_ct_cbcdec_run(&k, v, d + i, step);
    }
  }
}

uint32_t be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
void put32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; i++) p[i] = v >> (24 - 8 * i);
}

// GHASH: y = (y ^ blok) * h; mnożenie bit po bicie (pakiety mają najwyżej kilkaset bajtów).
void ghash(uint32_t y[4], const uint32_t h[4], const uint8_t* d, size_t n) {
  for (size_t o = 0; o < n; o += 16) {
    uint8_t b[16] = {};
    memcpy(b, d + o, n - o < 16 ? n - o : 16);
    uint32_t z[4] = {}, v[4];
    for (int i = 0; i < 4; i++) {
      y[i] ^= be32(b + 4 * i);
      v[i] = h[i];
    }
    for (int i = 0; i < 128; i++) {
      if (y[i >> 5] >> (31 - (i & 31)) & 1)
        for (int j = 0; j < 4; j++) z[j] ^= v[j];
      const uint32_t lsb = v[3] & 1;
      for (int j = 3; j > 0; j--) v[j] = v[j] >> 1 | v[j - 1] << 31;
      v[0] = v[0] >> 1 ^ (lsb ? 0xE1000000UL : 0);
    }
    memcpy(y, z, sizeof z);
  }
}

// AES-128-GCM w miejscu; tag: wynik (wywołujący porównuje go przy odszyfrowywaniu).
void gcm(const uint8_t key[16], const uint8_t iv[12], const uint8_t* aad, size_t aadLen, uint8_t* d, size_t n,
         uint8_t tag[16], bool enc) {
  uint8_t b[16] = {};
  aes(key, nullptr, b, 16, true);
  uint32_t h[4], y[4] = {};
  for (int i = 0; i < 4; i++) h[i] = be32(b + 4 * i);
  ghash(y, h, aad, aadLen);
  if (!enc) ghash(y, h, d, n);
  for (size_t o = 0; o < n; o += 16) {
    memcpy(b, iv, 12);
    put32(b + 12, 2 + o / 16);
    aes(key, nullptr, b, 16, true);
    for (size_t i = 0; i < 16 && o + i < n; i++) d[o + i] ^= b[i];
  }
  if (enc) ghash(y, h, d, n);
  uint8_t len[16] = {};
  put32(len + 4, aadLen * 8);
  put32(len + 12, n * 8);
  ghash(y, h, len, 16);
  memcpy(b, iv, 12);
  put32(b + 12, 1);
  aes(key, nullptr, b, 16, true);
  for (int i = 0; i < 4; i++) put32(tag + 4 * i, y[i] ^ be32(b + 4 * i));
}

void hmac(const uint8_t key[16], const void* d, size_t n, uint8_t out[32]) {
  br_hmac_key_context kc;
  br_hmac_context c;
  br_hmac_key_init(&kc, &br_sha256_vtable, key, 16);
  br_hmac_init(&c, &kc, 0);
  br_hmac_update(&c, d, n);
  br_hmac_out(&c, out);
}

void md5(uint8_t out[16], const void* a, size_t an, const void* b = nullptr, size_t bn = 0, const void* c = nullptr,
         size_t cn = 0) {
  br_md5_context m;
  br_md5_init(&m);
  br_md5_update(&m, a, an);
  if (b) br_md5_update(&m, b, bn);
  if (c) br_md5_update(&m, c, cn);
  br_md5_out(&m, out);
}

uint32_t crc32(const uint8_t* d, size_t n) {
  uint32_t c = 0xFFFFFFFFUL;
  while (n--) {
    c ^= *d++;
    for (int i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xEDB88320UL : 0);
  }
  return ~c;
}

// Dopełnienie PKCS#7: zwraca nową długość.
size_t pad(uint8_t* d, size_t n) {
  const uint8_t p = 16 - n % 16;
  memset(d + n, p, p);
  return n + p;
}
// Długość bez dopełnienia; SIZE_MAX = dopełnienie błędne (zły klucz). Za treścią zostaje zero.
size_t unpad(uint8_t* d, size_t n) {
  const uint8_t p = n ? d[n - 1] : 0;
  if (p < 1 || p > 16 || n % 16) return SIZE_MAX;
  for (size_t i = n - p; i < n; i++)
    if (d[i] != p) return SIZE_MAX;
  d[n - p] = 0;
  return n - p;
}

size_t b64Encode(char* out, const uint8_t* d, size_t n) {
  static const char ABC[] PROGMEM = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  size_t o = 0;
  for (size_t i = 0; i < n; i += 3) {
    const uint32_t v = (uint32_t)d[i] << 16 | (i + 1 < n ? d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
    for (int j = 0; j < 4; j++)
      out[o++] = i + j > n ? '=' : (char)pgm_read_byte(ABC + (v >> (18 - 6 * j) & 63));
  }
  out[o] = 0;
  return o;
}
// Do pierwszego cudzysłowu; out może być tym samym buforem co wejście.
size_t b64Decode(uint8_t* out, const char* s, size_t cap) {
  uint32_t v = 0;
  int bits = 0;
  size_t n = 0;
  for (; *s && *s != '"'; s++) {
    int c;
    if (*s >= 'A' && *s <= 'Z') c = *s - 'A';
    else if (*s >= 'a' && *s <= 'z') c = *s - 'a' + 26;
    else if (*s >= '0' && *s <= '9') c = *s - '0' + 52;
    else if (*s == '+') c = 62;
    else if (*s == '/') c = 63;
    else continue;  // '=' oraz '\' z zapisu "\/"
    v = v << 6 | c;
    if ((bits += 6) >= 8) {
      bits -= 8;
      if (n >= cap) break;
      out[n++] = v >> bits;
    }
  }
  return n;
}

bool startsP(const char* s, PGM_P p) { return !strncmp_P(s, p, strlen_P(p)); }

const char* skipWs(const char* p) {
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
  return p;
}
// Miejsce za wartością JSON (napis, liczba, obiekt albo tablica).
const char* skipValue(const char* p) {
  int depth = 0;
  for (; *p; p++) {
    if (*p == '"') {
      for (p++; *p && *p != '"'; p++)
        if (*p == '\\' && p[1]) p++;
      if (!*p) return p;
    } else if (*p == '{' || *p == '[') {
      depth++;
    } else if (*p == '}' || *p == ']') {
      if (!depth) return p;
      depth--;
    } else if (*p == ',' && !depth) {
      return p;
    }
  }
  return p;
}

}  // namespace

namespace HomeProto {

// ---------------------------------------------------------------- JSON

const char* jsonFind(const char* js, PGM_P key) {
  const size_t k = strlen_P(key);
  for (const char* p = js; (p = strchr(p, '"')); p++) {
    if (strncmp_P(p + 1, key, k) || p[1 + k] != '"') continue;
    const char* v = skipWs(p + k + 2);
    if (*v == ':') return skipWs(v + 1);
  }
  return nullptr;
}

bool jsonText(const char* v, char* out, size_t cap) {
  if (cap) out[0] = 0;
  if (!v || *v != '"') return false;
  size_t n = 0;
  for (v++; *v && *v != '"' && n + 1 < cap; v++) {
    if (*v == '\\' && v[1]) v++;
    out[n++] = *v;
  }
  out[n] = 0;
  utf8Cut(out);
  return true;
}

long jsonInt(const char* v, long def) {
  if (!v) return def;
  if (*v == 't') return 1;
  if (*v == 'f') return 0;
  const bool neg = *v == '-';
  if (neg) v++;
  if (*v < '0' || *v > '9') return def;
  long n = 0;
  for (int i = 0; *v >= '0' && *v <= '9' && i < 9; v++, i++) n = n * 10 + (*v - '0');
  return neg ? -n : n;
}

// ---------------------------------------------------------------- Tuya

namespace {
const size_t VER_HDR = 15;  // "3.x" i 12 bajtów
bool noHeader(uint8_t cmd) {
  return cmd == TC_QUERY || cmd == TC_QUERY_NEW || cmd == TC_UPDATE_DPS || (cmd >= TC_NEG_START && cmd <= TC_NEG_FINISH);
}
bool isVer(const uint8_t* d, size_t n) { return n >= VER_HDR && d[0] == '3' && d[1] == '.' && d[2] >= '3' && d[2] <= '5'; }
}  // namespace

void tuyaUdpKey(uint8_t key[16]) {
  char s[17];
  strcpy_P(s, PSTR("yGAdlopoPVldABfn"));
  md5(key, s, 16);
}

size_t tuyaSeal(uint8_t* out, size_t cap, uint8_t ver, const uint8_t key[16], uint32_t seq, uint8_t cmd,
                const void* data, size_t len, const uint8_t iv[12]) {
  if (cap < len + VER_HDR + 16 + 18 + 12 + 36) return 0;
  const bool v35 = ver >= 35, header = !noHeader(cmd) && cmd != TC_DISCOVER;
  const size_t head = v35 ? 18 : 16;
  uint8_t* body = out + head + (v35 ? 12 : 0);
  size_t n = 0;
  // 3.3: nagłówek wersji przed szyfrogramem; 3.4 i 3.5: szyfrowany razem z treścią.
  if (header) {
    memset(body, 0, VER_HDR);
    body[0] = '3';
    body[1] = '.';
    body[2] = '0' + ver % 10;
    n = VER_HDR;
  }
  memcpy(body + n, data, len);
  memset(out, 0, head);
  put32(out, v35 ? 0x6699 : 0x55AA);
  put32(out + (v35 ? 6 : 4), seq);
  put32(out + (v35 ? 10 : 8), cmd);
  if (v35) {
    n += len;
    put32(out + 14, 12 + n + 16);
    memcpy(out + head, iv, 12);
    gcm(key, iv, out + 4, 14, body, n, body + n, true);
    put32(body + n + 16, 0x9966);
    return head + 12 + n + 20;
  }
  const size_t start = ver == 34 ? 0 : n;
  const size_t enc = pad(body + start, n - start + len);
  aes(key, nullptr, body + start, enc, true);
  n = start + enc;
  const size_t check = ver == 34 ? 32 : 4;
  put32(out + 12, n + check + 4);
  if (ver == 34) hmac(key, out, head + n, body + n);
  else put32(body + n, crc32(out, head + n));
  put32(body + n + check, 0xAA55);
  return head + n + check + 4;
}

int tuyaOpen(uint8_t* buf, size_t n, uint8_t ver, const uint8_t key[16], TuyaFrame& f) {
  if (n < 16) return FRAME_MORE;
  const uint32_t prefix = be32(buf);
  const bool v35 = prefix == 0x6699;
  if (!v35 && prefix != 0x55AA) return FRAME_BAD;
  const size_t head = v35 ? 18 : 16;
  if (n < head) return FRAME_MORE;
  const uint32_t len = be32(buf + head - 4);
  if (len > 4096) return FRAME_BAD;
  const size_t total = head + len + (v35 ? 4 : 0);  // w 3.5 długość nie obejmuje końcówki
  if (n < total) return FRAME_MORE;
  if (len < (v35 ? 28 : 8) || be32(buf + total - 4) != (v35 ? 0x9966 : 0xAA55)) return FRAME_BAD;
  f.cmd = be32(buf + head - 8);
  uint8_t* d = buf + head;
  size_t m;
  if (v35) {
    m = len - 28;
    uint8_t tag[16];
    gcm(key, d, buf + 4, 14, d + 12, m, tag, false);
    d += 12;
    if (memcmp(tag, d + m, 16)) return FRAME_KEY;
    d[m] = 0;
  } else {
    const size_t check = ver == 34 ? 32 : 4;
    if (len < check + 4) return FRAME_BAD;
    m = len - check - 4;
    if (ver == 34) {
      uint8_t h[32];
      hmac(key, buf, head + m, h);
      if (memcmp(h, d + m, 32)) return FRAME_KEY;
    } else if (crc32(buf, head + m) != be32(d + m)) {
      return FRAME_BAD;
    }
    // Przed szyfrogramem: nic, kod wyniku (4 B), nagłówek wersji (15 B) albo oba.
    size_t skip = m % 16;
    if (skip != 0 && skip != 4 && !(skip == 15 && isVer(d, m)) && !(skip == 3 && m >= 4 && isVer(d + 4, m - 4))) return FRAME_BAD;
    if (skip == 3) skip = 19;
    d += skip;
    m -= skip;
    if (m) {
      aes(key, nullptr, d, m, false);
      m = unpad(d, m);
      if (m == SIZE_MAX) return FRAME_KEY;
    } else {
      d[0] = 0;  // sama odpowiedź „przyjęto” (nadpisuje sumę kontrolną, już sprawdzoną)
    }
  }
  // Wewnątrz 3.4/3.5: kod wyniku (tylko 3.5) i nagłówek wersji.
  if (v35 && m >= 4 && !d[0] && !d[1] && f.cmd != TC_NEG_RESP) d += 4, m -= 4;
  if (v35 && f.cmd == TC_NEG_RESP && m >= 52) d += 4, m -= 4;
  if (isVer(d, m)) d += VER_HDR, m -= VER_HDR;
  f.data = (char*)d;
  f.len = m;
  return total;
}

bool tuyaSession(uint8_t ver, const uint8_t key[16], const uint8_t nonce[16], const uint8_t* resp, size_t len,
                 uint8_t finish[32], uint8_t session[16]) {
  if (len < 48) return false;
  hmac(key, nonce, 16, finish);
  if (memcmp(finish, resp + 16, 32)) return false;
  hmac(key, resp, 16, finish);
  for (int i = 0; i < 16; i++) session[i] = nonce[i] ^ resp[i];
  if (ver == 34) {
    aes(key, nullptr, session, 16, true);
  } else {
    uint8_t tag[16];
    gcm(key, nonce, nullptr, 0, session, 16, tag, true);
  }
  return true;
}

bool tuyaState(const char* js, TuyaState& s) {
  s.on = s.total = 0;
  s.power = -1;
  const char* p = jsonFind(js, PSTR("dps"));
  if (!p || *p != '{') return false;
  p = skipWs(p + 1);
  while (*p == '"') {
    const long id = jsonInt(p + 1, 0);
    const char* v = strchr(p + 1, ':');
    if (!v) break;
    v = skipWs(v + 1);
    // Gniazda i listwy: 1-6; światła: 20 (w gniazdach 20 to napięcie - liczba). Moc: 19.
    if ((*v == 't' || *v == 'f') && ((id >= 1 && id <= 6) || id == 20)) {
      s.total++;
      s.on += *v == 't';
    } else if (id == 19) {
      s.power = jsonInt(v, -1);
    }
    p = skipValue(v);
    if (*p != ',') break;
    p = skipWs(p + 1);
  }
  return s.total > 0;
}

// ---------------------------------------------------------------- Gree

namespace {
void greeKey(uint8_t ver, uint8_t key[17]) {
  strcpy_P((char*)key, ver == 2 ? PSTR("{yxAHAY_Lm6pbC/<") : PSTR("a3K8Bx%2r8Y7#xDh"));
}
void greeGcm(const uint8_t* key, uint8_t* d, size_t n, uint8_t tag[16], bool enc) {
  uint8_t c[25];  // stały IV (12 B) i dane uwierzytelniane (13 B) z protokołu
  memcpy_P(c, PSTR("\x54\x40\x78\x44\x49\x67\x5a\x51\x6c\x5e\x63\x13qualcomm-test"), sizeof c);
  gcm(key, c, c + 12, 13, d, n, tag, enc);
}
}  // namespace

size_t greeSeal(char* out, size_t cap, uint8_t ver, const uint8_t* key, const char* mac, const char* inner) {
  uint8_t gen[17], d[176], tag[16];
  size_t n = strlen(inner);
  if (n + 16 > sizeof d || cap < 2 * n + 160) return 0;
  greeKey(ver, gen);
  memcpy(d, inner, n);
  if (ver == 2) {
    greeGcm(key ? key : gen, d, n, tag, true);
  } else {
    n = pad(d, n);
    aes(key ? key : gen, nullptr, d, n, true);
  }
  size_t o = snprintf_P(out, cap, PSTR("{\"cid\":\"app\",\"i\":%d,\"t\":\"pack\",\"uid\":0,\"tcid\":\"%s\",\"pack\":\""), key ? 0 : 1, mac);
  o += b64Encode(out + o, d, n);
  if (ver == 2) {
    o += snprintf_P(out + o, cap - o, PSTR("\",\"tag\":\""));
    o += b64Encode(out + o, tag, 16);
  }
  strcpy_P(out + o, PSTR("\"}"));
  return o + 2;
}

char* greeOpen(char* pkt, size_t n, const uint8_t* key, uint8_t& ver) {
  pkt[n] = 0;
  const char* pack = jsonFind(pkt, PSTR("pack"));
  const char* t = jsonFind(pkt, PSTR("tag"));
  if (!pack || *pack != '"') return nullptr;
  uint8_t gen[17], tag[16], want[16];
  ver = t && *t == '"' && b64Decode(want, t + 1, 16) == 16 ? 2 : 1;
  greeKey(ver, gen);
  if (!key) key = gen;
  uint8_t* d = (uint8_t*)pkt;
  size_t m = b64Decode(d, pack + 1, n);
  if (ver == 2) {
    greeGcm(key, d, m, tag, false);
    if (memcmp(tag, want, 16)) return nullptr;
  } else {
    if (!m || m % 16) return nullptr;
    aes(key, nullptr, d, m, false);
  }
  d[m] = 0;  // m < n: treść w base64 jest dłuższa od danych
  char* end = strrchr(pkt, '}');
  if (pkt[0] != '{' || !end) return nullptr;
  end[1] = 0;  // za treścią bywa dopełnienie
  return pkt;
}

bool greeState(const char* js, GreeState& s) {
  s.pow = s.mode = s.set = -1;
  s.room = GreeState::ROOM_NONE;
  const char* c = jsonFind(js, PSTR("cols"));
  const char* d = jsonFind(js, PSTR("dat"));
  if (!c || !d || *c != '[' || *d != '[') return false;
  c = skipWs(c + 1);
  d = skipWs(d + 1);
  while (*c == '"') {
    const long v = jsonInt(d, -1);
    if (startsP(c, PSTR("\"Pow\""))) s.pow = v;
    else if (startsP(c, PSTR("\"Mod\""))) s.mode = v;
    else if (startsP(c, PSTR("\"SetTem\""))) s.set = v;
    // Czujnik pokojowy: zwykle °C + 40 (0 = brak czujnika), w części urządzeń wprost °C.
    else if (startsP(c, PSTR("\"TemSen\"")) && v > 0) s.room = v >= 40 ? v - 40 : v;
    c = skipValue(c);
    d = skipValue(d);
    if (*c != ',' || *d != ',') break;
    c = skipWs(c + 1);
    d = skipWs(d + 1);
  }
  return s.pow >= 0;
}

// ---------------------------------------------------------------- Xiaomi miIO

size_t miioHello(uint8_t* out) {
  memset(out, 0xFF, 32);
  put32(out, 0x21310020UL);
  return 32;
}

bool miioHelloReply(const uint8_t* pkt, size_t n, uint32_t& did, uint32_t& stamp) {
  if (n != 32 || be32(pkt) != 0x21310020UL) return false;
  did = be32(pkt + 8);
  stamp = be32(pkt + 12);
  return true;
}

namespace {
void miioKeys(const uint8_t token[16], uint8_t key[16], uint8_t iv[16]) {
  md5(key, token, 16);
  md5(iv, key, 16, token, 16);
}
}  // namespace

size_t miioSeal(uint8_t* out, size_t cap, const uint8_t token[16], uint32_t did, uint32_t stamp, const char* json) {
  size_t n = strlen(json) + 1;  // razem z końcowym zerem
  if (cap < 32 + n + 16) return 0;
  uint8_t key[16], iv[16];
  miioKeys(token, key, iv);
  memcpy(out + 32, json, n);
  n = pad(out + 32, n);
  aes(key, iv, out + 32, n, true);
  put32(out, 0x21310000UL | (uint32_t)(32 + n));
  put32(out + 4, 0);
  put32(out + 8, did);
  put32(out + 12, stamp);
  md5(out + 16, out, 16, token, 16, out + 32, n);
  return 32 + n;
}

char* miioOpen(uint8_t* pkt, size_t n, const uint8_t token[16]) {
  if (n < 48 || pkt[0] != 0x21 || pkt[1] != 0x31 || (be32(pkt) & 0xFFFF) != n) return nullptr;
  uint8_t sum[16], key[16], iv[16];
  md5(sum, pkt, 16, token, 16, pkt + 32, n - 32);
  if (memcmp(sum, pkt + 16, 16)) return nullptr;
  miioKeys(token, key, iv);
  if (n % 16) return nullptr;
  aes(key, iv, pkt + 32, n - 32, false);
  return unpad(pkt + 32, n - 32) == SIZE_MAX ? nullptr : (char*)pkt + 32;
}

// Modele i numery właściwości wg python-miio 0.5.12. Nieznany oczyszczacz: układ nowszych modeli (B);
// nieznany odkurzacz: stan i bateria pod zwyczajowymi numerami, ale bez tłumaczenia kodu stanu.
MiProfile miioProfile(const char* m) {
  const char* dot = strrchr(m, '.');
  const char* v = dot ? dot + 1 : m;
  if (strstr_P(m, PSTR(".airp"))) {
    if (startsP(m, PSTR("zhimi.airpurifier."))) {
      if (startsP(v, PSTR("ma4")) || startsP(v, PSTR("mb3")) || startsP(v, PSTR("va1")) || startsP(v, PSTR("vb2")) ||
          startsP(v, PSTR("za1")))
        return MP_AIR_A;
      if ((*v == 'v' && v[1] >= '1' && v[1] <= '7') || startsP(v, PSTR("m1")) || startsP(v, PSTR("m2")) ||
          startsP(v, PSTR("ma1")) || startsP(v, PSTR("ma2")) || startsP(v, PSTR("sa")) || startsP(v, PSTR("mc")))
        return MP_AIR_OLD;
    }
    return MP_AIR_B;
  }
  if (!strstr_P(m, PSTR(".vacuum"))) return MP_UNKNOWN;
  if (startsP(m, PSTR("rockrobo.")) || startsP(m, PSTR("roborock."))) return MP_VAC_ROBO;
  if (startsP(m, PSTR("viomi."))) return MP_VAC_VIOMI;
  if (startsP(m, PSTR("dreame."))) return startsP(v, PSTR("mc1808")) ? MP_VAC_1C : MP_VAC_DREAME;
  if (startsP(m, PSTR("roidmi."))) return MP_VAC_ROIDMI;
  if (startsP(m, PSTR("mijia.vacuum.v2"))) return MP_VAC_G1;
  return MP_VAC_OTHER;
}

namespace {
// Właściwości MIoT profilu: [0] stan / włączenie, [1] bateria / PM2.5.
bool miotProps(MiProfile p, uint8_t siid[2], uint8_t piid[2]) {
  if (p == MP_AIR_A) siid[0] = 2, piid[0] = 2, siid[1] = 3, piid[1] = 6;
  else if (p == MP_AIR_B) siid[0] = 2, piid[0] = 1, siid[1] = 3, piid[1] = 4;
  else if (p == MP_VAC_1C) siid[0] = 3, piid[0] = 2, siid[1] = 2, piid[1] = 1;
  else if (p >= MP_VAC_DREAME && p <= MP_VAC_OTHER) siid[0] = 2, piid[0] = 1, siid[1] = 3, piid[1] = 1;
  else return false;
  return true;
}
}  // namespace

size_t miioQuery(MiProfile p, char* out, size_t cap, unsigned id) {
  uint8_t s[2], i[2];
  if (miotProps(p, s, i))
    return snprintf_P(out, cap, PSTR("{\"id\":%u,\"method\":\"get_properties\",\"params\":[{\"did\":\"a\",\"siid\":%d,"
                                     "\"piid\":%d},{\"did\":\"b\",\"siid\":%d,\"piid\":%d}]}"), id, s[0], i[0], s[1], i[1]);
  if (p == MP_VAC_ROBO) return snprintf_P(out, cap, PSTR("{\"id\":%u,\"method\":\"get_status\",\"params\":[]}"), id);
  if (p == MP_NONE) return snprintf_P(out, cap, PSTR("{\"id\":%u,\"method\":\"miIO.info\",\"params\":[]}"), id);
  return snprintf_P(out, cap, p == MP_AIR_OLD ? PSTR("{\"id\":%u,\"method\":\"get_prop\",\"params\":[\"power\",\"aqi\"]}")
                                              : PSTR("{\"id\":%u,\"method\":\"get_prop\",\"params\":[\"run_state\",\"battary_life\"]}"), id);
}

bool miioState(MiProfile p, const char* js, MiState& s) {
  s.air = p >= MP_AIR_OLD && p <= MP_AIR_B;
  s.on = -1;
  s.value = -1;
  s.state = '?';
  const char* r = jsonFind(js, PSTR("result"));
  if (!r || *r != '[') return false;
  long st = -1;
  uint8_t siid[2], piid[2];
  if (miotProps(p, siid, piid)) {
    for (r = skipWs(r + 1); *r == '{';) {
      const char* end = skipValue(r);
      const char *a = jsonFind(r, PSTR("siid")), *b = jsonFind(r, PSTR("piid")), *v = jsonFind(r, PSTR("value"));
      if (a && b && v && a < end && b < end && v < end) {
        const long sv = jsonInt(a, 0), pv = jsonInt(b, 0);
        if (sv == siid[0] && pv == piid[0]) st = jsonInt(v, -1);
        if (sv == siid[1] && pv == piid[1]) s.value = jsonInt(v, -1);
      }
      if (*end != ',') break;
      r = skipWs(end + 1);
    }
  } else if (p == MP_VAC_ROBO) {
    st = jsonInt(jsonFind(r, PSTR("state")), -1);
    s.value = jsonInt(jsonFind(r, PSTR("battery")), -1);
  } else {  // get_prop: wartości w kolejności zapytania
    r = skipWs(r + 1);
    st = *r == '"' ? startsP(r, PSTR("\"on\"")) : jsonInt(r, -1);
    r = skipValue(r);
    if (*r == ',') s.value = jsonInt(skipWs(r + 1), -1);
  }
  if (s.air) {
    s.on = st;
    return st >= 0;
  }
  // Kody stanu odkurzaczy (od 0): litery jak w MiState::state.
  PGM_P codes = p == MP_VAC_ROBO     ? PSTR("?iiiccrcdepceiirccc???dd??r")
                : p == MP_VAC_VIOMI  ? PSTR("iiicrdc")
                : p == MP_VAC_ROIDMI ? PSTR("?iipcrde?d")
                : p == MP_VAC_G1     ? PSTR("?icpedr")
                : p == MP_VAC_OTHER  ? PSTR("")
                                     : PSTR("?ciperdc");  // Dreame
  if (st >= 0 && st < (long)strlen_P(codes)) s.state = pgm_read_byte(codes + st);
  else if (p == MP_VAC_ROBO && st == 100) s.state = 'd';
  return st >= 0 || s.value >= 0;
}

// ---------------------------------------------------------------- mDNS

namespace {
// Pierwszy człon nazwy do out (może być nullptr); zwraca pozycję za nazwą w pakiecie (0 = błąd).
size_t dnsName(const uint8_t* pkt, size_t n, size_t pos, char* out, size_t cap) {
  size_t end = 0;
  bool first = out != nullptr;
  if (out) out[0] = 0;
  for (int hops = 0; pos < n && hops < 32; hops++) {
    const uint8_t c = pkt[pos];
    if (c >= 0xC0) {  // wskaźnik do wcześniejszego miejsca
      if (pos + 1 >= n) return 0;
      if (!end) end = pos + 2;
      pos = (size_t)(c & 0x3F) << 8 | pkt[pos + 1];
      continue;
    }
    if (c > 63 || pos + 1 + c > n) return 0;
    if (!c) return end ? end : pos + 1;
    if (first) {
      const size_t m = c < cap ? c : cap - 1;
      memcpy(out, pkt + pos + 1, m);
      out[m] = 0;
      first = false;
    }
    pos += 1 + c;
    if (end && !first) return end;  // dalsze człony niepotrzebne
  }
  return 0;
}
}  // namespace

namespace {
size_t putLabel(uint8_t* out, size_t n, const char* p) {
  const size_t l = strlen(p);
  out[n] = l;
  memcpy(out + n + 1, p, l);
  return n + 1 + l;
}
// Nazwa w pakiecie = "<host>.local" (bez rozróżniania wielkości liter).
bool isHost(const uint8_t* pkt, size_t n, size_t pos, const char* host) {
  const char* want = host;
  int label = 0;
  for (int hops = 0; pos < n && hops < 8; hops++) {
    const uint8_t c = pkt[pos];
    if (c >= 0xC0) {
      if (pos + 1 >= n) return false;
      pos = (size_t)(c & 0x3F) << 8 | pkt[pos + 1];
      continue;
    }
    if (!c) return label == 2;
    if (label == 2 || strlen(want) != c || pos + 1 + c > n || strncasecmp((const char*)pkt + pos + 1, want, c)) return false;
    want = "local";
    label++;
    pos += 1 + c;
  }
  return false;
}
}  // namespace

size_t dnsQuery(uint8_t* out, size_t cap, const char* service, const char* proto, bool unicast) {
  if (cap < 12 + strlen(service) + strlen(proto) + 5 + 4 + 4) return 0;
  memset(out, 0, 12);
  out[5] = 1;  // jedno pytanie
  size_t n = putLabel(out, 12, service);
  n = putLabel(out, n, proto);
  n = putLabel(out, n, "local");
  const uint8_t tail[5] = {0, 0, 12, (uint8_t)(unicast ? 0x80 : 0), 1};  // koniec nazwy, PTR, IN
  memcpy(out + n, tail, 5);
  return n + 5;
}

size_t dnsAnswer(const uint8_t* q, size_t n, const char* host, uint32_t ip, bool legacy, uint8_t* out, size_t cap) {
  if (cap < 12 + 2 * (strlen(host) + 8) + 4 + 14 || strlen(host) > 63) return 0;
  if (q) {
    bool ours = false;
    size_t pos = 12;
    for (int k = n < 12 ? 0 : q[4] << 8 | q[5]; k > 0 && !ours; k--) {
      const size_t end = dnsName(q, n, pos, nullptr, 0);
      if (!end || end + 4 > n) return 0;
      const uint8_t type = q[end + 1];  // A albo ANY
      ours = !q[end] && (type == 1 || type == 255) && isHost(q, n, pos, host);
      pos = end + 4;
    }
    if (!ours) return 0;
  }
  memset(out, 0, 12);
  if (legacy) memcpy(out, q, 2);
  out[2] = 0x84;  // odpowiedź, autorytatywna
  out[5] = legacy;
  out[7] = 1;
  size_t o = 12;
  for (int part = legacy ? 0 : 1; part < 2; part++) {  // pytanie (legacy) i odpowiedź zaczynają się tak samo
    o = putLabel(out, o, host);
    o = putLabel(out, o, "local");
    const uint8_t type[5] = {0, 0, 1, (uint8_t)(legacy ? 0 : 0x80), 1};  // A, IN (0x80: zastąp poprzedni wpis)
    memcpy(out + o, type, 5);
    o += 5;
  }
  put32(out + o, legacy ? 10 : 120);  // ważność w sekundach
  out[o + 4] = 0;
  out[o + 5] = 4;
  memcpy(out + o + 6, &ip, 4);
  return o + 10;
}

bool dnsNext(const uint8_t* pkt, size_t n, size_t& pos, DnsRecord& r) {
  if (!pos) {
    if (n < 12) return false;
    pos = 12;
    for (int q = pkt[4] << 8 | pkt[5]; q > 0; q--) {
      pos = dnsName(pkt, n, pos, nullptr, 0);
      if (!pos) {
        pos = n;
        return false;
      }
      pos += 4;
    }
  }
  while (pos < n) {
    const size_t p = dnsName(pkt, n, pos, r.name, sizeof r.name);
    if (!p || p + 10 > n) break;
    r.type = pkt[p] << 8 | pkt[p + 1];
    const size_t len = pkt[p + 8] << 8 | pkt[p + 9], data = p + 10;
    if (data + len > n) break;
    pos = data + len;
    if (r.type == 16) {
      r.txt = pkt + data;
      r.txtLen = len;
      return true;
    }
    if (r.type == 12) {
      r.txt = nullptr;
      r.txtLen = 0;
      if (dnsName(pkt, n, data, r.name, sizeof r.name)) return true;
    }
  }
  pos = n;
  return false;
}

bool txtGet(const DnsRecord& r, PGM_P key, char* out, size_t cap) {
  const size_t k = strlen_P(key);
  out[0] = 0;
  for (size_t i = 0; i < r.txtLen; i += 1 + r.txt[i]) {
    const size_t l = r.txt[i];
    const char* s = (const char*)r.txt + i + 1;
    if (i + 1 + l > r.txtLen) break;
    if (l <= k || strncmp_P(s, key, k) || s[k] != '=') continue;
    const size_t m = l - k - 1 < cap ? l - k - 1 : cap - 1;
    memcpy(out, s + k + 1, m);
    out[m] = 0;
    utf8Cut(out);
    return true;
  }
  return false;
}

// ---------------------------------------------------------------- XML

TagScan::TagScan(PGM_P tag, char* out, size_t cap) : tag_(tag), out_(out), cap_(cap) { out[0] = 0; }

bool TagScan::feed(char c) {
  if (done_) return true;
  if (!in_) {
    if (c != (char)pgm_read_byte(tag_ + m_)) m_ = 0;
    if (c == (char)pgm_read_byte(tag_ + m_)) m_++;
    if (!pgm_read_byte(tag_ + m_)) in_ = true;
    return false;
  }
  if (c != '<') {
    out_[n_++] = c;
    out_[n_] = 0;
    if (n_ >= 4 && !strcmp_P(out_ + n_ - 4, PSTR("&lt;"))) {
      out_[n_ - 4] = 0;
    } else if (n_ + 1 < cap_) {
      return false;
    }
  }
  utf8Cut(out_);
  return done_ = true;
}

void xmlUnescape(char* s) {
  static const char ENT[5][7] PROGMEM = {"&amp;", "&lt;", "&gt;", "&quot;", "&apos;"};
  static const char CH[6] PROGMEM = "&<>\"'";
  for (int pass = 0; pass < 2; pass++) {
    char* o = s;
    for (const char* p = s; *p;) {
      int k = 0;
      while (k < 5 && !startsP(p, ENT[k])) k++;
      if (k < 5) {
        *o++ = pgm_read_byte(CH + k);
        p += strlen_P(ENT[k]);
      } else {
        *o++ = *p++;
      }
    }
    *o = 0;
  }
}

// ---------------------------------------------------------------- pomocnicze

bool hexKey(const char* hex, uint8_t key[16]) {
  for (int i = 0; i < 32; i++) {
    const char c = hex[i];
    const int v = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1;
    if (v < 0) return false;
    key[i / 2] = i & 1 ? key[i / 2] | v : v << 4;
  }
  return !hex[32];
}

void utf8Cut(char* s) {
  size_t n = strlen(s), i = n;
  while (i > 0 && ((uint8_t)s[i - 1] & 0xC0) == 0x80) i--;
  if (!i) {
    if (n) s[0] = 0;
    return;
  }
  const uint8_t c = s[i - 1];
  const size_t need = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
  if (n - (i - 1) < need) s[i - 1] = 0;
}

}  // namespace HomeProto
