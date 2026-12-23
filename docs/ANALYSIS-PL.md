# Analiza: własny firmware dla GeekMagic SmallTV Ultra

[English](ANALYSIS.md) · **Polski**

Analiza na podstawie oficjalnych obrazów firmware z repozytorium producenta
[GeekMagicClock/smalltv-ultra](https://github.com/GeekMagicClock/smalltv-ultra) (wersje 9.0.24–9.0.50),
kodu źródłowego Arduino ESP8266 core oraz konfiguracji urządzenia z bazy ESPHome.

## 1. Wniosek w skrócie

**Da się to zrobić, i to bez rozkręcania urządzenia.** Własny firmware można wgrać i podmieniać przez WiFi.
Powrót do oryginału też odbywa się przez WiFi. Warunki:

1. Budujemy na **tym samym rdzeniu** co producent (Arduino ESP8266 core 3.1.x) i z **tym samym układem flash**
   (4 MB, „FS: 3 MB / OTA: ~512 KB”).
2. Pilnujemy **budżetu rozmiaru**. Stary i nowy firmware muszą się zmieścić *jednocześnie* w 1 MB,
   w obie strony (sekcja 5).
3. Nasz firmware **zawsze** wystawia stronę `/update`: w normalnej pracy, w trybie punktu dostępowego
   i w trybie ratunkowym.
4. Nie ruszamy danych oryginału w LittleFS (zdjęcia, GIF-y, ustawienia, CSS/JS panelu).

Szkielet takiego firmware jest w `firmware/geekmagic_custom/`. Kompiluje się (414 KB).
Jego pierwsze 4 KB (bootloader) są bajt w bajt identyczne z oryginałem.
**Nie był jeszcze uruchomiony na fizycznym urządzeniu** (sekcja 9).

## 2. Sprzęt

| Element | Wartość |
|---|---|
| SoC | ESP8266EX (moduł ESP-12F), 80 KB RAM na dane |
| Flash | 4 MB, tryb DIO, 40 MHz (z nagłówka obrazu) |
| Ekran | ST7789V 240×240, SPI sprzętowe, **bez linii CS**, SPI mode 3, inwersja kolorów, BGR |
| SPI | CLK = GPIO14, MOSI = GPIO13, DC = GPIO0, RST = GPIO2 |
| Podświetlenie | GPIO5, PWM, aktywne stanem **niskim** |
| Przyciski / dotyk | brak |
| USB | tylko zasilanie (brak konwertera USB-UART) |

Źródło pinów: konfiguracja „geekmagic-ultra” w [esphome-devices](https://github.com/esphome/esphome-devices).
Uwaga: DC na GPIO0 oznacza, że ekran współdzieli pin z wyborem trybu bootowania.
Do flashowania przez UART trzeba zewrzeć GPIO0 z GND przy włączaniu.

## 3. Co jest w oryginalnym firmware

Ustalone z analizy binarek (nagłówki, stringi, stałe w kodzie):

* **Arduino ESP8266 core 3.1.x.** Segment bootloadera `eboot` jest identyczny z wydaniami 3.1.0–3.1.2,
  a różni się od 3.0.x i 2.7.x. SDK: NONOS 2.2.2-dev(38a443e).
* **Układ flash `eagle.flash.4m3m.ld`.** W kodzie obok siebie leżą stałe `_FS_end = 0x405FA000`
  i `_FS_start = 0x40300000`. Tak samo we wszystkich wersjach 9.0.24–9.0.50.
* **System plików LittleFS.** Leżą w nim m.in. `/wifi.json` (`{"a":"SSID","p":"hasło"}`),
  `/brt.json`, `/city.json`, `/key.json`, `/album.json`, `/theme_list.json`, `/image/*`, `/gif/*`
  oraz zasoby panelu WWW (`css/style.css`, `js/settings.js`, `js/jquery.min.js` …).
* **Panel WWW.** 4 strony HTML (czas, pogoda, zdjęcia, ustawienia) są **wkompilowane w binarkę** (gzip).
  Pozostałe zasoby są w LittleFS. API ma postać `GET /set?klucz=wartość` oraz `/*.json` (odczyt).
* **Aktualizacja.** Standardowy `ESP8266HTTPUpdateServer` pod `/update`:
  * **bez hasła** („Unauthenticated Update”), tak jak cały panel,
  * przyjmuje `.bin` **oraz `.bin.gz`**,
  * **nie sprawdza modelu urządzenia** (stąd ostrzeżenia producenta „sprawdź model”).
    Komunikat „Firmware ONLY supports ESP8266!!!” pochodzi z SDK, nie z walidacji,
  * formularz „Update FileSystem” jest zakomentowany w HTML. Sam handler biblioteki najpewniej nadal go
    obsługuje (pole `filesystem`), czego nie zweryfikowano.
* Po starcie bez WiFi oryginał wystawia przez minutę AP „GIFTV”.

## 4. Mapa pamięci flash (4 MB)

```
0x000000 ┌──────────────────────────────┐
         │ eboot (bootloader, 4 KB)     │  ← nadpisywany przy KAŻDEJ aktualizacji, chyba że jest tam nasz (sekcja 4a)
0x001000 │ aplikacja (bieżący firmware) │
         │ ...wolne...                  │  ← tu Updater zapisuje nowy obraz (na końcu obszaru)
0x100000 ├──────────────────────────────┤  FS_start
         │ LittleFS (~2,98 MB)          │  dane oryginału + nasz katalog /custom
0x3FA000 ├──────────────────────────────┤  FS_end
         │ wolne / zadanie bootloadera  │
0x3FB000 │ EEPROM, kalibracja RF, SDK   │  ← m.in. zapamiętane WiFi (SDK)
0x400000 └──────────────────────────────┘
```

### Jak działa OTA na ESP8266 (i dlaczego jest bezpieczne)

1. Nowy obraz jest zapisywany **do wolnego miejsca za bieżącym firmware**. Działający program nie jest
   ruszany. Przerwanie przesyłania (zanik WiFi, zamknięta karta) niczego nie psuje.
2. Dopiero gdy cały plik dotrze i przejdzie weryfikację, `Update.end()` zapisuje w pamięci RTC
   polecenie dla bootloadera.
3. Po restarcie `eboot` kopiuje (i ewentualnie rozpakowuje gzip) obraz na adres 0x0.
   **To jedyne kilka sekund, w których zanik zasilania może uszkodzić urządzenie.**
   Wtedy potrzebny jest UART (sekcja 8).

ESP8266 nie ma partycji A/B ani automatycznego wycofania aktualizacji. Jeśli nowy obraz w ogóle się nie
uruchamia, przez WiFi nic się już nie zrobi. Dlatego walidujemy obraz **przed** wgraniem. Od wersji 0.9.0 oba te
ograniczenia usuwa opcjonalny własny bootloader.

### 4a. Stały bootloader (od 0.9.0, opcjonalny)

`bootloader/boot.c` powstał na podstawie eboot i zajmuje te same 4 KB (3856 z 4088 B). Użytkownik wgrywa go przyciskiem w panelu;
urządzenie przyjmuje tylko plik, którego suma MD5 jest wpisana w firmware. Różnice względem eboot:

* **Nigdy nie zapisuje sektora 0**, czyli siebie. Korzystają z niego dalej nasze aktualizacje, oryginał i ESPHome.
* **Zadanie jest zapisane we flash**, w sektorze `0x3FA000` (luka w układzie pamięci, której nic nie używa), a nie w pamięci RTC. Instalacja przerwana brakiem prądu zaczyna się od nowa. Polecenia zwykłego Updatera (oryginał, ESPHome)
  też zamienia w takie zadanie.
* **Obraz może być plikiem w LittleFS**: firmware zapisuje listę jego bloków. Nowa wersja nie musi się więc mieścić
  obok działającej w 1 MB.
* **Każdy plik jest rozpakowywany dwa razy**: najpierw bez zapisu, żeby sprawdzić sumę CRC-32 gzip, potem naprawdę, z odczytem
  kontrolnym każdego sektora. Uszkodzony plik niczego nie zmienia.
* **Nowa wersja działa na próbę.** Po 15 s pracy z Wi-Fi (albo 10 minutach bez niego) potwierdza, że działa. Po 4 startach bez
  potwierdzenia albo gdy nowa wersja wejdzie w tryb ratunkowy, bootloader przywraca poprzednią
  (`/custom/old.gz`). Na próbę działają tylko obrazy, które umieją to potwierdzić (nasze od 0.9.0).

* **Poprzednia wersja to plik, z którego została zainstalowana** (od 0.9.1). Po potwierdzonym starcie firmware zostawia
  zainstalowany plik jako `/custom/cur.gz` (≈430 KB), a przy następnej aktualizacji zmienia jego nazwę na `old.gz`. Poznaje go
  po blokach w LittleFS: muszą to być te, z których instalował bootloader, więc plik jest już sprawdzony. Gdy takiego pliku nie
  ma (pierwsza aktualizacja z ochroną), działający firmware jest kopiowany z flash bez kompresji (≈614 KB), o ile się zmieści.

Układ zadania (`firmware/geekmagic_custom/boot_job.h`) i `boot.bin` są zamrożone: bootloader zostaje na urządzeniach na zawsze,
więc nowszy firmware musi być z nim zgodny.

## 5. Budżet rozmiaru (najważniejsze ograniczenie)

Updater wymaga, aby `rozmiar_bieżącego (zaokr. do 4 KB) + rozmiar_nowego ≤ 1 MB`.
Strona `/update` oryginału odejmuje dodatkowo 4 KB.

| Wielkość | Bajty |
|---|---|
| Obszar na firmware (`FS_start`) | 1 048 576 |
| Oryginał 9.0.50 (`.bin`) | 505 200 |
| Oryginał 9.0.50 po `gzip -9` | 363 845 |
| **Maks. plik wgrywany ze strony `/update` oryginału 9.0.50** | **536 576** (`.bin` lub `.bin.gz`) |
| Nasz firmware 0.10.1 | ≈614 000 (`.gz`: ≈432 000) |
| Wolne na OTA, gdy działa nasz firmware 0.10.1 (dopóki ma ≤ 614 400) | 434 176 → następna wersja wgrywa się bezpośrednio, a oryginał wraca jako `.bin.gz` (363 816). Z naszym bootloaderem: całe wolne miejsce w LittleFS |
| Wymagany zapas na powrót (`RETURN_PATH_BYTES`, `check_image.py`) | 376 832 |
| **Maks. rozmiar naszego firmware z zachowaną drogą powrotu** | 671 744 |

Wnioski:
* Wgranie naszego obrazu z oryginału wymaga, by plik `.bin` lub `.bin.gz` miał ≤ 524 KB.
  Skompresowany obraz może więc rozpakować się nawet do ~660 KB.
* Firmware większy niż 671 744 B byłby **drogą w jedną stronę**: nie zmieściłby się już spakowany oryginał.
  Strona `/update`, samo urządzenie (także dla `.gz`: rozmiar ze stopki gzip) i `tools/check_image.py` **blokują** takie obrazy.
* Aktualizacja „sam na siebie” wymaga `.gz nowej wersji ≤ 1 MB − rozmiar bieżącej`, czyli w praktyce firmware
  ≤ ~610 KB. Wersje do 0.6.3 (≈670 KB) tego nie spełniały i szły **przez oryginał**; wersja 0.7.0 mieści się z zapasem ~25 KB.
  Zmieściła się dzięki temu, że panel WWW (≈41 KB po gzip) przeniósł się do pamięci plików, a TFT_eSPI, ESP8266mDNS
  i krzywe eliptyczne w TLS (skrypty Google używają RSA) zastąpił własny, mniejszy kod albo nic.
* Czego nie musi być w obrazie, tego w nim nie ma: panel leży w pamięci plików, kolory motywów w panelu, moduły ze Store to krótkie
  opisy, a `sscanf` z biblioteki C (3 KB, potrzebne tylko do odczytu strefy czasowej) zastępuje `tz_scan.cpp`.
* HTTPS zna tylko wymianę kluczy RSA. GitHub i Google ją przyjmują, ale coraz więcej serwerów wymaga ECDHE. Szyfr AES-GCM, bez którego
  GitHub odrzuca połączenie, dodaje `tls_gcm.cpp` (2,5 KB).
* Panel w pamięci plików jest sprawdzany (rozmiar i MD5 zapisane w firmware). Gdy go nie ma albo jest z innej wersji,
  pod adresem `/` działa mała strona z obrazu firmware, która go pobiera. Aktualizacja nigdy nie zależy od panelu.
* **Z oryginału wgrywamy wyłącznie `.bin.gz`** (surowy `.bin` przekracza 536 576 B). Największe pozycje w obrazie:
  BearSSL dla HTTPS i czcionki z polskimi znakami. lwIP w wariancie bez dodatków (`lm2n`, −10 KB).

## 6. Ryzyka i zabezpieczenia

| Scenariusz | Skutek bez zabezpieczeń | Zabezpieczenie w projekcie |
|---|---|---|
| Wgranie obrazu dla ESP32, bez bootloadera eboot, śmieci | urządzenie nie startuje → UART | Walidacja nagłówka w przeglądarce **i** na urządzeniu (magic 0xE9, rozmiar flash ≤ 4 MB, pierwszy segment = eboot @0x4010F000). Dla `.gz` urządzenie rozpakowuje początek pliku (uzlib, ten sam dekompresor co eboot) i sprawdza nagłówek, a rozmiar ze stopki gzip musi mieścić się w 1 MB (eboot rozpakowuje dokładnie tyle bajtów – większy nadpisałby LittleFS). |
| Obraz za duży na powrót do oryginału | brak powrotu przez WiFi | Blokada „droga w jedną stronę” (strona `/update`, `check_image.py`) |
| Obraz za duży na OTA | błąd „Not enough space” | Strona sama kompresuje obraz gzipem w przeglądarce. Sprawdzono, że gzip z Chromium rozpakowuje się kodem `uzlib` z bootloadera do identycznego obrazu. |
| Przerwany/niepełny/uszkodzony upload | (w stocku `end(true)` może przyjąć krótszy plik); eboot nie sprawdza sumy gzip | Wymagane `?size=` i `?md5=` (bez nich tylko z `force=1`): urządzenie przyjmuje dokładnie tyle bajtów, a Updater porównuje MD5 przed zleceniem kopii. Przeglądarka wcześniej rozpakowuje cały `.gz` (sprawdza CRC). |
| Wgranie obrazu systemu plików | przerwany zapis niszczy LittleFS (ustawienia, kopia oryginału, pliki stocku) | Nasz `/update` nie przyjmuje obrazów FS (tylko UART). |
| Złośliwa strona w przeglądarce wysyła formularz do urządzenia (CSRF, DNS rebinding) | wgranie dowolnego firmware | Żądania z nagłówkiem `Origin` innym niż adres urządzenia i nagłówek `Host` spoza IP/nazwy urządzenia są odrzucane (403). |
| Zapomniane hasło panelu | brak aktualizacji i powrotu | W trybie ratunkowym z cykli zasilania (fizyczny dostęp) hasło jest pomijane. Hasła nie są przycinane ze spacji. |
| Zanik zasilania w trakcie zapisu ustawień | pusta/ucięta konfiguracja | Zapis do pliku tymczasowego, sprawdzenie rozmiaru, atomowa zamiana nazwy. |
| Awaria przy montowaniu LittleFS lub wczytywaniu ustawień | pętla restartów także w trybie ratunkowym | Po 5 awariach z rzędu **głęboki tryb ratunkowy**: bez LittleFS i ustawień, tylko Wi-Fi z SDK, AP i `/update`. |
| Brak pamięci przy połączeniu HTTPS (kalendarz) | restart | Próg wolnej pamięci przed połączeniem; znacznik w RTC – po awarii w trakcie TLS pobieranie wstrzymane do ręcznego odświeżenia. |
| Nowy firmware nie łączy się z WiFi | brak dostępu | Po 25 s otwiera AP `Dayseemore-Setup` (captive portal, http://192.168.4.1) z `/update`. Gdy ktoś jest podłączony do AP, próby łączenia STA są wstrzymane (inaczej radio skacze po kanałach i telefon traci połączenie). WiFi bierze z własnej konfiguracji, z zapisu SDK albo z `/wifi.json` oryginału (tylko odczyt). |
| Błąd w kodzie aplikacji → pętla restartów | brak dostępu | **Tryb ratunkowy**: po 3 restartach z wyjątkiem/watchdogiem albo po 4 szybkich włączeniach zasilania startuje tylko WiFi, AP i `/update`, z kodem QR na ekranie. W głębokim trybie ratunkowym ekran jest ciemny. |
| Awaria przed `SafeBoot::begin()` (bardzo wczesna) | → UART | Minimalny kod przed tym punktem. Z naszym bootloaderem poprzednia wersja wraca po 4 nieudanych startach. |
| Zanik zasilania podczas kopiowania przez eboot | → UART | Z naszym bootloaderem instalacja zaczyna się od nowa i się dokańcza. Ze zwykłym nie da się tego wyeliminować; okno trwa kilka sekund. |
| Zanik zasilania podczas zapisu naszego bootloadera | → UART | Jedyna taka chwila, która zostaje: skasowanie i zapis jednego sektora 4 KB, raz w życiu urządzenia. Panel o tym ostrzega, a ten krok jest dobrowolny. |
| Uszkodzenie/sformatowanie LittleFS | oryginał traci CSS/JS panelu, zdjęcia, ustawienia | LittleFS montowany **bez autoformatowania**. Zapis tylko do `/custom/`. Kopie zapasowe `/backup/fs.bin` i `/backup/flash.bin` (pełne 4 MB). |
| Inny układ flash niż w oryginale | oryginał nie znalazłby swojego FS | Ten sam `eagle.flash.4m3m.ld`. `/api/info` pokazuje `layout_ok`. |
| Ktoś w sieci wgrywa dowolny firmware | (tak samo w oryginale) | Opcjonalne hasło panelu (HTTP Basic, użytkownik `admin`). Otwarty AP jest wyłączany, gdy działa połączenie z siecią. |

## 7. Powrót do oryginalnego firmware

1. Panel → Ustawienia → **Przywróć oryginał**. Przeglądarka pobiera
   [`.zip` producenta](https://github.com/GeekMagicClock/smalltv-ultra/raw/main/Ultra-V9.0.50/FW-Smalltv-Ultra-V9.0.50.zip),
   zamienia go w `.gz` (te same skompresowane dane, inne nagłówki) i wysyła; urządzenie sprawdza sumę MD5 wpisaną w panel.
2. Bez panelu albo internetu: otwórz `http://<IP urządzenia>/update` (albo `http://192.168.4.1/update` w trybie AP), wybierz `.zip`
   albo wypakowany `.bin` (strona od razu go sprawdzi i rozpozna „Oryginalny firmware GeekMagic SmallTV-Ultra-V9.0.50”),
   potem kliknij „Wgraj oryginał teraz”.
3. Po restarcie oryginał startuje z dotychczasowymi ustawieniami, bo jego pliki w LittleFS nie były ruszane.

## 8. Ostatnia deska ratunku: UART

Gdy urządzenie w ogóle nie startuje (np. zanik prądu w trakcie kopiowania):
1. Rozkręć obudowę (2 śruby od spodu). Podłącz konwerter USB-UART 3,3 V do TX, RX, GND i 3V3
   (punkty lutownicze opisane na zdjęciu w bazie ESPHome).
2. Zewrzyj GPIO0 z GND i włącz zasilanie.
3. Wgraj kopię: `esptool --chip esp8266 write_flash 0x0 geekmagic-flash-4MB.bin`
   (zrzut z `/backup/flash.bin`) albo sam oryginał: `esptool write_flash 0x0 FW-Smalltv-Ultra-V9.0.50.bin`.

**Zalecenie:** zaraz po pierwszym uruchomieniu własnego firmware pobierz `/backup/flash.bin`
i `/backup/fs.bin` i zachowaj je.

## 9. Stan prac i co trzeba sprawdzić na urządzeniu

Gotowe i sprawdzone w tym środowisku:
* kompilacja (Arduino ESP8266 core 3.1.2, ArduinoJson 7.4.3): ≈610 000 B,
* układ ekranów: ten sam kod rysujący (`screen*.cpp`) skompilowany na PC w symulatorze
  (`tools/sim/`) – podglądy w `docs/img/`,
* odświeżanie ekranów (od 0.8.0): w obu stylach, obu układach pogody i obu językach rysowanie samej zmiany zostawia
  dokładnie te same piksele, co narysowanie całości (`tools/sim/test_redraw.cpp`),
* położenie obrazu (od 0.8.1): kod ekranu z urządzenia (`canvas_tft.cpp`) na udawanym ST7789, dla każdej wartości
  suwaka – podgląd jest równy widocznej części ekranu piksel w piksel, pierścień ma 3 px od każdej krawędzi, a pierścień
  i treść nawzajem się nie zamazują (`tools/sim/test_matrix.cpp`),
* HTTPS: prawdziwy klient z rdzenia i BearSSL łączą się na PC z lokalnym serwerem każdym szyfrem osobno oraz z GitHubem i Frankfurterem
  (`tools/test_tls/run.sh live`),
* terminy z cyklicznością (`schedule.cpp`), mDNS, pakiety MQTT i wyliczanie deszczu: testy jednostkowe (`tools/sim/test.sh`),
* karty, powiadomienia, deszcz, MQTT (prawdziwy broker Mosquitto): właściwy kod firmware uruchomiony na PC w emulatorze
  rdzenia ESP8266,
* formularze multipart (`web_form.cpp`, od wersji 0.7.1): serwer WWW z rdzenia na PC z wykrywaniem błędów pamięci
  (`tools/test_web_form/run.sh`). Biblioteka z rdzenia 3.1.2 w tej funkcji czyta i pisze poza tablicą pól, a przy urwanym
  połączeniu czeka bez końca (`run.sh stock` to pokazuje), dlatego firmware podstawia własną wersję,
* panel WWW w Chromium na atrapie API (zapis ustawień, motywy, wyszukiwanie miejscowości, skan Wi-Fi),
* bootloader i nagłówek w naszym obrazie identyczne z oryginałem; budżet OTA w obie strony z zapasem,
* stały bootloader (od 0.9.0): właściwy `boot.bin` w QEMU (procesor ESP8266) i ten sam kod na PC z wykrywaniem błędów pamięci.
  Prąd znika kolejno przy każdej operacji na flash, a potem jeszcze raz w trakcie naprawy; urządzenie musi zawsze skończyć
  z kompletną, działającą wersją. Także na prawdziwych obrazach (0.8.4 ↔ oryginał 9.0.50) i razem z kodem firmware na
  prawdziwym LittleFS (`tools/test_boot/run.sh`),
* logika strony `/update` w Chromium na atrapie urządzenia: przepuszcza oryginał (rozpoznany jako
  „SmallTV-Ultra-V9.0.50”) i nasz `.gz`; blokuje obraz „w jedną stronę”, obraz bez eboot i śmieci;
  automatycznie kompresuje za duży obraz,
* gzip z przeglądarki i `gzip -9` rozpakowują się kodem `uzlib` bootloadera bajt w bajt.

Nie sprawdzone (wymaga urządzenia). Najlepiej sprawdzić to przy pierwszym uruchomieniu z podpiętym UART-em:
* wersja 0.7.0: nowy sterownik ekranu (`st7789.cpp`, te same rejestry co wcześniej), nazwa `.local`, MQTT z Home Assistant,
* wersja 0.7.1: wgranie firmware, panelu i kopii oryginału przez nowe czytanie formularzy (`web_form.cpp`),
* wersja 0.8.0: wygląd nowych ekranów na prawdziwej matrycy, zwłaszcza cienki pierścień przy krawędzi obudowy,
* wersja 0.8.1: ile linii naprawdę zasłania obudowa (suwak położenia obrazu),
* wersja 0.9.0: włączenie ochrony aktualizacji i instalacja nowym bootloaderem. Sam bootloader działa na prawdziwym urządzeniu; instalacja
  z LittleFS i powrót do poprzedniej wersji są na razie sprawdzone tylko w symulacji,
* kolory i orientacja ekranu (rejestry w `st7789.cpp`),
* polaryzacja podświetlenia,
* faktyczny format i zawartość `/wifi.json` (czy hasło jest jawne od wersji 9.0.32),
* stabilność przy WiFi + serwerze WWW + ekranie (RAM), zwłaszcza zrzut ekranu dla panelu (2 sprite'y, ~16 KB),
* pobieranie pogody i jakości powietrza z Open-Meteo po HTTP (z tego środowiska serwery Open-Meteo były niedostępne),
* wydajność rysowania czcionek wygładzanych (odświeżanie minutnika co sekundę).

## 10. Kierunki rozwoju

Na szkielecie można budować własne „ekrany”: zegar, pogoda (np. open-meteo bez klucza API), wyświetlanie
zdjęć/GIF-ów z istniejącego albumu w LittleFS, liczniki, REST API do wysyłania obrazów.
Treści bez zmiany firmware: [własne karty i powiadomienia](INTEGRATIONS-PL.md). Ograniczeniem jest RAM (~40 KB wolnej sterty w trakcie pracy).
Pełny bufor ramki 240×240×16 bit (115 KB) się nie zmieści, dlatego rysujemy bezpośrednio albo małymi sprite'ami.
