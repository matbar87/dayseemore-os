#!/usr/bin/env python3
"""Pakuje strony WWW gzipem (urządzenie wysyła je z nagłówkiem Content-Encoding: gzip).

  web/update.html -> web_update.h: strona aktualizacji i instalacji panelu, w obrazie firmware (PROGMEM);
  web/panel.html  -> build/panel.gz: panel (z motywami z themes.h), zapisywany w pamięci plików urządzenia. Do firmware trafia tylko
                     jego rozmiar i MD5 (web_panel.h), po których urządzenie poznaje pasujący plik.
Uruchamiane automatycznie przez build.sh.
"""
import hashlib
import json
import pathlib
import re
import sys

# Zopfli jest obowiązkowe: daje mniejsze pliki niż gzip -9 (po rozpakowaniu te same), a limit obrazu jest ciasny.
# Dawniej brak modułu po cichu włączał gzip -9 i obraz potrafił przekroczyć limit.
try:
    import zopfli.gzip
except ImportError:
    sys.exit("BŁĄD: brak modułu zopfli. Zainstaluj go: python3 -m pip install zopfli==0.2.3.post1")

ROOT = pathlib.Path(__file__).resolve().parent.parent
FW = ROOT / "firmware" / "geekmagic_custom"


def minify(html: str) -> str:
    # Ostrożnie: tylko wcięcia na początku linii i komentarze HTML (JS/CSS zostają bez zmian).
    html = re.sub(r"<!--(?!\[).*?-->", "", html, flags=re.S)
    # Pełne linie komentarzy JS ("// ...") też (skrypt Apps Script jest wstawiony jako jedna linia JSON).
    return "\n".join(l.strip() for l in html.splitlines() if l.strip() and not l.strip().startswith("//"))


def compress(raw: bytes) -> bytes:
    return zopfli.gzip.compress(raw, numiterations=30)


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


def write_panel(html: str) -> None:
    raw = minify(html).encode("utf-8")
    gz = compress(raw)
    out = ROOT / "build" / "panel.gz"
    out.parent.mkdir(exist_ok=True)
    out.write_bytes(gz)
    md5 = ",".join(f"0x{b:02x}" for b in hashlib.md5(gz).digest())
    (FW / "web_panel.h").write_text(
        "// WYGENEROWANE przez tools/make_web.py z web/panel.html - nie edytować ręcznie.\n"
        "// Rozmiar i MD5 pliku panel.gz, który pasuje do tego firmware (patrz panel_file.h).\n"
        "#pragma once\n#include <Arduino.h>\n\n"
        f"static const size_t PANEL_GZ_LEN = {len(gz)};\n"
        f"static const uint8_t PANEL_MD5[16] PROGMEM = {{{md5}}};\n",
        encoding="utf-8",
    )
    print(f"panel.gz: {len(raw)} B -> {len(gz)} B gzip")


def write_boot(out: pathlib.Path = FW / "boot_md5.h") -> None:
    """MD5 bootloadera (bootloader/boot.bin): tylko taki plik urządzenie zapisze w sektorze 0."""
    md5 = ",".join(f"0x{b:02x}" for b in hashlib.md5((ROOT / "bootloader" / "boot.bin").read_bytes()).digest())
    out.write_text(
        "// WYGENEROWANE przez tools/make_web.py z bootloader/boot.bin - nie edytować ręcznie.\n"
        "#pragma once\n#include <Arduino.h>\n\n"
        f"static const uint8_t BOOT_MD5[16] PROGMEM = {{{md5}}};\n",
        encoding="utf-8",
    )


def themes() -> str:
    """Motywy z themes.h dla panelu: [["Bursztyn","000000",…], …] (kolejność kolorów jak w struct Theme)."""
    rows = re.findall(r'\{"([^"]+)",\s*\{([^}]*)\}\}', (FW / "themes.h").read_text(encoding="utf-8"))
    out = [[name] + [c.strip()[2:] for c in colors.split(",")] for name, colors in rows]
    assert out and all(len(r) == 8 and all(len(c) == 6 for c in r[1:]) for r in out)
    return json.dumps(out, ensure_ascii=False, separators=(",", ":"))


def main() -> int:
    if len(sys.argv) == 3 and sys.argv[1] == "--boot":  # tools/test_boot
        write_boot(pathlib.Path(sys.argv[2]))
        return 0
    write_boot()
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
    assert "/*THEMES*/[]" in html
    html = html.replace("/*THEMES*/[]", themes())
    write_panel(html)
    # Strona aktualizacji: zapas na powrót do oryginału z config.h (jedno źródło prawdy).
    cfg = (FW / "config.h").read_text(encoding="utf-8")
    ret = re.search(r"#define\s+RETURN_PATH_BYTES\s+(\d+)", cfg).group(1)
    upd = (ROOT / "web" / "update.html").read_text(encoding="utf-8")
    assert "/*RET*/0" in upd
    write("web_update.h", "UPDATE_GZ", "update.html", upd.replace("/*RET*/0", ret))
    return 0


if __name__ == "__main__":
    sys.exit(main())
