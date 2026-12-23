# Dayseemore OS – ready-made firmware

**English** · [Polski](README-PL.md)

> **At your own risk:** unofficial firmware, not affiliated with GeekMagic; may void the warranty. No warranty – see [LICENSE](../LICENSE).

| File | What it is | When to use it |
|---|---|---|
| **`dayseemore-os-v0.10.1.bin.gz`** | Dayseemore OS, current version | **install / update** – upload it at `http://<device IP>/update` |
| `panel.gz` | web panel of this version, kept in the device's file system | the browser installs it by itself; by hand only when the browser has no internet |
| `latest.json` | version, size and MD5 | read by the panel when it checks for updates |
| `SHA256SUMS.txt` | SHA-256 checksums of the firmware and the panel | to check the download (`sha256sum -c SHA256SUMS.txt`) |
| `dayseemore-app.apk` | [Android app](../android/README.md), latest version | install it on the phone; the same file is in [Releases](https://github.com/matbar87/dayseemore-os/releases/tag/app) |
| `check_image.txt` | report of `tools/check_image.py` (must end with `WYNIK: BEZPIECZNY` = safe) | for information |
| *(not in this repository)* **`FW-Smalltv-Ultra-V9.0.50.bin`** | original GeekMagic firmware 9.0.50 – download [the vendor's `.zip`](https://github.com/GeekMagicClock/smalltv-ultra/raw/main/Ultra-V9.0.50/FW-Smalltv-Ultra-V9.0.50.zip) | **going back to stock** when the browser has no internet (otherwise the panel downloads it by itself) |

Install Dayseemore OS from the **`.bin.gz`** file – the stock `/update` page only accepts files up to 536 KB, and the raw
Dayseemore OS `.bin` (612 KB) is too big.

The original firmware belongs to GeekMagic and is not redistributed here. Get it from the vendor's repository
([folder `Ultra-V9.0.50`](https://github.com/GeekMagicClock/smalltv-ultra/tree/main/Ultra-V9.0.50)), the Dayseemore OS `/update` page accepts the `.zip` as it is. Expected SHA-256 of the `.bin` inside:
`a40e79eb3ff557acb8e55c7114faa8e64c82974030a54328ffc21adb75c9d32e`.
(`tools/get_stock.sh` downloads it, checks it and prepares `release/stock/FW-Smalltv-Ultra-V9.0.50.bin.gz` locally.)

## A. First install (the device runs the stock GeekMagic firmware)

1. Find the device's IP address (the stock firmware shows it on screen; your router's client list also has it).
2. Open `http://<device IP>/update` in a browser (the stock firmware's update page).
3. Choose **`dayseemore-os-v0.10.1.bin.gz`** and start the update. Do not unplug the device – after about
   a minute it restarts into Dayseemore OS.
4. Open `http://<device IP>/` (or `http://dayseemore.local/`). The browser downloads the panel from GitHub and stores it on
   the device; without internet in the browser point it to the `panel.gz` file. If the device does not join your Wi-Fi,
   scan the QR code on its screen: the first one joins the `Dayseemore-Setup` network, the next one opens the panel
   (or connect by hand and open http://192.168.4.1).
5. Recommended: download the backups `http://<device IP>/backup/flash.bin` and `/backup/fs.bin` and keep them.
6. Optional: turn on update protection (section C).

## B. Updating to a newer version (the device runs Dayseemore OS)

**Since version 0.7.0** one step is enough: panel → **Settings** → **Software** → **Check for updates** → **Update**
(or the `.bin.gz` file by hand at `http://<device IP>/update`). The browser then stores the matching panel by itself.

**From version 0.6.3 or older** the new version does not fit next to the running one, so this one time go through the
stock firmware (the `/update` page tells you the same):

1. Panel → **Settings** → **Return to the stock firmware** → **Restore stock**
   (requires the stock copy on the device). Without the copy: open `http://<device IP>/update`
   and upload the original **`FW-Smalltv-Ultra-V9.0.50.bin`** (see above).
2. After the restart the stock firmware runs. Open `http://<device IP>/update` and upload the new
   **`dayseemore-os-v<version>.bin.gz`** (as in A.2–A.3).

Settings normally survive. If they are lost, the panel offers to restore them from the copy kept in your
browser (or load a settings file: Settings → Settings backup).

## C. Update protection (optional, since 0.9.0)

Panel → **Settings** → **Update protection** → **Turn on protection**. The device replaces its startup program (4 KB) and restarts.
From then on an update cut off by a power failure finishes by itself, and a version that does not work is replaced with the
previous one. The previous version can also be restored by hand with a button in the same place.

* **Do not unplug the device while turning protection on.** The write takes a fraction of a second, but a power cut at that
  very moment leaves the device needing a repair over UART ([docs/ANALYSIS.md](../docs/ANALYSIS.md#8-last-resort-uart)).
  Download `/backup/flash.bin` first.
* Protection is permanent: later updates and the stock firmware do not overwrite it, and the stock firmware works with it as usual.
* The device keeps the file it installed (about 430 KB), and at the next update that file becomes the previous version. So the
  first update with protection on usually runs without a previous version, and every later one has it.
* When the previous version does not fit, the panel lists the photos added in the stock firmware with their sizes; delete the
  ones you do not need. Without that space updates still work, only without the previous version.

## D. Going back to stock

Panel → **Settings** → **Return to the stock firmware** → **Restore stock**. The browser downloads the original firmware from the
manufacturer's GitHub page and the device installs it. The stock firmware starts with its old settings (its files were not touched).

* **No internet in the browser:** download [the vendor's `.zip`](https://github.com/GeekMagicClock/smalltv-ultra/raw/main/Ultra-V9.0.50/FW-Smalltv-Ultra-V9.0.50.zip) beforehand,
  open `http://<device IP>/update`, choose the file and click **"Flash stock now"**.
* **For later:** **Save a copy on the device** stores the file (364 KB) in the device's memory; **Restore stock** then uses it
  without the internet.

---

For maintainers: after `./build.sh` run `tools/update_release.sh` – it copies the build here (only a safe image),
removes the previous version and writes the checksum and the report. CI compares this file with its own build.
