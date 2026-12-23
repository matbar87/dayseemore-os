#!/usr/bin/env python3
"""Packs the bootloader ELF into one flash sector, the way elf2bin.py in the Arduino core does it.

Usage: make_sector.py <toolchain prefix> <boot.elf> <boot.bin> <core eboot.elf>

As a check of this script itself, the core's own eboot.elf must give the sector that every Arduino image starts with.
"""
import hashlib
import struct
import subprocess
import sys
import tempfile

SECTOR = 4096
HEADER = bytes([0xE9, 2, 2, 0x40])         # 2 segments, DIO, 4 MB, 40 MHz: the same as our firmware and the stock one
SIGN_AT, SIGN = 4088, b"DMBOOT1\0"         # boot_job.h
CORE_MD5 = "4c687be4"


def pack(prefix, elf):
    head = open(elf, "rb").read(28)
    out = HEADER + head[24:28]             # entry point
    checksum = 0xEF
    table = subprocess.run([prefix + "-objdump", "-h", elf], check=True, capture_output=True, text=True).stdout
    for name in (".text", ".rodata"):
        addr = next(int(w[3], 16) for w in map(str.split, table.splitlines()) if len(w) > 3 and w[1] == name)
        with tempfile.NamedTemporaryFile() as f:
            subprocess.run([prefix + "-objcopy", "-O", "binary", "--only-section=" + name, elf, f.name], check=True)
            data = open(f.name, "rb").read()
        out += struct.pack("<II", addr, len(data)) + data
        for b in data:
            checksum ^= b
    out += b"\0" * (15 - len(out) % 16) + bytes([checksum])
    return out


def main():
    prefix, elf, dst, core = sys.argv[1:]
    ref = pack(prefix, core).ljust(SECTOR, b"\xaa")
    if not hashlib.md5(ref).hexdigest().startswith(CORE_MD5):
        sys.exit("make_sector.py: the core's eboot.elf does not give the known sector")
    code = pack(prefix, elf)
    if len(code) > SIGN_AT:
        sys.exit(f"the bootloader is too big: {len(code)} B > {SIGN_AT} B")
    open(dst, "wb").write(code.ljust(SIGN_AT, b"\xaa") + SIGN)
    print(f"bootloader: {len(code)} B of {SIGN_AT} B")


main()
