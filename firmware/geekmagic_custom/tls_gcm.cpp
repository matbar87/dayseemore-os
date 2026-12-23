// AES-GCM dla połączeń HTTPS. Z ssl=basic klient zna tylko AES-CBC, którego GitHub (gotowe dane ze Store) już nie przyjmuje,
// a całe ssl=all to kilkadziesiąt KB krzywych eliptycznych i szyfrów. Rdzeń ustawia szyfry każdego połączenia tą jedną
// funkcją BearSSL; linker bierze tę wersję, bo jest w programie. Szyfry do wyboru: http_json.cpp. Test: tools/test_tls.
#include <bearssl/bearssl.h>
#include <string.h>

namespace {
// Mnożenie w GF(2^128) bit po bicie, w stałym czasie: ok. 0,2 KB zamiast 2,4 KB z biblioteki. Dla plików po kilka KB to milisekundy.
void ghash(void* y, const void* h, const void* data, size_t len) {
  const uint8_t* in = static_cast<const uint8_t*>(data);
  uint32_t key[4], x[4];
  memcpy(key, h, 16);
  for (uint32_t& w : key) w = __builtin_bswap32(w);
  while (len) {
    const size_t n = len < 16 ? len : 16;
    uint8_t* b = static_cast<uint8_t*>(y);
    for (size_t i = 0; i < n; i++) b[i] ^= in[i];
    in += n;
    len -= n;
    memcpy(x, y, 16);
    uint32_t z[4] = {}, v[4] = {key[0], key[1], key[2], key[3]};
    for (int i = 0; i < 128; i++) {
      const uint32_t take = -(__builtin_bswap32(x[i >> 5]) >> (31 - (i & 31)) & 1), carry = -(v[3] & 1);
      for (int k = 3; k >= 0; k--) {
        z[k] ^= v[k] & take;
        v[k] = v[k] >> 1 | (k ? v[k - 1] << 31 : 0);
      }
      v[0] ^= carry & 0xE1000000u;
    }
    for (uint32_t& w : z) w = __builtin_bswap32(w);
    memcpy(y, z, 16);
  }
}
}  // namespace

extern "C" void br_ssl_engine_set_default_aes_cbc(br_ssl_engine_context* cc) {
  br_ssl_engine_set_cbc(cc, &br_sslrec_in_cbc_vtable, &br_sslrec_out_cbc_vtable);
  br_ssl_engine_set_aes_cbc(cc, &br_aes_ct_cbcenc_vtable, &br_aes_ct_cbcdec_vtable);
  br_ssl_engine_set_gcm(cc, &br_sslrec_in_gcm_vtable, &br_sslrec_out_gcm_vtable);
  br_ssl_engine_set_aes_ctr(cc, &br_aes_ct_ctr_vtable);
  br_ssl_engine_set_ghash(cc, ghash);
}
