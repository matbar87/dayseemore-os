// Krzywe eliptyczne BearSSL (ok. 21 KB flash) dołączała tylko weryfikacja podpisów OTA z rdzenia, której ten
// firmware nie używa. Połączenia HTTPS budowane są z ssl=basic: klient oferuje wyłącznie wymianę kluczy RSA,
// więc z krzywych nie korzysta. Puste wersje tych funkcji nie dołączają ich do obrazu.
#include <bearssl/bearssl.h>

extern "C" {
const br_ec_impl* br_ec_get_default(void) { return nullptr; }
br_ecdsa_vrfy br_ecdsa_vrfy_raw_get_default(void) { return nullptr; }
}
