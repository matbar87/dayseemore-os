// Pakiety MQTT 3.1.1 (tylko to, czego potrzebuje mqtt.cpp: QoS 0). Bez zależności od sieci - testy na PC.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace MqttProto {

enum Type : uint8_t { CONNACK = 2, PUBLISH = 3, SUBACK = 9, PINGRESP = 13 };

// Funkcje budujące zwracają długość pakietu albo 0, gdy bufor jest za mały.
// will: temat, na którym broker ogłosi "offline" (zachowane), gdy urządzenie zniknie.
size_t connect(uint8_t* out, size_t cap, const char* clientId, const char* user, const char* pass, const char* will,
               uint16_t keepAliveSec);
size_t subscribe(uint8_t* out, size_t cap, uint16_t packetId, const char* topic);
// Nagłówek PUBLISH; treść (payloadLen bajtów) wysyła wywołujący.
size_t publishHead(uint8_t* out, size_t cap, const char* topic, size_t payloadLen, bool retain);

// Odbiór: podawać bajt po bajcie. Pakiet większy niż bufor jest pomijany (skipped = true).
class Parser {
 public:
  Parser(uint8_t* buf, size_t cap) : buf_(buf), cap_(cap) {}
  bool feed(uint8_t b);      // true = kompletny pakiet
  uint8_t type() const { return head_ >> 4; }
  bool skipped() const { return len_ > cap_; }
  bool broken() const { return broken_; }  // błąd protokołu: trzeba się rozłączyć
  const uint8_t* body() const { return buf_; }
  size_t length() const { return len_; }
  bool retained() const { return head_ & 1; }
  // PUBLISH: temat i treść jako napisy zakończone zerem (bufor jest przy tym zmieniany).
  bool message(const char*& topic, const char*& payload);

 private:
  uint8_t* buf_;
  size_t cap_, len_ = 0, got_ = 0;
  uint8_t head_ = 0, shift_ = 0;
  enum : uint8_t { HEAD, LEN, BODY } st_ = HEAD;
  bool broken_ = false;
};

}  // namespace MqttProto
