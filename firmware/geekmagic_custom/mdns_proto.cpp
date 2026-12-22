#include "mdns_proto.h"
#include <string.h>
#include <strings.h>

namespace {
// Pozycja za nazwą w pakiecie (0 = błędny pakiet).
size_t skipName(const uint8_t* pkt, size_t n, size_t pos) {
  while (pos < n) {
    const uint8_t c = pkt[pos];
    if (c >= 0xC0) return pos + 2 <= n ? pos + 2 : 0;  // wskaźnik kończy nazwę
    if (!c) return pos + 1;
    if (c > 63) return 0;
    pos += 1 + c;
  }
  return 0;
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

size_t putLabel(uint8_t* out, size_t n, const char* p) {
  const size_t l = strlen(p);
  out[n] = l;
  memcpy(out + n + 1, p, l);
  return n + 1 + l;
}
}  // namespace

size_t MdnsProto::answer(const uint8_t* q, size_t n, const char* host, uint32_t ip, bool legacy, uint8_t* out, size_t cap) {
  if (!*host || strlen(host) > 63 || cap < 12 + 2 * (strlen(host) + 7 + 5) + 10) return 0;
  if (q) {
    bool ours = false;
    size_t pos = 12;
    for (int k = n < 12 ? 0 : q[4] << 8 | q[5]; k > 0 && !ours; k--) {
      const size_t end = skipName(q, n, pos);
      if (!end || end + 4 > n) return 0;
      const uint8_t type = q[end + 1];  // A albo ANY
      ours = !q[end] && (type == 1 || type == 255) && isHost(q, n, pos, host);
      pos = end + 4;
    }
    if (!ours) return 0;
  } else legacy = false;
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
  const uint8_t ttl[6] = {0, 0, 0, (uint8_t)(legacy ? 10 : 120), 0, 4};  // ważność w sekundach, długość adresu
  memcpy(out + o, ttl, 6);
  memcpy(out + o + 6, &ip, 4);
  return o + 10;
}
