# GeekMagic SmallTV Ultra – własny firmware

Własny firmware dla GeekMagic SmallTV Ultra (ESP8266, ekran 240×240), wgrywany przez WiFi.
Najważniejsze założenie: **zawsze da się go podmienić przez WiFi i wrócić do oryginalnego firmware**.

Szczegółowa analiza oryginału, mapa pamięci, budżet rozmiaru i ryzyka: **[docs/ANALIZA.md](docs/ANALIZA.md)**.

> Status: szkielet (proof of concept). Kompiluje się, a mechanizmy bezpieczeństwa są przetestowane
> poza urządzeniem. Nie był jeszcze uruchomiony na fizycznym SmallTV Ultra.

## Co potrafi szkielet

* zegar (NTP, strefa Europe/Warsaw) i adres IP na ekranie,
* panel WWW: status, ustawienia WiFi, jasność, opcjonalne hasło, restart,
* `/update`: wgrywanie firmware z walidacją w przeglądarce i na urządzeniu.
  Rozpoznaje oryginał GeekMagic, sam kompresuje za duże obrazy i blokuje obrazy, po których nie byłoby powrotu,
* AP `GeekMagic-Setup` (http://192.168.4.1), gdy nie ma połączenia z WiFi,
* tryb ratunkowy po powtarzających się awariach lub 4 szybkich włączeniach zasilania,
* kopie zapasowe: `/backup/flash.bin` (całe 4 MB) i `/backup/fs.bin` (LittleFS),
* nie modyfikuje danych oryginalnego firmware. WiFi i jasność czyta z jego plików tylko do odczytu.

## Budowanie

```bash
./build.sh
```

Przy pierwszym uruchomieniu `tools/setup_toolchain.sh` pobierze do `.sdk/` z GitHuba: Arduino ESP8266 core 3.1.2
(ta sama wersja co u producenta), TFT_eSPI 2.5.43 i arduino-cli. Potrzebny jest też `ctags`
(np. `apt install universal-ctags`). Wynik trafia do `build/geekmagic_custom.bin` i `.bin.gz`,
a na końcu uruchamia się automatyczna kontrola `tools/check_image.py`.

## Pierwsze wgranie (z oryginalnego firmware)

1. Sprawdź obraz:

   ```bash
   python3 tools/check_image.py build/geekmagic_custom.bin
   ```

2. Wejdź na `http://<IP urządzenia>/update` (strona oryginalnego firmware) i wgraj `build/geekmagic_custom.bin`.
3. Po restarcie otwórz `http://<IP>/` (lub `http://geekmagic.local/`).
   Jeśli urządzenie nie połączy się z WiFi, połącz się z siecią `GeekMagic-Setup`.
4. **Od razu pobierz kopie** `/backup/flash.bin` i `/backup/fs.bin`.

## Powrót do oryginału

Wypakuj `FW-Smalltv-Ultra-V9.0.50.bin` z paczki producenta i wgraj go przez `http://<IP>/update`.
Szczegóły i procedura awaryjna przez UART: [docs/ANALIZA.md](docs/ANALIZA.md#7-powrót-do-oryginalnego-firmware).

## Struktura

```
firmware/geekmagic_custom/   kod firmware (main.cpp, ota.cpp, safe_boot.cpp, settings.cpp, display.cpp, web_pages.h)
tools/check_image.py         walidacja obrazu i budżetu OTA przed wgraniem
tools/setup_toolchain.sh     instalacja środowiska budowania
build.sh                     budowanie z ustawieniami zgodnymi z oryginałem (4M3M, DIO, 40 MHz)
docs/ANALIZA.md              analiza oryginalnego firmware i możliwości
```
