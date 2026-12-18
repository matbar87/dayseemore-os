# Stock GeekMagic SmallTV Ultra firmware (backup copy)

**English** · [Polski](README-PL.md)

| | |
|---|---|
| File | `FW-Smalltv-Ultra-V9.0.50.bin.gz` (363 816 B; 505 200 B unpacked) |
| Source | https://github.com/GeekMagicClock/smalltv-ultra, folder `Ultra-V9.0.50`, the `.zip` file (commit 45ddb9b, 2026-11-18) |
| MD5 of the `.bin` image | `a5fe50093ada3c2637225bbf306a62c3` – matches the vendor's `md5sum.txt` |
| SHA-256 of the `.bin` image | `a40e79eb3ff557acb8e55c7114faa8e64c82974030a54328ffc21adb75c9d32e` |
| SHA-256 of this `.gz` | `f4aeb754f462911acc119ae78230ac63e777436d5e5c8bb0d939dceca6cd7abe` |

Packed with `gzip -9 -n` – the ESP8266 bootloader (eboot) unpacks it by itself during installation.
`tools/check_image.py` recognises it as the stock firmware and rates it safe ("BEZPIECZNY").
Vendor changelog: `update_history.txt`.

## How to use it

* **Going back to stock**: `http://<IP>/update` → choose this `.bin.gz` file → "Flash stock now".
* **Copy on the device** (one-click restore from the panel): on the same page choose the file
  and click "Save as stock copy (the current firmware stays)". Then: panel → Device →
  Return to the stock firmware → "Restore stock".
* The unpacked `.bin` works too (`gunzip -k`), but while this firmware runs (≈377 KB free for OTA)
  only the `.gz` fits – the /update page compresses it by itself when needed.

Step-by-step guide: [../README.md](../README.md).

The file is GeekMagic's property and has no stated redistribution licence – keep it only in a private
repository as your own backup.
