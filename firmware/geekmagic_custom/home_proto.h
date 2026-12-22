// Protokoły urządzeń domowych w sieci lokalnej: budowanie i odczyt pakietów (bez sieci, więc ten sam
// kod testuje się na PC - tools/test_home). Obsługa sieci: home.cpp.
//
//  Tuya   TCP 6668, protokół 3.3 / 3.4 / 3.5, klucz lokalny (16 znaków); rozgłasza się na UDP 6667 i 7000
//  Gree   UDP 7000 (klimatyzacje Gree, Sinclair i pokrewne); klucz podaje samo urządzenie
//  miIO   UDP 54321 (Xiaomi), token (16 bajtów)
//  mDNS   Chromecast / Nest Hub: stan w rekordzie TXT
//  UPnP   Sonos: odpowiedzi XML czytane strumieniowo (TagScan)
#pragma once
#include <Arduino.h>
#include <stddef.h>
#include <stdint.h>

namespace HomeProto {

// ---- JSON (tylko to, co zwracają urządzenia; bez budowania drzewa) ----
// Wskaźnik na wartość pierwszego pola "key" od miejsca js (nullptr = brak). Klucze i znaczniki: PSTR.
const char* jsonFind(const char* js, PGM_P key);
// Napis: kopia bez cudzysłowów i z rozwiniętym \" \\ \/; false, gdy to nie napis.
bool jsonText(const char* val, char* out, size_t cap);
// Liczba całkowita (ułamki ucinane), true = 1, false = 0; def, gdy to nie liczba.
long jsonInt(const char* val, long def);

// ---- Tuya ----
enum TuyaCmd : uint8_t { TC_NEG_START = 3, TC_NEG_RESP = 4, TC_NEG_FINISH = 5, TC_CONTROL_NEW = 0x0D,
                         TC_QUERY = 0x0A, TC_QUERY_NEW = 0x10, TC_UPDATE_DPS = 0x12, TC_DISCOVER = 0x25 };
struct TuyaFrame {
  uint32_t cmd;
  char* data;   // odszyfrowana treść (w buforze wejściowym), zakończona zerem
  size_t len;
};
enum : int { FRAME_MORE = 0, FRAME_BAD = -1, FRAME_KEY = -2 };  // za mało danych / śmieci / zły klucz
// Klucz pakietów rozgłoszeniowych (wspólny dla wszystkich urządzeń).
void tuyaUdpKey(uint8_t key[16]);
// Ramka z zaszyfrowaną treścią; ver: 33 / 34 / 35, iv: 12 losowych bajtów (tylko 3.5). 0 = nie mieści się.
size_t tuyaSeal(uint8_t* out, size_t cap, uint8_t ver, const uint8_t key[16], uint32_t seq, uint8_t cmd,
                const void* data, size_t len, const uint8_t iv[12]);
// Pierwsza ramka z bufora (odszyfrowana w miejscu): liczba zużytych bajtów albo FRAME_*.
// Bufor musi mieć 1 bajt zapasu za n (kończące zero).
int tuyaOpen(uint8_t* buf, size_t n, uint8_t ver, const uint8_t key[16], TuyaFrame& f);
// Uzgodnienie klucza sesji (3.4, 3.5). resp: treść TC_NEG_RESP. Wynik: finish = treść TC_NEG_FINISH,
// session = klucz sesji. false = urządzenie ma inny klucz lokalny.
bool tuyaSession(uint8_t ver, const uint8_t key[16], const uint8_t nonce[16], const uint8_t* resp, size_t len,
                 uint8_t finish[32], uint8_t session[16]);
struct TuyaState {
  int on, total;  // włączone / wszystkie gniazda (albo światło)
  long power;     // 0,1 W; -1 = brak pomiaru
};
bool tuyaState(const char* js, TuyaState& s);

// ---- Gree / Sinclair ----
// Pakiet dla urządzenia mac: inner = treść (JSON), ver: 1 = AES-ECB, 2 = AES-GCM; key == nullptr: klucz ogólny.
size_t greeSeal(char* out, size_t cap, uint8_t ver, const uint8_t* key, const char* mac, const char* inner);
// Odszyfrowana treść pola "pack" (w buforze) albo nullptr. ver: ustawiane wg pola "tag".
char* greeOpen(char* pkt, size_t n, const uint8_t* key, uint8_t& ver);
struct GreeState {
  int pow, mode, set, room;  // room: °C, ROOM_NONE = brak czujnika
  static const int ROOM_NONE = -99;
};
bool greeState(const char* js, GreeState& s);

// ---- Xiaomi miIO ----
size_t miioHello(uint8_t* out);  // 32 B
// Odpowiedź na hello: identyfikator i znacznik czasu urządzenia.
bool miioHelloReply(const uint8_t* pkt, size_t n, uint32_t& did, uint32_t& stamp);
size_t miioSeal(uint8_t* out, size_t cap, const uint8_t token[16], uint32_t did, uint32_t stamp, const char* json);
char* miioOpen(uint8_t* pkt, size_t n, const uint8_t token[16]);  // JSON (w buforze) albo nullptr (zły token)

enum MiProfile : uint8_t { MP_NONE = 0, MP_AIR_OLD, MP_AIR_A, MP_AIR_B, MP_VAC_ROBO, MP_VAC_VIOMI, MP_VAC_1C,
                           MP_VAC_DREAME, MP_VAC_ROIDMI, MP_VAC_G1, MP_VAC_OTHER, MP_UNKNOWN };
MiProfile miioProfile(const char* model);
size_t miioQuery(MiProfile p, char* out, size_t cap, unsigned id);
struct MiState {
  bool air;    // oczyszczacz (inaczej: odkurzacz)
  int on;      // oczyszczacz: 1 = włączony
  int value;   // PM2.5 (µg/m³) albo bateria (%), -1 = brak
  char state;  // odkurzacz: i czeka, c sprząta, p pauza, r wraca, d w bazie, e błąd, ? nieznany
};
bool miioState(MiProfile p, const char* js, MiState& s);

// ---- mDNS ----
size_t dnsQuery(uint8_t* out, size_t cap, const char* service, const char* proto, bool unicast = false);
// Odpowiedź na pytanie o adres "<host>.local" (0 = pytanie nie o nas). q == nullptr: ogłoszenie bez pytania.
// legacy: odpowiedź dla zwykłego klienta DNS (powtórzony numer i pytanie). ip: kolejność sieciowa.
size_t dnsAnswer(const uint8_t* q, size_t n, const char* host, uint32_t ip, bool legacy, uint8_t* out, size_t cap);  // PTR _service._proto.local
struct DnsRecord {
  uint16_t type;       // 12 = PTR, 16 = TXT
  char name[64];       // pierwszy człon nazwy (dla PTR: nazwy docelowej)
  const uint8_t* txt;  // TXT: dane
  size_t txtLen;
};
// Kolejny rekord PTR/TXT odpowiedzi; pos = 0 na początku.
bool dnsNext(const uint8_t* pkt, size_t n, size_t& pos, DnsRecord& r);
bool txtGet(const DnsRecord& r, PGM_P key, char* out, size_t cap);

// ---- XML (Sonos) i nagłówki SSDP ----
// Szuka w strumieniu znacznika (np. "<CurrentTransportState>" albo "dc:title&gt;") i zbiera tekst do '<' lub "&lt;".
class TagScan {
 public:
  TagScan(PGM_P tag, char* out, size_t cap);
  bool feed(char c);  // true = koniec (wartość kompletna)
  bool done() const { return done_; }

 private:
  PGM_P tag_;
  char* out_;
  size_t cap_, n_ = 0, m_ = 0;
  bool in_ = false, done_ = false;
};
void xmlUnescape(char* s);  // &amp; &lt; &gt; &quot; &apos; (także podwójnie zapisane)

// ---- pomocnicze ----
bool hexKey(const char* hex, uint8_t key[16]);  // 32 cyfry szesnastkowe
void utf8Cut(char* s);                          // usuwa niepełny znak UTF-8 z końca

}  // namespace HomeProto
