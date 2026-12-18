#!/usr/bin/env python3
"""Sprawdza obraz firmware dla GeekMagic SmallTV Ultra (ESP8266, 4 MB, układ 4M3M) PRZED wgraniem przez WiFi.

Użycie:
    python3 tools/check_image.py plik.bin [plik.bin.gz | paczka.zip ...] [--current-size N]

Dla każdego obrazu:
  * weryfikuje nagłówek ESP8266 (magic, rozmiar flash, obecność bootloadera eboot z Arduino ESP8266),
  * rozpoznaje oryginalny firmware GeekMagic i wersję bootloadera,
  * liczy budżet OTA: czy da się go wgrać z działającego firmware producenta
    i czy PO jego wgraniu zostanie miejsce na powrót do oryginału.

Kod wyjścia 0 = wszystkie obrazy bezpieczne, 1 = są problemy blokujące.
"""
import argparse
import gzip
import hashlib
import io
import re
import struct
import sys
import zipfile

SECTOR = 0x1000
SKETCH_AREA = 0x100000          # FS_start - 0x40200000 dla eagle.flash.4m3m.ld (potwierdzone w stocku)
FLASH_REAL = 4 << 20
EBOOT_LOAD = 0x4010F000
# SHA-256 segmentu kodu eboot z Arduino ESP8266 core 3.1.0-3.1.2 (identyczny w stocku 9.0.24-9.0.50).
EBOOT_31X = "9bd6982832d8876986134cad572d7cbf425ff426fc3743c1e05c5dddd245ab9f"
# Najnowszy oryginalny firmware w repozytorium producenta (do obliczeń budżetu).
STOCK_RAW = 505200              # FW-Smalltv-Ultra-V9.0.50.bin
STOCK_GZ = 363845               # ten sam plik po "gzip -9"
# Ile miejsca na OTA musi zostać, by wrócić do oryginału: kopia w urządzeniu pakowana przez przeglądarkę
# ma ok. 370 KB -> 92 sektory z zapasem. Ta sama wartość: RETURN_PATH_BYTES w firmware (config.h).
RETURN_PATH = 376832
FLASH_SIZES = {0x0: 512 << 10, 0x1: 256 << 10, 0x2: 1 << 20, 0x3: 2 << 20, 0x4: 4 << 20, 0x8: 8 << 20, 0x9: 16 << 20}
MODES = {0: "QIO", 1: "QOUT", 2: "DIO", 3: "DOUT"}



def OURS(raw):
    """Obraz tego projektu: Dayseemore OS (od 0.6.0) albo wcześniejsza nazwa GeekMagic-Custom."""
    return b"Dayseemore OS" in raw or b"GeekMagic-Custom" in raw

def roundup(n):
    return (n + SECTOR - 1) & ~(SECTOR - 1)


def max_upload_from_stock_page(current_size):
    """ESP8266HTTPUpdateServer (strona /update w stocku): Update.begin((getFreeSketchSpace() - 0x1000) & ~0xFFF)."""
    return ((SKETCH_AREA - roundup(current_size)) - 0x1000) & ~0xFFF


def max_upload_exact(current_size):
    """Nasz firmware: Update.begin(dokładny rozmiar) -> cała wolna przestrzeń."""
    return SKETCH_AREA - roundup(current_size)


def load(path):
    data = open(path, "rb").read()
    if data[:2] == b"PK":
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            names = [n for n in z.namelist() if n.lower().endswith(".bin")]
            if len(names) != 1:
                raise ValueError(f"w archiwum zip oczekiwano jednego pliku .bin, jest: {names}")
            data = z.read(names[0])
            path = f"{path}!{names[0]}"
    if data[:2] == b"\x1f\x8b":
        return path, data, gzip.decompress(data)
    return path, data, data


