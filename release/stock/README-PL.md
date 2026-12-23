# Oryginalny firmware GeekMagic SmallTV Ultra (nie ma go w repozytorium)

[English](README.md) · **Polski**

Oryginalny firmware należy do GeekMagic i **nie** jest rozpowszechniany w tym repozytorium. W tym katalogu
`tools/get_stock.sh` zapisuje lokalną kopię (ignorowaną przez git):

```bash
tools/get_stock.sh
```

Skrypt pobiera `Ultra-V9.0.50/FW-Smalltv-Ultra-V9.0.50.zip` z repozytorium producenta
[GeekMagicClock/smalltv-ultra](https://github.com/GeekMagicClock/smalltv-ultra/tree/main/Ultra-V9.0.50),
sprawdza go i zapisuje `FW-Smalltv-Ultra-V9.0.50.bin.gz` (`gzip -9 -n`). Korzystają z niego testy i CI.

| | |
|---|---|
| Plik producenta | `FW-Smalltv-Ultra-V9.0.50.bin` z `.zip` (505 200 B) |
| MD5 pliku `.bin` | `a5fe50093ada3c2637225bbf306a62c3` – zgodne z `md5sum.txt` producenta |
| SHA-256 pliku `.bin` | `a40e79eb3ff557acb8e55c7114faa8e64c82974030a54328ffc21adb75c9d32e` |
| SHA-256 `.bin.gz` ze skryptu | `f4aeb754f462911acc119ae78230ac63e777436d5e5c8bb0d939dceca6cd7abe` (363 816 B) |

`tools/check_image.py` rozpoznaje go jako oryginał i oznacza jako BEZPIECZNY.

## Jak użyć

Panel sam pobiera plik producenta: Urządzenie → Powrót do oryginalnego firmware → **Przywróć oryginał**
(albo **Zapisz kopię na urządzeniu** na później). Skrypt nie jest potrzebny.

Bez internetu w przeglądarce: `http://<IP>/update` → wybierz `.zip` producenta albo wypakowany `.bin` → „Wgraj oryginał teraz”.

Instrukcja krok po kroku: [../README-PL.md](../README-PL.md).
