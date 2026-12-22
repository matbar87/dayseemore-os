#include "mqtt_proto.h"
#include <string.h>

namespace {
// Zapis do bufora z kontrolą rozmiaru.
struct Out {
  uint8_t* p;
  size_t cap, n = 0;
  bool ok = true;
  Out(uint8_t* b, size_t c) : p(b), cap(c) {}
  void u8(uint8_t v) {
    if (n < cap) p[n++] = v;
    else ok = false;
  }
  void u16(uint16_t v) {
    u8(v >> 8);
    u8(v & 255);
  }
  void str(const char* s) {
    const size_t l = strlen(s);
    u16(l);
    for (size_t i = 0; i < l; i++) u8(s[i]);
  }
  void length(size_t v) {  // długość reszty pakietu: 7 bitów na bajt
    do {
      const uint8_t b = v & 127;
      v >>= 7;
      u8(v ? b | 128 : b);
    } while (v);
  }
  size_t done() const { return ok ? n : 0; }
};
}  // namespace

size_t MqttProto::connect(uint8_t* out, size_t cap, const char* id, const char* user, const char* pass, const char* will,
                          uint16_t keepAliveSec) {
  static const char OFF[] = {'o', 'f', 'f', 'l', 'i', 'n', 'e', 0};
  const bool auth = user && *user;
  size_t len = 10 + 2 + strlen(id) + 2 + strlen(will) + 2 + strlen(OFF);
  if (auth) len += 2 + strlen(user) + 2 + strlen(pass);
  Out o(out, cap);
  o.u8(0x10);
  o.length(len);
  o.u16(4);
  o.u8('M'); o.u8('Q'); o.u8('T'); o.u8('T');
  o.u8(4);
  // czysta sesja + testament (zachowany, QoS 0) + ewentualnie użytkownik i hasło
  o.u8(0x02 | 0x04 | 0x20 | (auth ? 0xC0 : 0));
  o.u16(keepAliveSec);
  o.str(id);
  o.str(will);
  o.str(OFF);
  if (auth) {
    o.str(user);
    o.str(pass);
  }
  return o.done();
}

size_t MqttProto::subscribe(uint8_t* out, size_t cap, uint16_t packetId, const char* topic) {
  Out o(out, cap);
  o.u8(0x82);
  o.length(2 + 2 + strlen(topic) + 1);
  o.u16(packetId);
  o.str(topic);
  o.u8(0);
  return o.done();
}

size_t MqttProto::publishHead(uint8_t* out, size_t cap, const char* topic, size_t payloadLen, bool retain) {
  Out o(out, cap);
  o.u8(0x30 | (retain ? 1 : 0));
  o.length(2 + strlen(topic) + payloadLen);
  o.str(topic);
  return o.done();
}

bool MqttProto::Parser::feed(uint8_t b) {
  switch (st_) {
    case HEAD:
      head_ = b;
      len_ = got_ = 0;
      shift_ = 0;
      st_ = LEN;
      return false;
    case LEN:
      len_ |= (size_t)(b & 127) << shift_;
      shift_ += 7;
      if (b & 128) {
        if (shift_ > 21) broken_ = true;
        return false;
      }
      st_ = len_ ? BODY : HEAD;
      return len_ == 0;
    default:
      if (got_ < cap_) buf_[got_] = b;
      if (++got_ < len_) return false;
      st_ = HEAD;
      return true;
  }
}

bool MqttProto::Parser::message(const char*& topic, const char*& payload) {
  if (type() != PUBLISH || skipped() || len_ < 2) return false;
  const size_t t = buf_[0] << 8 | buf_[1];
  size_t at = 2 + t;
  if (head_ & 6) at += 2;  // numer pakietu (QoS 1-2; subskrybujemy z QoS 0)
  if (at > len_) return false;
  // Temat przesuwamy o bajt w lewo, żeby zmieścić kończące go zero; treść - na początek reszty bufora.
  memmove(buf_, buf_ + 2, t);
  buf_[t] = 0;
  topic = reinterpret_cast<const char*>(buf_);
  const size_t n = len_ - at;
  memmove(buf_ + t + 1, buf_ + at, n);
  buf_[t + 1 + n] = 0;
  payload = reinterpret_cast<const char*>(buf_ + t + 1);
  return true;
}