def check(path, current_size):
    path, upload, raw = load(path)
    problems, notes = [], []
    gz = upload is not raw
    print(f"\n== {path}")
    print(f"   rozmiar: {len(raw)} B" + (f" (gzip: {len(upload)} B)" if gz else f" (po gzip -9: {len(gzip.compress(raw, 9))} B)"))

    if len(raw) < 16 or raw[0] != 0xE9:
        problems.append("brak magic 0xE9 - to nie jest obraz aplikacji ESP8266")
    else:
        nseg, mode, szfr = raw[1], raw[2], raw[3]
        entry, load0, len0 = struct.unpack_from("<III", raw, 4)
        fsz = FLASH_SIZES.get(szfr >> 4)
        print(f"   nagłówek: segmenty={nseg} tryb={MODES.get(mode, mode)} flash={fsz and fsz >> 10} KB entry=0x{entry:08x}")
        if fsz is None or fsz > FLASH_REAL:
            problems.append(f"rozmiar flash w nagłówku ({fsz}) większy niż 4 MB urządzenia")
        if load0 != EBOOT_LOAD or not (EBOOT_LOAD <= entry < 0x40110000):
            problems.append("brak bootloadera eboot (obraz nie z Arduino ESP8266 albo dla ESP32) - urządzenie nie wystartuje")
        else:
            h = hashlib.sha256(raw[16:16 + len0]).hexdigest()
            notes.append("eboot: Arduino ESP8266 core 3.1.x (taki sam jak w stocku)" if h == EBOOT_31X
                         else "eboot: inna wersja rdzenia niż w stocku (zwykle OK, ale sprawdź)")
            if len(raw) > SECTOR and raw[SECTOR] != 0xE9:
                problems.append("brak obrazu aplikacji pod offsetem 0x1000 (za eboot)")
    stock = re.search(rb"\0(Ultra-V9\.\d+\.\d+)\0", raw)
    if OURS(raw):
        notes.append("rozpoznano: ten projekt (Dayseemore OS)")
    elif stock:
        notes.append("rozpoznano: oryginalny firmware GeekMagic SmallTV-" + stock.group(1).decode())
    if len(raw) > SKETCH_AREA:
        problems.append("obraz większy niż obszar firmware (1 MB)")

    # Budżet OTA
    lim_stock = max_upload_from_stock_page(current_size)
    up_size = len(upload)
    gz_size = len(upload) if gz else len(gzip.compress(raw, 9))
    print(f"   wgranie przez /update (działający fw {current_size} B, limit wg strony stocku {lim_stock} B):")
    if up_size <= lim_stock:
        print(f"     OK - ten plik ({up_size} B) się zmieści")
    elif gz_size <= lim_stock:
        print(f"     ten plik za duży ({up_size} B), ale wersja .bin.gz ({gz_size} B) się zmieści - użyj .gz")
    else:
        problems.append(f"za duży do wgrania ze stocku nawet po kompresji ({gz_size} B > {lim_stock} B)")
    free_after = max_upload_exact(len(raw))
    print(f"   po wgraniu zostanie na kolejne OTA: {free_after} B")
    if free_after >= STOCK_RAW:
        print(f"     OK - powrót do oryginału możliwy nawet surowym .bin ({STOCK_RAW} B)")
    elif free_after >= RETURN_PATH:
        print(f"     OK - powrót do oryginału możliwy jako .bin.gz ({STOCK_GZ} B; wymagany zapas {RETURN_PATH} B)")
    else:
        problems.append(f"DROGA W JEDNĄ STRONĘ: po wgraniu zostanie {free_after} B, a powrót wymaga {RETURN_PATH} B")
    if OURS(raw):
        # Kolejna wersja podobnej wielkości wgrywana z działającego tego firmware.
        if gz_size <= free_after:
            print(f"     aktualizacja bezpośrednio z tej wersji: OK ({gz_size} B <= {free_after} B)")
        else:
            notes.append(f"wersja tej wielkości NIE zaktualizuje się bezpośrednio sama na siebie ({gz_size} B .gz > "
                         f"{free_after} B wolnego): aktualizacje w dwóch krokach - powrót do oryginału, potem /update oryginału")

    for n in notes:
        print("   - " + n)
    for p in problems:
        print("   !! " + p)
    print("   WYNIK: " + ("BEZPIECZNY" if not problems else "NIE WGRYWAĆ"))
    return not problems


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("images", nargs="+")
    ap.add_argument("--current-size", type=int, default=STOCK_RAW,
                    help="rozmiar firmware działającego teraz na urządzeniu (domyślnie stock 9.0.50)")
    a = ap.parse_args()
    ok = all([check(p, a.current_size) for p in a.images])
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
