# Ekran „Dom”: stan urządzeń w sieci domowej

[English](HOME.md) · **Polski**

Ekran **Dom** pokazuje, co robią urządzenia w domu: czy gniazdko jest włączone i ile bierze prądu, jak ustawiona jest
klimatyzacja, co mierzy oczyszczacz, gdzie jest odkurzacz, co gra telewizor albo głośnik.
Zegar pyta urządzenia **wprost przez Wi-Fi**: bez Home Assistant, bez konta Google Home i bez chmury.
Tylko odczytuje stan – niczego nie włącza ani nie wyłącza.

![Lista](img/50_dom_lista.png)

## Co jest obsługiwane

| Urządzenia | Co widać | Potrzebny klucz? |
|---|---|---|
| Gniazdka, listwy i żarówki Tuya / Smart Life (protokół 3.3, 3.4, 3.5) | wł. / wył., „2 z 4” dla listew, moc w W, jeśli gniazdko ją mierzy | **tak**, raz |
| Klimatyzacje Gree i pokrewne (Sinclair i inne) z modułem Wi-Fi aplikacji Gree+ / EWPE Smart | tryb i ustawiona temperatura; po wyłączeniu temperatura w pokoju | nie |
| Oczyszczacze Xiaomi | PM2.5, wł. / wył. | **tak**, raz |
| Odkurzacze Xiaomi / Roborock / Dreame / Roidmi / Viomi | sprząta, wraca, w bazie, pauza, błąd, bateria | **tak**, raz |
| Chromecast, Google TV, Nest Hub, głośniki Google | uruchomiona aplikacja albo to, co jest przesyłane | nie |
| Sonos, także IKEA SYMFONISK | tytuł utworu, pauza, cisza | nie |

Samo Google Home nie ma interfejsu, z którego takie urządzenie mogłoby skorzystać, ale nie jest ono potrzebne: zegar rozmawia
z tymi samymi urządzeniami bez niego. Głośnik, którego w Polsce nie da się podpiąć do Google Home, tutaj też działa.

> **Stan prac:** protokoły zostały sprawdzone na komputerze z emulatorami opartymi na bibliotekach wymienionych na końcu,
> a nie na prawdziwych urządzeniach każdego rodzaju. Jeśli coś nie działa, zgłoś model i wyświetlany napis.

## Konfiguracja

1. Panel → **Dom** → **Znajdź urządzenia**. Po ok. 10 sekundach pojawi się lista; przy wybranych kliknij **Dodaj**.
2. Nadaj nazwy i ustaw kolejność przyciskiem ▲ (najwyżej 24 urządzenia; do 4 urządzeń ekran pokazuje duże karty).
3. Wpisz klucze Tuya i Xiaomi (niżej) i kliknij **Zapisz**.

Zegar i urządzenia muszą być w tej samej sieci (sieć dla gości albo „izolacja klientów” to blokuje).
Gdy router zmieni adresy, zegar sam znajdzie urządzenia ponownie.

### Klucze Tuya

Każde urządzenie Tuya szyfruje rozmowę w sieci lokalnej własnym kluczem, który wydają tylko serwery Tuya:

1. Załóż bezpłatne konto na [platform.tuya.com](https://platform.tuya.com), a w nim projekt *Cloud* (centrum danych dla
   Polski: *Central Europe*).
2. W projekcie: *Devices → Link App Account → Add App Account* i zeskanuj kod QR aplikacją Smart Life albo Tuya Smart.
3. Na komputerze z Pythonem: `pip install tinytuya`, potem `python -m tinytuya wizard`
   ([szczegóły](https://github.com/jasonacox/tinytuya#setup-wizard---getting-local-keys)).
4. Zawartość powstałego pliku `devices.json` wklej w panelu → Dom → *Klucze Tuya i Xiaomi* i kliknij **Dodaj z listy**.

Konto Tuya służy tylko do pobrania kluczy: okres próbny może się skończyć, a zegar działa dalej. Klucz zmienia się po
usunięciu urządzenia z aplikacji i ponownym dodaniu.

### Tokeny Xiaomi

Uruchom na komputerze [Xiaomi Cloud Tokens Extractor](https://github.com/PiotrMachowski/Xiaomi-cloud-tokens-extractor),
zaloguj się kontem Mi Home i wklej wypisaną listę w to samo miejsce.

### Sonos / SYMFONISK

W aplikacji Sonos opcja **UPnP** (Ustawienia → … → Zabezpieczenia połączenia) musi zostać włączona; domyślnie jest.

## Co znaczą napisy

| Napis | Znaczenie |
|---|---|
| `offline` | urządzenie kilka razy nie odpowiedziało: odłączone od prądu, poza zasięgiem albo zmieniło adres (szukane co 5 min) |
| `brak klucza` | Tuya albo Xiaomi bez klucza |
| `zły klucz?` | urządzenie odpowiada, ale nie da się go odczytać: zwykle stary klucz, czasem inna aplikacja zajmuje jedyne połączenie lokalne |
| `nieobsługiwane` | nieznany model Xiaomi |

Odczyt odświeża się mniej więcej co 30 sekund; zmiany na Chromecastach pojawiają się od razu.

## Bezpieczeństwo

Klucze są tylko w pamięci zegara (`/custom/home.txt`). Panel i API nigdy ich nie zwracają, a przywrócenie ustawień
fabrycznych je kasuje. **Są** natomiast w pełnych kopiach pamięci (`/backup/flash.bin`, `/backup/fs.bin`), więc nie
udostępniaj tych plików. Jeśli z sieci korzystają obcy, ustaw hasło panelu. Kopia ustawień nie zawiera listy urządzeń.

## Dla programistów

* `home_proto.cpp` – pakiety i szyfrowanie (bez sieci), `home.cpp` – szukanie i odczyt, `mdns.cpp` – mały mDNS, który obsługuje
  też `http://<nazwa>.local/`, `screen_home.cpp` – ekran.
* `tools/test_home/run.sh` – testy na pakietach wygenerowanych bibliotekami referencyjnymi (także w CI).
* `tools/test_home/run_e2e.sh` – `home.cpp` i `mdns.cpp` na PC przeciw `emulator.py` (wymaga pakietów Pythona wymienionych niżej).
* API: `GET /api/home`, `POST /api/home` (`d` = wiersze `rodzaj⇥id⇥IP⇥klucz szesnastkowo⇥nazwa`; klucz `-` = bez zmian), `POST /api/home/scan`.

Kod jest napisany od zera. Protokoły sprawdzono z bibliotekami
[tinytuya](https://github.com/jasonacox/tinytuya), [greeclimate](https://github.com/cmroche/greeclimate),
[python-miio](https://github.com/rytilahti/python-miio), [SoCo](https://github.com/SoCo/SoCo) i
[pychromecast](https://github.com/home-assistant-libs/pychromecast) – dziękujemy!
