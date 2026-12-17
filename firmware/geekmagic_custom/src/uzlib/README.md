# uzlib (fragment)

Dekompresor DEFLATE/gzip z rdzenia Arduino ESP8266 (`tools/sdk/uzlib`) – ten sam, którego używa
bootloader `eboot` przy rozpakowywaniu obrazów `.bin.gz`. Licencja: zlib (plik `LICENSE`).
Plik `tinflate.c` i nagłówki są skopiowane bez zmian. Firmware używa go tylko do odczytania nagłówka obrazu
ESP8266 z początku przesyłanego pliku `.gz` (sprawdzenie bootloadera eboot, rozmiaru flash, ESP32) przed zapisem.
