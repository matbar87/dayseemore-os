#!/usr/bin/env python3
"""Test images with the layout of an Arduino ESP8266 firmware: make_images.py <boot sector> <directory>

old.bin ends exactly on a sector boundary, new.bin does not. *.len: 4 bytes of length followed by the raw image.
Real files can be used instead: make_images.py <boot sector> <directory> <old.bin[.gz]> <new.bin.gz>
"""
import gzip
import pathlib
import random
import struct
import sys
import zlib


def image(boot, seed, size):
    r = random.Random(seed)
    words = [r.randbytes(r.randrange(3, 30)) for _ in range(300)]
    size, tail = (size - 4096 - 8 - 3 * 8) & ~3, size & 3  # segment sizes are multiples of 4
    parts = {0x40201010: size - 9000, 0x40100000: 7000, 0x3FFE8000: 2000}
    out = bytes([0xE9, 3, 2, 0x40]) + struct.pack("<I", 0x401000C0)
    for addr, n in parts.items():
        data = b""
        while len(data) < n:
            data += r.choice(words) if r.random() < 0.9 else r.randbytes(40)
        out += struct.pack("<II", addr, n) + data[:n]
    return boot + out + bytes(tail)


def stored(raw):
    """The previous version, exactly as Boot::saveOld() writes it: gzip with uncompressed 1024-byte blocks."""
    raw += b"\xff" * (-len(raw) % 4096)
    out = b"\x1f\x8b\x08\0\0\0\0\0\0\x03"
    for at in range(0, len(raw), 1024):
        out += struct.pack("<BHH", at + 1024 >= len(raw), 1024, 0xFFFF - 1024) + raw[at:at + 1024]
    return out + struct.pack("<II", zlib.crc32(raw), len(raw))


def main():
    boot = pathlib.Path(sys.argv[1]).read_bytes()
    to = pathlib.Path(sys.argv[2])
    if len(sys.argv) > 3:
        gz = [pathlib.Path(p).read_bytes() for p in sys.argv[3:5]]
        gz = [g if g[:2] == b"\x1f\x8b" else gzip.compress(g, 9, mtime=0) for g in gz]
        raw = [gzip.decompress(g) for g in gz]
    else:
        raw = [image(boot, 1, 15 * 4096), image(boot, 2, 70003)]
        gz = [gzip.compress(r, 9, mtime=0) for r in raw]
    gz[0] = stored(raw[0])
    assert gzip.decompress(gz[0]).rstrip(b"\xff") == raw[0].rstrip(b"\xff")
    for name, r, g in zip(("old", "new"), raw, gz):
        (to / f"{name}.bin").write_bytes(r)
        (to / f"{name}.len").write_bytes(struct.pack("<I", len(r)) + r)
        (to / f"{name}.gz").write_bytes(g)
    print("obrazy: " + ", ".join(f"{len(r)} B (.gz {len(g)} B)" for r, g in zip(raw, gz)))


main()
