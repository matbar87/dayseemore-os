"""Przygotowuje przypadki testowe dla test.cpp: plik, oczekiwany rozmiar po rozpakowaniu, ok/zle."""
import gzip, os, struct, sys, zlib
root, out = sys.argv[1], sys.argv[2]
cases = []
def add(name, data, isize, ok):
    p = os.path.join(out, name); open(p, "wb").write(data); cases.append(f"{p} {isize} {ok}")
def gz(raw, level=9, fname=None):
    if fname:  # nagłówek z nazwą pliku (gzip bez -n)
        co = zlib.compressobj(level, zlib.DEFLATED, -15)
        body = co.compress(raw) + co.flush()
        return (b"\x1f\x8b\x08\x08" + b"\0" * 4 + b"\x02\x03" + fname + b"\0" + body +
                struct.pack("<II", zlib.crc32(raw), len(raw)))
    return gzip.compress(raw, level, mtime=0)
build = open(os.path.join(root, "build/geekmagic_custom.bin"), "rb").read()
stock_gz = open(os.path.join(root, "firmware/stock/FW-Smalltv-Ultra-V9.0.50.bin.gz"), "rb").read()
stock = gzip.decompress(stock_gz)
add("build.bin", build, 0, "ok")
add("build.bin.gz", open(os.path.join(root, "build/geekmagic_custom.bin.gz"), "rb").read(), len(build), "ok")
add("build_l6.bin.gz", gz(build, 6), len(build), "ok")
add("build_l1.bin.gz", gz(build, 1), len(build), "ok")
add("build_fname.bin.gz", gz(build, 9, b"geekmagic_custom.bin"), len(build), "ok")
add("stock_repo.bin.gz", stock_gz, len(stock), "ok")
add("stock.bin", stock, 0, "ok")
add("stock_l6.bin.gz", gz(stock, 6), len(stock), "ok")
esp32 = bytearray(build); esp32[8:12] = struct.pack("<I", 0x3FFE8000)
add("esp32_like.bin", bytes(esp32), 0, "zle")
add("esp32_like.bin.gz", gz(bytes(esp32)), len(esp32), "zle")
big = bytearray(build); big[3] = (big[3] & 0x0F) | 0x90  # 16 MB flash w nagłówku
add("flash16m.bin.gz", gz(bytes(big)), len(big), "zle")
add("tekst.gz", gz(b"to nie jest firmware " * 200), 0, "zle")
add("obciety.gz", open(os.path.join(root, "build/geekmagic_custom.bin.gz"), "rb").read()[:12], 0, "zle")
add("zly_naglowek.gz", b"\x1f\x8b\x07\x00" + b"\0" * 60, 0, "zle")
open(os.path.join(out, "cases.txt"), "w").write(" ".join(cases))
