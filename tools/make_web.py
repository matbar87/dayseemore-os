#!/usr/bin/env python3
"""Pakuje panel WWW (web/panel.html) do nagłówka C z danymi gzip w PROGMEM.

Strona jest wysyłana przez urządzenie z nagłówkiem Content-Encoding: gzip - oszczędza to flash
(~4x mniej) i czas przesyłania. Uruchamiane automatycznie przez build.sh.
"""
import gzip
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = ROOT / "web" / "panel.html"
DST = ROOT / "firmware" / "geekmagic_custom" / "web_panel.h"


def minify(html: str) -> str:
    # Ostrożnie: tylko wcięcia na początku linii i komentarze HTML (JS/CSS zostają bez zmian).
    html = re.sub(r"<!--(?!\[).*?-->", "", html, flags=re.S)
    return "\n".join(line.strip() for line in html.splitlines() if line.strip())


def main() -> int:
    html = SRC.read_text(encoding="utf-8")
    # Skrypt Apps Script dla kalendarza: wstawiany do panelu, który podstawia w nim token.
    script = (ROOT / "web" / "calendar_apps_script.gs").read_text(encoding="utf-8")
    js = json.dumps(script, ensure_ascii=False).replace("</", "<\\/")
    html = html.replace('/*APPS_SCRIPT*/""', js)
    raw = minify(html).encode("utf-8")
    gz = gzip.compress(raw, compresslevel=9, mtime=0)
    lines = []
    for i in range(0, len(gz), 20):
        lines.append("  " + ",".join(f"0x{b:02x}" for b in gz[i:i + 20]) + ",")
    DST.write_text(
        "// WYGENEROWANE przez tools/make_web.py z web/panel.html - nie edytować ręcznie.\n"
        "#pragma once\n#include <Arduino.h>\n\n"
        f"// panel.html: {len(raw)} B -> gzip {len(gz)} B\n"
        f"static const size_t PANEL_GZ_LEN = {len(gz)};\n"
        "static const uint8_t PANEL_GZ[] PROGMEM = {\n" + "\n".join(lines) + "\n};\n",
        encoding="utf-8",
    )
    print(f"web_panel.h: {len(raw)} B -> {len(gz)} B gzip")
    return 0


if __name__ == "__main__":
    sys.exit(main())
