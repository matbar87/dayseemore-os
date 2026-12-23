# Dayseemore OS – ready-made firmware

**English** · [Polski](README-PL.md)

> **At your own risk:** unofficial firmware, not affiliated with GeekMagic; may void the warranty. No warranty – see [LICENSE](../LICENSE).

| File | What it is | When to use it |
|---|---|---|
| **`dayseemore-os-v0.8.4.bin.gz`** | Dayseemore OS, current version | **install / update** – upload it at `http://<device IP>/update` |
| `panel.gz` | web panel of this version, kept in the device's file system | the browser installs it by itself; by hand only when the browser has no internet |
| `latest.json` | version, size and MD5 | read by the panel when it checks for updates |
| `SHA256SUMS.txt` | SHA-256 checksums of the firmware and the panel | to check the download (`sha256sum -c SHA256SUMS.txt`) |
| `dayseemore-app.apk` | [Android app](../android/README.md), latest version | install it on the phone; the same file is in [Releases](https://github.com/matbar87/dayseemore-os/releases/tag/app) |
| `check_image.txt` | report of `tools/check_image.py` (must end with `WYNIK: BEZPIECZNY` = safe) | for information |
| *(not in this repository)* **`FW-Smalltv-Ultra-V9.0.50.bin`** | original GeekMagic firmware 9.0.50 – download [the vendor's `.zip`](https://github.com/GeekMagicClock/smalltv-ultra/raw/main/Ultra-V9.0.50/FW-Smalltv-Ultra-V9.0.50.zip) and unpack it | **going back to stock** and the **stock copy on the device** (one-click restore) |

Install Dayseemore OS from the **`.bin.gz`** file – the stock `/update` page only accepts files up to 536 KB, and the raw
Dayseemore OS `.bin` (610 KB) is too big.

The original firmware belongs to GeekMagic and is not redistributed here. Get it from the vendor's repository
([folder `Ultra-V9.0.50`](https://github.com/GeekMagicClock/smalltv-ultra/tree/main/Ultra-V9.0.50)), unpack `FW-Smalltv-Ultra-V9.0.50.bin` from the `.zip` and use that file –
the Dayseemore OS `/update` page compresses it by itself when needed. Expected SHA-256 of the `.bin`:
`a40e79eb3ff557acb8e55c7114faa8e64c82974030a54328ffc21adb75c9d32e`.
(`tools/get_stock.sh` downloads it, checks it and prepares `release/stock/FW-Smalltv-Ultra-V9.0.50.bin.gz` locally.)

## A. First install (the device runs the stock GeekMagic firmware)

1. Find the device's IP address (the stock firmware shows it on screen; your router's client list also has it).
2. Open `http://<device IP>/update` in a browser (the stock firmware's update page).
3. Choose **`dayseemore-os-v0.8.4.bin.gz`** and start the update. Do not unplug the device – after about
   a minute it restarts into Dayseemore OS.
4. Open `http://<device IP>/` (or `http://dayseemore.local/`). The browser downloads the panel from GitHub and stores it on
   the device; without internet in the browser point it to the `panel.gz` file. If the device does not join your Wi-Fi,
   scan the QR code on its screen: the first one joins the `Dayseemore-Setup` network, the next one opens the panel
   (or connect by hand and open http://192.168.4.1).
5. **Add the stock copy to the device** (section C) – this gives you the one-click way back.
6. Recommended: download the backups `http://<device IP>/backup/flash.bin` and `/backup/fs.bin` and keep them.

## B. Updating to a newer version (the device runs Dayseemore OS)

**Since version 0.7.0** one step is enough: panel → **Device** → **Software** → **Check for updates** → **Update**
(or the `.bin.gz` file by hand at `http://<device IP>/update`). The browser then stores the matching panel by itself.

**From version 0.6.3 or older** the new version does not fit next to the running one, so this one time go through the
stock firmware (the `/update` page tells you the same):

1. Panel → **Device** → **Return to the stock firmware** → **Restore stock**
   (requires the stock copy on the device – section C). Without the copy: open `http://<device IP>/update`
   and upload the original **`FW-Smalltv-Ultra-V9.0.50.bin`** (see above).
2. After the restart the stock firmware runs. Open `http://<device IP>/update` and upload the new
   **`dayseemore-os-v<version>.bin.gz`** (as in A.2–A.3).

Settings normally survive. If they are lost, the panel offers to restore them from the copy kept in your
browser (or load a settings file: Device → Settings backup).

## C. Adding the stock copy to the device

The copy lets you restore the original firmware with one click, without the computer.
Do it once, after the first install (and again if the panel says there is no copy).

1. Download [the vendor's `.zip`](https://github.com/GeekMagicClock/smalltv-ultra/raw/main/Ultra-V9.0.50/FW-Smalltv-Ultra-V9.0.50.zip) and unpack **`FW-Smalltv-Ultra-V9.0.50.bin`**.
2. In Dayseemore OS open `http://<device IP>/update`.
3. Choose that file. The page checks it and recognises it as "Stock GeekMagic firmware SmallTV-Ultra-V9.0.50".
4. Click **"Save as stock copy (the current firmware stays)"** – the file is saved, nothing is flashed.
5. Panel → **Device** → **Return to the stock firmware** now shows the copy and the **Restore stock** button.

## D. Going back to stock for good

Either panel → Device → **Restore stock**, or upload the original `FW-Smalltv-Ultra-V9.0.50.bin` at
`http://<device IP>/update` and click **"Flash stock now"**. The stock firmware starts with its old
settings (its files were not touched).

---

For maintainers: after `./build.sh` run `tools/update_release.sh` – it copies the build here (only a safe image),
removes the previous version and writes the checksum and the report. CI compares this file with its own build.
