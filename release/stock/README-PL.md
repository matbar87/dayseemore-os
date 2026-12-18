# Oryginalny firmware GeekMagic SmallTV Ultra (kopia zapasowa)

[English](README.md) · **Polski**

| | |
|---|---|
| Plik | `FW-Smalltv-Ultra-V9.0.50.bin.gz` (363 816 B; po rozpakowaniu 505 200 B) |
| Źródło | https://github.com/GeekMagicClock/smalltv-ultra, katalog `Ultra-V9.0.50`, plik `.zip` (commit 45ddb9b, 2026-11-18) |
| MD5 obrazu `.bin` | `a5fe50093ada3c2637225bbf306a62c3` – zgodne z `md5sum.txt` producenta |
| SHA-256 obrazu `.bin` | `a40e79eb3ff557acb8e55c7114faa8e64c82974030a54328ffc21adb75c9d32e` |
| SHA-256 tego `.gz` | `f4aeb754f462911acc119ae78230ac63e777436d5e5c8bb0d939dceca6cd7abe` |

Spakowany `gzip -9 -n` – bootloader ESP8266 (eboot) sam go rozpakuje przy instalacji.
`tools/check_image.py` rozpoznaje go jako oryginał i oznacza jako BEZPIECZNY.
Lista zmian producenta: `update_history.txt`.

Instrukcja krok po kroku: [../README-PL.md](../README-PL.md).

## Jak użyć

* **Powrót do oryginału**: `http://<IP>/update` → wybierz ten plik `.bin.gz` → „Wgraj oryginał teraz”.
* **Kopia na urządzeniu** (przywracanie jednym kliknięciem z panelu): na tej samej stronie wybierz plik
  i kliknij „Zapisz jako kopię oryginału (obecny firmware zostaje)”. Potem: panel → Urządzenie →
  Powrót do oryginalnego firmware → „Przywróć oryginał”.
* Rozpakowany `.bin` też działa (`gunzip -k`), ale przy działającym własnym firmware (wolne na OTA ~377 KB)
  zmieści się tylko wersja `.gz` – strona /update w razie potrzeby kompresuje sama.

Plik jest własnością GeekMagic i nie ma określonej licencji na redystrybucję – trzymaj go wyłącznie
w prywatnym repozytorium jako własną kopię zapasową.
