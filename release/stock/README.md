# Original GeekMagic SmallTV Ultra firmware (not included)

**English** · [Polski](README-PL.md)

The original firmware belongs to GeekMagic and is **not** redistributed in this repository. This folder is
where `tools/get_stock.sh` puts a local copy (ignored by git):

```bash
tools/get_stock.sh
```

It downloads `Ultra-V9.0.50/FW-Smalltv-Ultra-V9.0.50.zip` from the vendor's repository
[GeekMagicClock/smalltv-ultra](https://github.com/GeekMagicClock/smalltv-ultra/tree/main/Ultra-V9.0.50),
checks it and writes `FW-Smalltv-Ultra-V9.0.50.bin.gz` (`gzip -9 -n`). The tests and CI use it.

| | |
|---|---|
| Vendor file | `FW-Smalltv-Ultra-V9.0.50.bin` from the `.zip` (505 200 B) |
| MD5 of the `.bin` | `a5fe50093ada3c2637225bbf306a62c3` – matches the vendor's `md5sum.txt` |
| SHA-256 of the `.bin` | `a40e79eb3ff557acb8e55c7114faa8e64c82974030a54328ffc21adb75c9d32e` |
| SHA-256 of the `.bin.gz` made by the script | `f4aeb754f462911acc119ae78230ac63e777436d5e5c8bb0d939dceca6cd7abe` (363 816 B) |

`tools/check_image.py` recognises it as the stock firmware and rates it safe ("BEZPIECZNY").

## How to use it

You can use the vendor's `.bin` directly – no script needed:

* **Going back to stock**: `http://<IP>/update` → choose `FW-Smalltv-Ultra-V9.0.50.bin` → "Flash stock now".
* **Copy on the device** (one-click restore from the panel): on the same page choose the file
  and click "Save as stock copy (the current firmware stays)". Then: panel → Device →
  Return to the stock firmware → "Restore stock".
* While Dayseemore OS runs only ≈377 KB is free for OTA, so the page compresses the 505 KB `.bin` by itself.

Step-by-step guide: [../README.md](../README.md).
