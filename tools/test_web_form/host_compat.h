// glibc 2.38+ ma własne strlcpy/strlcat, inaczej zadeklarowane niż w atrapach rdzenia (mock.h).
#include <string.h>
#define strlcpy esp_strlcpy
#define strlcat esp_strlcat
