# Dayseemore OS – gotowy firmware

[English](README.md) · **Polski**

> **Na własną odpowiedzialność:** nieoficjalny firmware, niezwiązany z GeekMagic; może skutkować utratą gwarancji. Bez gwarancji – patrz [LICENSE](../LICENSE).

| Plik | Co to jest | Kiedy go użyć |
|---|---|---|
| **`dayseemore-os-v0.8.4.bin.gz`** | Dayseemore OS, aktualna wersja | **instalacja / aktualizacja** – wgraj go przez `http://<IP urządzenia>/update` |
| `panel.gz` | panel WWW tej wersji, trzymany w pamięci plików urządzenia | przeglądarka instaluje go sama; ręcznie tylko, gdy nie ma ona internetu |
| `latest.json` | wersja, rozmiar i MD5 | czyta go panel przy sprawdzaniu aktualizacji |
| `SHA256SUMS.txt` | sumy SHA-256 firmware i panelu | sprawdzenie pobranego pliku (`sha256sum -c SHA256SUMS.txt`) |
| `dayseemore-app.apk` | [aplikacja na Androida](../android/README-PL.md), najnowsza wersja | zainstaluj na telefonie; ten sam plik jest w [Releases](https://github.com/matbar87/dayseemore-os/releases/tag/app) |
| `check_image.txt` | wynik `tools/check_image.py` (musi kończyć się `WYNIK: BEZPIECZNY`) | do wglądu |
| *(nie ma go w repozytorium)* **`FW-Smalltv-Ultra-V9.0.50.bin`** | oryginalny firmware GeekMagic 9.0.50 – pobierz [`.zip` producenta](https://github.com/GeekMagicClock/smalltv-ultra/raw/main/Ultra-V9.0.50/FW-Smalltv-Ultra-V9.0.50.zip) i rozpakuj | **powrót do oryginału** i **kopia oryginału w urządzeniu** (przywracanie jednym kliknięciem) |

Dayseemore OS wgrywaj z pliku **`.bin.gz`** – strona `/update` oryginału przyjmuje pliki do 536 KB, a surowy `.bin`
Dayseemore OS (610 KB) jest za duży.

Oryginalny firmware należy do GeekMagic i nie jest tu rozpowszechniany. Pobierz go z repozytorium producenta
([katalog `Ultra-V9.0.50`](https://github.com/GeekMagicClock/smalltv-ultra/tree/main/Ultra-V9.0.50)), wypakuj z `.zip` plik `FW-Smalltv-Ultra-V9.0.50.bin` i użyj go –
strona `/update` Dayseemore OS w razie potrzeby sama go skompresuje. Oczekiwana suma SHA-256 pliku `.bin`:
`a40e79eb3ff557acb8e55c7114faa8e64c82974030a54328ffc21adb75c9d32e`.
(`tools/get_stock.sh` pobiera go, sprawdza i przygotowuje lokalnie `release/stock/FW-Smalltv-Ultra-V9.0.50.bin.gz`.)

## A. Pierwsza instalacja (na urządzeniu działa oryginalny firmware GeekMagic)

1. Ustal adres IP urządzenia (oryginał pokazuje go na ekranie; jest też na liście klientów w routerze).
2. Otwórz w przeglądarce `http://<IP urządzenia>/update` (strona aktualizacji oryginału).
3. Wybierz **`dayseemore-os-v0.8.4.bin.gz`** i uruchom aktualizację. Nie odłączaj zasilania – po mniej więcej
   minucie urządzenie uruchomi się ponownie z Dayseemore OS.
4. Otwórz `http://<IP urządzenia>/` (albo `http://dayseemore.local/`). Przeglądarka pobierze panel z GitHuba i zapisze go
   na urządzeniu; bez internetu w przeglądarce wskaż plik `panel.gz`. Jeśli urządzenie nie połączy się z Wi-Fi,
   zeskanuj kod QR z jego ekranu: pierwszy łączy z siecią `Dayseemore-Setup`, następny otwiera panel
   (albo połącz się ręcznie i otwórz http://192.168.4.1).
5. **Dodaj kopię oryginału do urządzenia** (punkt C) – to daje powrót jednym kliknięciem.
6. Zalecane: pobierz kopie `http://<IP urządzenia>/backup/flash.bin` i `/backup/fs.bin` i zachowaj je.

## B. Aktualizacja do nowszej wersji (na urządzeniu działa Dayseemore OS)

**Od wersji 0.7.0** wystarczy jeden krok: panel → **Urządzenie** → **Oprogramowanie** → **Sprawdź aktualizację** →
**Zaktualizuj** (albo ręcznie plik `.bin.gz` przez `http://<IP urządzenia>/update`). Potem przeglądarka sama zapisze
pasujący panel.

**Z wersji 0.6.3 lub starszej** nowa wersja nie mieści się obok działającej, więc ten jeden raz idź przez oryginał
(strona `/update` mówi to samo):

1. Panel → **Urządzenie** → **Powrót do oryginalnego firmware** → **Przywróć oryginał**
   (wymaga kopii oryginału w urządzeniu – punkt C). Bez kopii: otwórz `http://<IP urządzenia>/update`
   i wgraj oryginalny **`FW-Smalltv-Ultra-V9.0.50.bin`** (patrz wyżej).
2. Po restarcie działa oryginał. Otwórz `http://<IP urządzenia>/update` i wgraj nowy
   **`dayseemore-os-v<wersja>.bin.gz`** (jak w A.2–A.3).

Ustawienia zwykle zostają. Gdyby zniknęły, panel zaproponuje ich przywrócenie z kopii w przeglądarce
(albo wczytaj plik ustawień: Urządzenie → Kopia ustawień).

## C. Dodanie kopii oryginału do urządzenia

Kopia pozwala przywrócić oryginalny firmware jednym kliknięciem, bez komputera.
Zrób to raz, po pierwszej instalacji (i ponownie, jeśli panel pokaże, że kopii nie ma).

1. Pobierz [`.zip` producenta](https://github.com/GeekMagicClock/smalltv-ultra/raw/main/Ultra-V9.0.50/FW-Smalltv-Ultra-V9.0.50.zip) i wypakuj **`FW-Smalltv-Ultra-V9.0.50.bin`**.
2. W Dayseemore OS otwórz `http://<IP urządzenia>/update`.
3. Wybierz ten plik. Strona go sprawdzi i rozpozna jako „Oryginalny firmware GeekMagic SmallTV-Ultra-V9.0.50”.
4. Kliknij **„Zapisz jako kopię oryginału (obecny firmware zostaje)”** – plik zostanie zapisany, nic nie jest wgrywane.
5. Panel → **Urządzenie** → **Powrót do oryginalnego firmware** pokaże kopię i przycisk **Przywróć oryginał**.

## D. Trwały powrót do oryginału

Panel → Urządzenie → **Przywróć oryginał** albo wgraj oryginalny `FW-Smalltv-Ultra-V9.0.50.bin` przez
`http://<IP urządzenia>/update` i kliknij **„Wgraj oryginał teraz”**. Oryginał wystartuje z dawnymi
ustawieniami (jego pliki nie były ruszane).

---

Dla opiekuna repozytorium: po `./build.sh` uruchom `tools/update_release.sh` – kopiuje build tutaj (tylko obraz
„BEZPIECZNY”), usuwa poprzednią wersję, zapisuje sumę i raport. CI porównuje ten plik z własnym buildem.
