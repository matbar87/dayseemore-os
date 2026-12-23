# Dayseemore App (Android)

[English](README.md) · **Polski**

Aplikacja na telefon do urządzeń z [Dayseemore OS](../README-PL.md) 0.7.0 lub nowszym. Rozmawia prosto z urządzeniem przez
domowe Wi-Fi: bez konta, bez chmury i bez dostępu spoza domu. Android 8 lub nowszy.

## Co potrafi

* **Urządzenia**: znajduje wszystkie GeekMagic SmallTV w sieci (sprawdza adresy sieci Wi-Fi, w której jest telefon)
  i pokazuje je z adresem i wersją firmware. Rozpoznaje je po numerze układu, więc nowy adres IP ani dwa urządzenia
  o tej samej nazwie nie przeszkadzają. Egzemplarze z oryginalnym firmware też są na liście; aplikacja może tylko
  otworzyć ich stronę,
* **panel każdego urządzenia** w oknie aplikacji, ze wszystkimi ustawieniami,
* **ustawienia wpisywane raz dla kilku urządzeń**: zaznacz wybrane albo wszystkie i otwórz wspólny panel. Każde „Zapisz”
  trafia do wszystkich zaznaczonych, osobna zostaje tylko nazwa urządzenia. Te, które nie odpowiedziały, są wymienione
  z nazwy i można ponowić zapis,
* **pulpit**: podgląd na żywo, poprzedni / następny ekran, zmienianie ekranów, minutnik (5–45 min jednym dotknięciem),
  Pomodoro, stoper, wiadomość na ekran, jasność, przypomnienia w terminie. Kolory pochodzą z motywu urządzenia,
* **ustawienia minutnika, stopera i Pomodoro pod jednym dotknięciem** (ikona suwaków na karcie albo same cyfry):
  dowolny czas w godzinach, minutach i sekundach, odliczanie do daty albo start o wybranej porze (także powtarzany),
  stoper liczący od daty, długość sesji i przerw Pomodoro, cel dzienny, nazwa na ekranie, długość alarmu,
* **bez otwierania aplikacji**: kafelki w Szybkich ustawieniach (minutnik, Pomodoro), skróty pod ikoną,
  *Udostępnij → Na ekran* i to samo dla zaznaczonego tekstu,
* **powiadomienia z telefonu** na ekranie urządzenia (tylko w wariancie `full`, niżej): domyślnie wyłączone, tylko z wybranych aplikacji, opcjonalnie bez
  treści. Hasła jednorazowe, powiadomienia ciche i zatrzymane przez „Nie przeszkadzać” są pomijane.

Pulpit, kafelki, skróty, wiadomości i powiadomienia dotyczą urządzenia wybranego na liście.

## Pobieranie

[dayseemore-app.apk](https://github.com/matbar87/dayseemore-os/releases/download/app/dayseemore-app.apk) – zawsze
najnowsza wersja, wariant `basic` ([strona wydania](https://github.com/matbar87/dayseemore-os/releases/tag/app)). Nowszy
plik APK instaluje się na starszym i zachowuje ustawienia.

## Dwa warianty

| Wariant | Powiadomienia z telefonu | Instalacja |
|---|---|---|
| `basic` | nie | prosto z pliku APK |
| `full` | tak | z komputera (`adb install`) albo z Google Play |

Play Protect blokuje instalację z pliku (z przeglądarki, Dysku, komunikatora) aplikacji, które mogą czytać powiadomienia,
komunikatem „Aplikacja została zablokowana, aby chronić urządzenie”. Dlatego `basic` w ogóle nie prosi o ten dostęp.
Oba warianty to ta sama aplikacja: jeden zastępuje drugi i zachowuje ustawienia, jeśli są podpisane tym samym kluczem.

## Prywatność

Hasło do panelu i lista aplikacji są w prywatnej pamięci aplikacji i nie trafiają do kopii zapasowej. Zanim aplikacja
wyśle hasło albo powiadomienie, sprawdza bez wysyłania danych, czy pod adresem naprawdę jest wybrane urządzenie.
Połączenie to zwykłe HTTP, bo urządzenie nie ma HTTPS: ktoś w Twojej sieci Wi-Fi mógłby je podejrzeć.

## Budowanie

JDK 17 lub nowszy i Android SDK (platforma 36):

```
cd android
./gradlew test assembleBasicDebug   # app/build/outputs/apk/basic/debug/
./gradlew assembleFullDebug         # app/build/outputs/apk/full/debug/
```

Wydanie jest podpisywane tylko wtedy, gdy są ustawione `DAYSEEMORE_KEYSTORE` (ścieżka), `DAYSEEMORE_KEYSTORE_PASSWORD`
i ewentualnie `DAYSEEMORE_KEY_ALIAS`, `DAYSEEMORE_KEY_PASSWORD`. Klucza nigdy nie ma w repozytorium.

**Publikowanie:** podnieś `versionCode` i `versionName`, uzupełnij [RELEASE_NOTES.md](RELEASE_NOTES.md), zbuduj `basic`,
uruchom `tools/update_app.sh <apk>` i zrób commit. Skrypt przyjmuje tylko APK podpisany tym samym kluczem co wcześniej, bo
innego telefon nie zainstaluje jako aktualizacji. Po scaleniu z `main` workflow `.github/workflows/app.yml` podmienia plik
w Releases (znacznik `app`).

Bez bibliotek poza standardową Kotlina. Czcionka: Barlow (SIL OFL 1.1, `app/src/main/assets/OFL.txt`).
