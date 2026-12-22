#!/usr/bin/env python3
"""Pakuje plik do gzip przez zopfli: compress.py WEJŚCIE WYJŚCIE (mniejszy .bin.gz niż gzip -9)."""
import gzip
import pathlib
import sys

try:
    import zopfli.gzip
except ImportError:
    sys.exit("BŁĄD: brak modułu zopfli. Zainstaluj go: python3 -m pip install zopfli==0.2.3.post1")

src, dst = map(pathlib.Path, sys.argv[1:3])
raw = src.read_bytes()
gz = zopfli.gzip.compress(raw, numiterations=5)
if gzip.decompress(gz) != raw:
    sys.exit("BŁĄD: spakowany plik nie rozpakowuje się do oryginału")
dst.write_bytes(gz)
print(f"{dst.name}: {len(raw)} B -> {len(gz)} B gzip")
