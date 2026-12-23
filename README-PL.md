# Dayseemore OS

**SMART DISPLAY FIRMWARE** · *More to see. Every day.*

[English](README.md) · **Polski**

Własny firmware dla GeekMagic SmallTV Ultra (ESP8266, ekran 240×240), wgrywany przez WiFi.
Najważniejsze założenie: **zawsze da się go podmienić przez WiFi i wrócić do oryginalnego firmware**.

Szczegółowa analiza oryginału, mapa pamięci, budżet rozmiaru i ryzyka: **[docs/ANALYSIS-PL.md](docs/ANALYSIS-PL.md)**.

> Status: wersja 0.10.0. Język: **angielski domyślnie**, polski do wyboru w panelu (Settings → Język / Language).
>
> **Instalacja:** plik `release/dayseemore-os-v0.10.0.bin.gz`, instrukcja w [release/README-PL.md](release/README-PL.md).

Każdy ekran ma dwa style do wyboru w panelu, **Obwód** (domyślny) i **Pole**:

![Ekrany w stylu Obwód](docs/img/podglad_ekranow.png)

![Ekrany w stylu Pole](docs/img/podglad_pole.png)

## Co potrafi

* **moduły i Store**: nowe urządzenie ma na początku pogodę, zegar, minutnik, stoper i własne karty; resztę dodajesz w panelu →
  **Moduły**. Kalendarz, Gmail, zadania, Pomodoro, przypomnienia, kursy NBP, dzień roku, status internetu i powiadomienia są wbudowane;
  kolejne 28 pochodzi ze [Store](https://github.com/matbar87/dayseemore-store): cena prądu, zorza, święta, szyby rano, pyłki,
  gniazdka Shelly i Tasmota, paczki, wywóz śmieci… Nowe pojawiają się bez aktualizacji firmware, można też napisać własny:
  [docs/MODULES-PL.md](docs/MODULES-PL.md),
* **dwa style ekranów** (panel → Wygląd) z tymi samymi danymi: *Obwód* pokazuje postęp odliczania, porę dnia albo
  dzisiejsze wydarzenia przy krawędzi ekranu; w *Polu* góra ekranu jest płaszczyzną koloru, a odliczanie to poziom,
  który opada razem z czasem,
* **ekran pogody**: zegar, data na zmianę z adresem panelu, temperatura teraz i odczuwalna, min/max dziś, ikona,
  wilgotność, szansa opadów, wiatr z kierunkiem, wschód i zachód słońca, indeks UV, ciśnienie i jakość powietrza
  (European AQI). Dwa układy do wyboru: duży zegar i trzy strony danych (domyślny; następna strona co 1–6 s,
  na początek co 2 s) albo wszystko naraz. Dane: Open-Meteo, bez klucza API,
* **minutnik**: odliczanie g:m:s albo do wskazanego terminu z cyklicznością (jednorazowo, codziennie,
  dni robocze, co tydzień, co miesiąc, co roku); alarm = miganie całego ekranu na pełnej jasności,
* **stoper**: ręczny (start/pauza w panelu) albo liczony od terminu z cyklicznością,
* **kalendarz Google**: bieżące / najbliższe dzisiejsze wydarzenie i kolejne, z wybranych kalendarzy,
  przez własny skrypt Apps Script (HTTPS z weryfikacją certyfikatu) – instrukcja: [docs/CALENDAR-PL.md](docs/CALENDAR-PL.md);
  wydarzenia na ekranie zmieniają się co ustawioną liczbę sekund, odświeżanie co 5 min … raz na dobę,
  po awarii pobierania automatyczne ponowienie (10/20 min), po 3 awariach z rzędu pauza do odświeżenia w panelu,
* **prognoza na jutro i pojutrze** (osobny ekran): opis i ikona, min/max, średnia temperatura w dzień (9–18),
  prawdopodobieństwo i suma opadów, maks. wiatr; te same dane w panelu (Pogoda),
* **następne wydarzenie** z odliczaniem do startu (osobny ekran),
* **Pomodoro**: sesje skupienia i przerwy, dzienny cel, statystyki z 7 dni; koniec fazy przejmuje ekran,
* **Gmail** (opcjonalnie, ten sam skrypt): nowe nieprzeczytane z dziś, nadawca i temat 3 najnowszych,
  osobny interwał odświeżania (tak samo zadania i kalendarz),
* **Google Tasks** (opcjonalnie, ten sam skrypt z usługą „Google Tasks API”): zadania na dziś, zaległe,
  liczba otwartych i najbliższy termin,
* **Smart Reminder**: do 6 przypomnień (leki, podlewanie, rachunki…) jednorazowych lub cyklicznych –
  codziennie, dni robocze, co tydzień, co miesiąc, co roku albo **co N dni**; w terminie ekran przypomnienia
  przejmuje wyświetlacz (ekran miga), potwierdzenie „Zrobione” w panelu (`POST /api/reminder i=N|all`), a potem
  wraca poprzedni ekran,
* **szczegółowa jakość powietrza**: PM2.5, PM10, NO₂, O₃, prognoza AQI na 12 h i najlepsza pora na wietrzenie,
* **kursy walut NBP** (tabela A, w złotych; domyślnie EUR, GBP, USD i złoto) z wykresem 30 notowań –
  pobierane przez [Frankfurter](https://frankfurter.dev/) po starcie oraz w dni robocze od 12:20, aż pojawi się dzisiejszy kurs,
* **własne karty**: do 6 własnych ekranów (tytuł, duża wartość, opis, wykres) zasilanych Twoim skryptem Google
  albo zapytaniem HTTP – bez zmiany firmware, instrukcja: [docs/INTEGRATIONS-PL.md](docs/INTEGRATIONS-PL.md),
  oraz **[24 gotowe karty](docs/CARDS-PL.md)** do wklejenia w skrypcie: wywóz śmieci, paczki, rachunki, budżet, odjazdy, pranie, cena prądu…
* **powiadomienia** z telefonu, skryptu albo Home Assistant: krótki komunikat na cały ekran z czasem i ważnością,
* **[aplikacja na Androida](android/README-PL.md)** ([pobierz APK](https://github.com/matbar87/dayseemore-os/releases/download/app/dayseemore-app.apk)):
  znajduje urządzenia w sieci, podgląd na żywo, minutnik, stoper i Pomodoro z ustawieniami, wiadomości na ekran,
  ustawienia wpisywane raz dla kilku urządzeń,
* **MQTT** z automatycznym wykrywaniem w Home Assistant (opcjonalnie): ekran, jasność, rotacja, powiadomienia,
  minutnik i Pomodoro,
* **deszcz na 2 godziny**: kiedy zacznie i przestanie padać, z opadów co 15 minut; w rotacji tylko, gdy się na to zanosi,
* **zegar nocny** (opcjonalnie): w godzinach nocnych duże, ciemnoczerwone cyfry i temperatura na dworze zamiast rotacji,
* **spójne kolory**: wszystkie ekrany korzystają z palety wybranego motywu (osobne kolory mają tylko alarmy,
  skala jakości powietrza i zegar nocny),
* **dzień roku**: numer dnia, postęp roku, dni do końca, tydzień ISO,
* **status internetu**: ping (ICMP) do routera i 1.1.1.1 co 20 s, straty, sygnał Wi-Fi, historia 10 min,
* przełączanie ekranów z panelu i automatyczna rotacja (domyślnie po 6 s, jeden czas dla wszystkich albo osobny dla każdego, własna kolejność,
  okna czasowe – np. Pomodoro tylko 8:00–17:00),
* położenie obrazu (panel → Wygląd): obudowa zasłania dolne linie matrycy (domyślnie 8 px), więc obraz jest układany
  tylko na widocznej części; podgląd w panelu i aplikacji pokazuje dokładnie tę część,
* **powrót do oryginału jednym kliknięciem**: panel pobiera oryginalny firmware z [repozytorium producenta](https://github.com/GeekMagicClock/smalltv-ultra/tree/main/Ultra-V9.0.50)
  i go wgrywa (urządzenie sprawdza sumę MD5); kopię można też zapisać na urządzeniu na później,
* **panel WWW po angielsku lub polsku** (działa też na telefonie od 360 px szerokości): podgląd ekranu na żywo, wyszukiwarka miejscowości, interwał pogody, 17 gotowych motywów (domyślnie Bursztyn)
  i 7 kolorów do wyboru (zmiana widoczna od razu), jasność i tryb nocny, Wi-Fi ze skanowaniem, strefa czasowa,
  hasło panelu, restart, reset ustawień, aktualizacja firmware, kopia ustawień w przeglądarce i w pliku,
  test kolorów (ciemne szarości i kolory linii z motywów) z wyborem krzywej gamma matrycy (gdy ciemne tło świeci
  za mocno albo wpada w barwę),
* **aktualizacja z panelu**: panel sprawdza wersję na GitHubie i wgrywa ją jednym kliknięciem,
* **ochrona aktualizacji** (opcjonalna, włączana w panelu): stały bootloader dokańcza aktualizację przerwaną brakiem prądu,
  a gdy nowa wersja nie działa, poprzednia wraca sama; można też wrócić do niej z panelu,
* `/update`: wgrywanie firmware z walidacją w przeglądarce i na urządzeniu (także wnętrza plików `.gz`:
  nagłówek obrazu i rozmiar po rozpakowaniu) oraz sumą MD5 sprawdzaną przed zleceniem kopii.
  Rozpoznaje oryginał GeekMagic, sam kompresuje za duże obrazy i blokuje obrazy, po których nie byłoby powrotu,
* ochrona przed żądaniami z obcych stron (sprawdzanie nagłówków Origin/Host) i opcjonalne hasło panelu,
* **kody QR zamiast wpisywania adresów**: bez WiFi ekran pokazuje kod łączący z siecią `Dayseemore-Setup`, a potem kod
  otwierający panel (http://192.168.4.1); po połączeniu z domową siecią – kod z nowym adresem
  (przez 10 s, można wyłączyć w panelu: Zegar),
* tryb ratunkowy po powtarzających się awariach lub 4 szybkich włączeniach zasilania (wtedy bez hasła panelu,
  gdyby zostało zapomniane), z kodem QR na ekranie; gdy awarie trwają także w nim – tryb głęboki bez systemu plików,
  ustawień i ekranu,
* kopie zapasowe: `/backup/flash.bin` (całe 4 MB) i `/backup/fs.bin` (LittleFS),
* nie modyfikuje danych oryginalnego firmware. WiFi i jasność czyta z jego plików tylko do odczytu.

## Budowanie

```bash
./build.sh
```

Przy pierwszym uruchomieniu `tools/setup_toolchain.sh` pobierze do `.sdk/` z GitHuba: Arduino ESP8266 core 3.1.2
(ta sama wersja co u producenta), ArduinoJson 7.4.3 i arduino-cli. Potrzebne są też `ctags`
(np. `apt install universal-ctags`) i pakiet `zopfli` (`python3 -m pip install zopfli==0.2.3.post1`; bez niego build się nie uda). Wynik trafia do `build/geekmagic_custom.bin` i `.bin.gz`,
a na końcu uruchamia się automatyczna kontrola `tools/check_image.py`.

### Gotowy plik w repozytorium

Aktualna wersja leży w katalogu **[release/](release/)** – `dayseemore-os-v<wersja>.bin.gz` (do wgrania),
`panel.gz` (panel WWW), `latest.json` (dla aktualizacji z panelu), sumy SHA-256 i wynik `check_image.py`. Oryginału tu nie ma (należy do GeekMagic) – instrukcja mówi, skąd go
pobrać, a `tools/get_stock.sh` pobiera go i sprawdza.
Instrukcja instalacji (który plik, jak wgrać, jak dodać kopię oryginału): **[release/README-PL.md](release/README-PL.md)**.
Po buildzie katalog odświeża `tools/update_release.sh` (kopiuje tylko obraz „BEZPIECZNY”).

### Gotowy plik z GitHuba

Workflow `.github/workflows/firmware.yml` uruchamia testy i build **tylko** po pushu na `main`, tagu `v*`
albo ręcznym uruchomieniu (gałęzie robocze niczego nie budują). Na `main` publikuje wydanie
**Releases → `v<wersja>`** z plikiem `geekmagic_custom.bin.gz` (do wgrania), `panel.gz`, sumami SHA-256 i wynikiem `check_image.py`.

## Pierwsze wgranie (z oryginalnego firmware)

1. Sprawdź obraz:

   ```bash
   python3 tools/check_image.py build/geekmagic_custom.bin.gz
   ```

2. Wejdź na `http://<IP urządzenia>/update` (strona oryginalnego firmware) i wgraj **`release/dayseemore-os-v<wersja>.bin.gz`**
   (albo własny `build/geekmagic_custom.bin.gz`).
   Surowy `.bin` (≈612 KB) jest większy niż limit strony oryginału (536 KB), wersja `.gz` (≈430 KB) się mieści.
3. Po restarcie otwórz `http://<IP>/` (lub `http://dayseemore.local/`).
   Jeśli urządzenie nie połączy się z WiFi, zeskanuj kody QR z jego ekranu (łączą z siecią `Dayseemore-Setup`
   i otwierają panel).
   Przy pierwszym wejściu przeglądarka pobiera panel z GitHuba i zapisuje go na urządzeniu (kilka sekund). Bez internetu
   w przeglądarce wskaż plik `release/panel.gz` ręcznie.
4. **Od razu pobierz kopie** `/backup/flash.bin` i `/backup/fs.bin`.

## Powrót do oryginału

Panel → **Ustawienia → Powrót do oryginalnego firmware → Przywróć oryginał**: przeglądarka pobierze oryginalny firmware
ze strony producenta na GitHubie, a urządzenie go wgra. Bez internetu w przeglądarce pobierz wcześniej [`.zip` producenta](https://github.com/GeekMagicClock/smalltv-ultra/raw/main/Ultra-V9.0.50/FW-Smalltv-Ultra-V9.0.50.zip)
i wybierz go na stronie `http://<IP>/update` (nie trzeba go rozpakowywać) albo zapisz kopię na urządzeniu
(**Zapisz kopię na urządzeniu**, 364 KB) i przywracaj z niej w dowolnej chwili.

## Aktualizacja tego firmware do nowszej wersji

Od wersji 0.7.0 nowa wersja mieści się obok działającej i wgrywa się **bezpośrednio**:

* panel → **Ustawienia → Oprogramowanie → Sprawdź aktualizację → Zaktualizuj** (plik z GitHuba, suma MD5 sprawdzana na urządzeniu),
* albo ręcznie: `http://<IP>/update` i plik `release/dayseemore-os-v<wersja>.bin.gz`.

Po aktualizacji przeglądarka sama zapisuje na urządzeniu pasujący panel.

**Ochrona aktualizacji** (od 0.9.0): panel → Ustawienia → **Ochrona aktualizacji → Włącz ochronę** wymienia program startowy
urządzenia (pierwsze 4 KB pamięci flash) na [stały](bootloader/boot.c). Od tej chwili:

* instalacja przerwana brakiem prądu zaczyna się od nowa i sama się dokańcza,
* nową wersję, która 4 razy z rzędu nie uruchomi się poprawnie, zastępuje poprzednia,
* poprzednia wersja zostaje na urządzeniu i można ją przywrócić z panelu. Zajmuje ok. 430 KB,
  a pierwsza aktualizacja z włączoną ochroną odbywa się jeszcze bez niej. Gdy brakuje miejsca, panel pokazuje, które zdjęcia
  wgrane w oryginalnym firmware możesz usunąć. Pliki samego oryginału zostają, bo wymaga ich powrót do niego.

To dobrowolne. Zapis 4 KB trwa ułamek sekundy, ale brak prądu właśnie wtedy oznacza naprawę przez UART, dlatego najpierw
pobierz `/backup/flash.bin`. Bez ochrony aktualizacje działają tak jak dotąd.

**Z wersji 0.6.3 lub starszej** (≈670 KB, wolne tylko ≈377 KB) pierwsza aktualizacja idzie jeszcze w dwóch krokach:

1. panel → Ustawienia → **Przywróć oryginał** (kopia zapisana wcześniej na urządzeniu) albo wgraj
   oryginalny `FW-Smalltv-Ultra-V9.0.50.bin` przez `/update`,
2. na stronie `/update` oryginału wgraj nowy `release/dayseemore-os-v<wersja>.bin.gz` (limit oryginału 536 KB).

Ustawienia (`/custom/config.txt`) i kopia oryginału zwykle zostają w pamięci urządzenia, ale zdarza się,
że po przejściu przez oryginał plik ustawień znika. Panel trzyma więc kopię ustawień (bez haseł) w przeglądarce
i gdy urządzenie zgłosi puste ustawienia, proponuje ich przywrócenie jednym kliknięciem (m.in. adres i token
kalendarza – skryptu Apps Script nie trzeba wtedy zmieniać). Plik z ustawieniami można też pobrać i wczytać
w panelu → Ustawienia → Kopia ustawień. `build.sh` wypisuje, czy
dana wersja zaktualizuje się bezpośrednio, czy wymaga drogi przez oryginał.
Szczegóły i procedura awaryjna przez UART: [docs/ANALYSIS-PL.md](docs/ANALYSIS-PL.md#7-powrót-do-oryginalnego-firmware).

## Struktura

```
firmware/geekmagic_custom/   kod firmware:
  main.cpp                     Wi-Fi, serwer WWW i API panelu
  screen.cpp, screen_tools.cpp układ ekranów (pogoda / minutnik, stoper, alarm) - wspólny z symulatorem
  ui.cpp                       wybór i rotacja ekranów, odświeżanie, alarm, tryb nocny, kiedy pokazać kod QR (qr.cpp)
  weather.cpp, rain.cpp        Open-Meteo: prognoza, jakość powietrza, deszcz na 2 godziny
  cards.cpp, notify.cpp        własne karty i powiadomienia
  modules.cpp, expr.cpp        moduły ze Store i wyrażenia w ich przepisach
  mqtt.cpp                     MQTT i wykrywanie w Home Assistant
  timers.cpp, schedule.cpp     minutnik, stoper, terminy z cyklicznością
  settings.cpp                 ustawienia (/custom/config.txt), motywy w themes.h
  ota.cpp, safe_boot.cpp       bezpieczna aktualizacja, tryb ratunkowy, kopie zapasowe
  boot.cpp                     poprzednia wersja i zadania dla stałego bootloadera
  st7789.cpp, mdns.cpp         własny sterownik ekranu i nazwa .local (mniejsze niż biblioteki)
bootloader/                  stały bootloader (boot.c, na podstawie eboot) i jego sprawdzony plik boot.bin
web/panel.html               panel WWW -> build/panel.gz, trzymany w pamięci plików urządzenia (nie w obrazie firmware)
web/update.html              strona /update i instalacja panelu, w obrazie firmware (web_update.h; tools/make_web.py)
web/calendar_apps_script.gs  skrypt Google Apps Script (panel wstawia token i włączone usługi)
examples/                    gotowe własne karty do skryptu: karty*.gs po polsku, cards*.gs po angielsku
fonts/, tools/make_fonts.py  czcionka Barlow (OFL) -> własny kompaktowy format GMF (RLE, 4-bit alfa) z polskimi znakami (fonts.cpp),
                             rysowany przez font_render.cpp (wspólny z symulatorem)
tools/sim/                   symulator ekranu na PC (render.sh -> docs/img/) i testy (test.sh)
tools/test_web_form/         test formularzy multipart: serwer WWW z rdzenia uruchomiony na PC (run.sh)
tools/test_boot/             testy bootloadera: zanik zasilania przy każdej operacji na flash, na PC i w QEMU (run.sh)
tools/test_cards/            testy gotowych kart na atrapach usług Google (node test.js)
tools/test_modules/          testy modułów na PC: przepisy, gotowe dane, karty Google (run.sh)
tools/test_tls/              test HTTPS: klient z urządzenia i prawdziwe serwery, na PC (run.sh live)
tools/test_panel/            testy panelu w przeglądarce z udawanym urządzeniem i Store (run.sh)
tools/check_image.py         walidacja obrazu i budżetu OTA przed wgraniem
tools/setup_toolchain.sh     instalacja środowiska budowania
tools/update_release.sh      kopiowanie zbudowanego obrazu do release/
tools/update_app.sh          sprawdza podpisaną aplikację na Androida i kopiuje ją do release/
build.sh                     budowanie z ustawieniami zgodnymi z oryginałem (4M3M, DIO, 40 MHz)
release/                     aktualny firmware (.bin.gz, sumy, wynik check_image) i instrukcja instalacji
android/                     Dayseemore App na telefony z Androidem (Kotlin)
tools/get_stock.sh           pobiera i sprawdza oryginalny firmware od producenta (nie jest tu rozpowszechniany)
docs/                        ANALYSIS.md (analiza oryginału), CALENDAR.md (Google), INTEGRATIONS.md (karty, powiadomienia, MQTT), CARDS.md (gotowe karty), MODULES.md (moduły i Store); wersje polskie: *-PL.md
```

## Licencja i zastrzeżenia

Dayseemore OS jest open source na **[licencji MIT](LICENSE)**: możesz go używać, zmieniać, forkować
i rozpowszechniać, także komercyjnie, pod warunkiem zachowania informacji o autorze i treści licencji.
Komponenty innych autorów mają własne licencje – patrz [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

**Na własną odpowiedzialność.** To nieoficjalny firmware. Nie jest tworzony, zatwierdzany ani wspierany
przez GeekMagic; nazwy „GeekMagic” i „SmallTV” służą tylko do wskazania urządzenia. Wgranie może skutkować
utratą gwarancji producenta. Projekt dba o zachowanie drogi powrotu do oryginału (sprawdzanie obrazów,
ochrona aktualizacji, tryb ratunkowy), ale zanik zasilania w trakcie wgrywania albo usterka sprzętu mogą
wymagać wgrania przez UART. Oprogramowanie jest dostarczane bez żadnej gwarancji (patrz licencja).
