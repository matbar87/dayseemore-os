#!/usr/bin/env python3
"""Pakuje strony WWW (web/panel.html, web/update.html) do nagłówków C z danymi gzip w PROGMEM.

Strona jest wysyłana przez urządzenie z nagłówkiem Content-Encoding: gzip - oszczędza to flash
(~4x mniej) i czas przesyłania. Uruchamiane automatycznie przez build.sh.
"""
import gzip
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
FW = ROOT / "firmware" / "geekmagic_custom"


def minify(html: str) -> str:
    # Ostrożnie: tylko wcięcia na początku linii i komentarze HTML (JS/CSS zostają bez zmian).
    html = re.sub(r"<!--(?!\[).*?-->", "", html, flags=re.S)
    # Pełne linie komentarzy JS ("// ...") też (skrypt Apps Script jest wstawiony jako jedna linia JSON).
    return "\n".join(l.strip() for l in html.splitlines() if l.strip() and not l.strip().startswith("//"))


def compress(raw: bytes) -> bytes:
    # Zopfli daje ok. 4% mniejszy gzip niż zlib -9 (to samo rozpakowanie w przeglądarce).
    try:
        import zopfli.gzip
        return zopfli.gzip.compress(raw, numiterations=30)
    except ImportError:
        print("uwaga: brak modułu zopfli (pip install zopfli) - zwykły gzip -9", file=sys.stderr)
        return gzip.compress(raw, compresslevel=9, mtime=0)


def write(name: str, var: str, src: str, html: str) -> None:
    raw = minify(html).encode("utf-8")
    gz = compress(raw)
    lines = []
    for i in range(0, len(gz), 20):
        lines.append("  " + ",".join(f"0x{b:02x}" for b in gz[i:i + 20]) + ",")
    (FW / name).write_text(
        f"// WYGENEROWANE przez tools/make_web.py z web/{src} - nie edytować ręcznie.\n"
        "#pragma once\n#include <Arduino.h>\n\n"
        f"// {src}: {len(raw)} B -> gzip {len(gz)} B\n"
        f"static const size_t {var}_LEN = {len(gz)};\n"
        f"static const uint8_t {var}[] PROGMEM = {{\n" + "\n".join(lines) + "\n};\n",
        encoding="utf-8",
    )
    print(f"{name}: {len(raw)} B -> {len(gz)} B gzip")


def main() -> int:
    html = (ROOT / "web" / "panel.html").read_text(encoding="utf-8")
    # Skrypt Apps Script dla kalendarza: wstawiany do panelu, który podstawia w nim token.
    script = (ROOT / "web" / "calendar_apps_script.gs").read_text(encoding="utf-8")
    # Bez komentarzy (oszczędność flash); zostaje pierwsza linia (nazwa) i znaczniki //MAIL{, //}TASKS itp.,
    # które panel usuwa albo zostawia zależnie od ustawień. Instrukcje wdrożenia są w panelu.
    lines = script.splitlines()
    keep = lambda i, l: i == 0 or not l.strip().startswith("//") or re.match(r"\s*//(\w+\{|\}\w+)\s*$", l)
    script = "\n".join(re.sub(r"\s+// [^'\"]*$", "", l) for i, l in enumerate(lines) if keep(i, l)) + "\n"
    js = json.dumps(script, ensure_ascii=False).replace("</", "<\\/")
    html = html.replace('/*APPS_SCRIPT*/""', js)
    write("web_panel.h", "PANEL_GZ", "panel.html", html)
    # Strona aktualizacji: zapas na powrót do oryginału z config.h (jedno źródło prawdy).
    cfg = (FW / "config.h").read_text(encoding="utf-8")
    ret = re.search(r"#define\s+RETURN_PATH_BYTES\s+(\d+)", cfg).group(1)
    upd = (ROOT / "web" / "update.html").read_text(encoding="utf-8")
    assert "/*RET*/0" in upd
    write("web_update.h", "UPDATE_GZ", "update.html", upd.replace("/*RET*/0", ret))
    return 0


if __name__ == "__main__":
    sys.exit(main())
