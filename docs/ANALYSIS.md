# Analysis: custom firmware for the GeekMagic SmallTV Ultra

**English** · [Polski](ANALYSIS-PL.md)

Based on the official firmware images from the vendor's repository
[GeekMagicClock/smalltv-ultra](https://github.com/GeekMagicClock/smalltv-ultra) (versions 9.0.24–9.0.50),
the Arduino ESP8266 core source code, and the device configuration from the ESPHome database.

## 1. Summary

**It can be done, without opening the device.** Custom firmware can be installed and replaced over Wi-Fi.
Going back to the stock firmware also works over Wi-Fi. Conditions:

1. We build on the **same core** as the vendor (Arduino ESP8266 core 3.1.x) and with the **same flash layout**
   (4 MB, "FS: 3 MB / OTA: ~512 KB").
2. We keep to the **size budget**. The old and the new firmware must fit in 1 MB *at the same time*,
   in both directions (section 5).
3. Our firmware **always** serves the `/update` page: in normal operation, in access-point mode
   and in rescue mode.
4. We do not touch the stock firmware's data in LittleFS (photos, GIFs, settings, panel CSS/JS).

The firmware lives in `firmware/geekmagic_custom/`. Its first 4 KB (the bootloader) are byte-for-byte
identical to the stock image. (When this analysis was first written the skeleton had not yet run on a
physical device – section 9.)

## 2. Hardware

| Part | Value |
|---|---|
| SoC | ESP8266EX (ESP-12F module), 80 KB data RAM |
| Flash | 4 MB, DIO mode, 40 MHz (from the image header) |
| Display | ST7789V 240×240, hardware SPI, **no CS line**, SPI mode 3, color inversion, BGR |
| SPI | CLK = GPIO14, MOSI = GPIO13, DC = GPIO0, RST = GPIO2 |
| Backlight | GPIO5, PWM, active **low** |
| Buttons / touch | none |
| USB | power only (no USB-UART converter) |

Pin source: the "geekmagic-ultra" configuration in [esphome-devices](https://github.com/esphome/esphome-devices).
Note: DC on GPIO0 means the display shares a pin with boot-mode selection.
To flash over UART, GPIO0 must be shorted to GND at power-on.

## 3. What is in the stock firmware

Determined by analysing the binaries (headers, strings, constants in the code):

* **Arduino ESP8266 core 3.1.x.** The `eboot` bootloader segment is identical to releases 3.1.0–3.1.2
  and differs from 3.0.x and 2.7.x. SDK: NONOS 2.2.2-dev(38a443e).
* **Flash layout `eagle.flash.4m3m.ld`.** The constants `_FS_end = 0x405FA000` and `_FS_start = 0x40300000`
  sit next to each other in the code. The same in all versions 9.0.24–9.0.50.
* **LittleFS file system.** It holds e.g. `/wifi.json` (`{"a":"SSID","p":"password"}`),
  `/brt.json`, `/city.json`, `/key.json`, `/album.json`, `/theme_list.json`, `/image/*`, `/gif/*`
  and the web panel's assets (`css/style.css`, `js/settings.js`, `js/jquery.min.js` …).
* **Web panel.** 4 HTML pages (time, weather, photos, settings) are **compiled into the binary** (gzip).
  The other assets are in LittleFS. The API looks like `GET /set?key=value` plus `/*.json` (read).
* **Update.** The standard `ESP8266HTTPUpdateServer` at `/update`:
  * **no password** ("Unauthenticated Update"), like the whole panel,
  * accepts `.bin` **and `.bin.gz`**,
  * **does not check the device model** (hence the vendor's "check your model" warnings).
    The message "Firmware ONLY supports ESP8266!!!" comes from the SDK, not from validation,
  * the "Update FileSystem" form is commented out in the HTML. The library handler most likely still
    accepts it (the `filesystem` field); not verified.
* After starting without Wi-Fi the stock firmware opens the "GIFTV" AP for a minute.

## 4. Flash map (4 MB)

```
0x000000 ┌──────────────────────────────┐
         │ eboot (bootloader, 4 KB)     │  ← overwritten on EVERY update, unless ours is there (section 4a)
0x001000 │ application (current fw)     │
         │ ...free...                   │  ← the Updater writes the new image here (at the end of the area)
0x100000 ├──────────────────────────────┤  FS_start
         │ LittleFS (~2.98 MB)          │  stock data + our /custom folder
0x3FA000 ├──────────────────────────────┤  FS_end
         │ unused / bootloader's job    │
0x3FB000 │ EEPROM, RF calibration, SDK  │  ← incl. the remembered Wi-Fi (SDK)
0x400000 └──────────────────────────────┘
```

### How OTA works on the ESP8266 (and why it is safe)

1. The new image is written **into the free space after the current firmware**. The running program is not
   touched. An interrupted upload (Wi-Fi drop, closed tab) breaks nothing.
2. Only when the whole file has arrived and passed verification does `Update.end()` store a command for the
   bootloader in RTC memory.
3. After the restart `eboot` copies (and, if needed, unpacks the gzip of) the image to address 0x0.
   **These few seconds are the only time a power cut can damage the device.**
   Then UART is needed (section 8).

The ESP8266 has no A/B partitions and no automatic rollback. If a new image does not boot at all,
nothing more can be done over Wi-Fi. That is why we validate the image **before** flashing. Since version 0.9.0 an optional
bootloader of our own removes both limits.

### 4a. Permanent bootloader (since 0.9.0, optional)

`bootloader/boot.c` is based on eboot and takes the same 4 KB (3856 of 4088 B). The user installs it with a button in the panel;
the device accepts only the file whose MD5 is built into the firmware. Differences from eboot:

* **It never writes sector 0**, i.e. itself. Our updates, the stock firmware and ESPHome keep using it.
* **The job is stored in flash**, in the sector at `0x3FA000` (a gap in the flash layout that nothing uses), not in RTC memory. An installation cut off by a power failure starts again from the beginning. Commands from the standard Updater
  (stock, ESPHome) are turned into such a job too.
* **The image can be a file in LittleFS**: the firmware writes down the list of its blocks. The new version therefore does not
  have to fit next to the running one within 1 MB.
* **Every file is unpacked twice**: first without writing anything, to check the gzip CRC-32, then for real, with every
  sector read back. A damaged file changes nothing.
* **A new version runs on trial.** After 15 s of work with Wi-Fi (or 10 minutes without it) it confirms itself. After 4 starts
  without a confirmation, or when the new version enters rescue mode, the bootloader restores the previous one
  (`/custom/old.gz`). Only images that can confirm themselves (ours since 0.9.0) run on trial.

* **The previous version is the file it was installed from** (since 0.9.1). After a confirmed start the firmware keeps the
  installed file as `/custom/cur.gz` (≈430 KB), and at the next update renames it to `old.gz`. It recognises the file by its
  LittleFS blocks: they must be the ones the bootloader installed from, so the file has already been checked. Without such a
  file (the first update with protection on) the running firmware is copied from the flash uncompressed (≈614 KB), if it fits.

The job layout (`firmware/geekmagic_custom/boot_job.h`) and `boot.bin` are frozen: devices will keep the bootloader for good, so
newer firmware must stay compatible with it.

## 5. Size budget (the most important constraint)

The Updater requires `current_size (rounded up to 4 KB) + new_size ≤ 1 MB`.
The stock `/update` page subtracts another 4 KB.

| Quantity | Bytes |
|---|---|
| Firmware area (`FS_start`) | 1 048 576 |
| Stock 9.0.50 (`.bin`) | 505 200 |
| Stock 9.0.50 after `gzip -9` | 363 845 |
| **Max file uploadable from the stock 9.0.50 `/update` page** | **536 576** (`.bin` or `.bin.gz`) |
| Our firmware 0.10.1 | ≈614 000 (`.gz`: ≈432 000) |
| Free for OTA while our firmware 0.10.1 runs (as long as it is ≤ 614 400) | 434 176 → the next version installs directly, and stock comes back as `.bin.gz` (363 816). With our bootloader: all the free space in LittleFS |
| Reserve required for the way back (`RETURN_PATH_BYTES`, `check_image.py`) | 376 832 |
| **Max size of our firmware with the way back preserved** | 671 744 |

Conclusions:
* Installing our image from the stock firmware requires the `.bin` or `.bin.gz` file to be ≤ 524 KB.
  A compressed image may therefore unpack to as much as ~660 KB and more.
* Firmware bigger than 671 744 B would be a **one-way street**: the packed stock image would no longer fit.
  The `/update` page, the device itself (also for `.gz`: size from the gzip trailer) and `tools/check_image.py` **block** such images.
* Updating "over itself" requires `.gz of the new version ≤ 1 MB − current size`, i.e. in practice firmware
  ≤ ~610 KB. Versions up to 0.6.3 (≈670 KB) did not meet that and went **through the stock firmware**; version 0.7.0 fits
  with a ~25 KB margin. That is because the web panel (≈41 KB gzipped) moved to the file system, and TFT_eSPI, ESP8266mDNS
  and elliptic curves in TLS (Google scripts use RSA) were replaced by smaller code of our own or by nothing.
* What does not have to be in the image is not: the panel sits in the file system, theme colours in the panel, Store modules are short
  descriptions, and `sscanf` from the C library (3 KB, needed only to read the time zone) is replaced by `tz_scan.cpp`.
* HTTPS knows only the RSA key exchange. GitHub and Google accept it, but more and more servers require ECDHE. The AES-GCM cipher, without
  which GitHub refuses the connection, is added by `tls_gcm.cpp` (2.5 KB).
* The panel in the file system is checked (size and MD5 stored in the firmware). When it is missing or from another version,
  a small page inside the firmware image answers at `/` and downloads it. Updating never depends on the panel.
* **From the stock firmware only the `.bin.gz` can be installed** (the raw `.bin` exceeds 536 576 B). The biggest items in the
  image: BearSSL for HTTPS and the fonts with Polish characters. lwIP is the variant without extras (`lm2n`, −10 KB).

## 6. Risks and safeguards

| Scenario | Result without safeguards | Safeguard in this project |
|---|---|---|
| Uploading an ESP32 image, an image without the eboot bootloader, garbage | device does not boot → UART | Header validation in the browser **and** on the device (magic 0xE9, flash size ≤ 4 MB, first segment = eboot @0x4010F000). For `.gz` the device unpacks the start of the file (uzlib, the same decompressor as eboot) and checks the header, and the size from the gzip trailer must fit in 1 MB (eboot unpacks exactly that many bytes – more would overwrite LittleFS). |
| Image too big for the way back to stock | no way back over Wi-Fi | "One-way street" block (`/update` page, `check_image.py`) |
| Image too big for OTA | "Not enough space" error | The page gzips the image in the browser by itself. Verified that Chromium's gzip unpacks with the bootloader's `uzlib` code into an identical image. |
| Interrupted / incomplete / corrupted upload | (stock `end(true)` may accept a shorter file); eboot does not check the gzip checksum | `?size=` and `?md5=` required (without them only with `force=1`): the device accepts exactly that many bytes and the Updater compares the MD5 before scheduling the copy. The browser unpacks the whole `.gz` beforehand (checks the CRC). |
| Uploading a file-system image | an interrupted write destroys LittleFS (settings, stock copy, stock files) | Our `/update` does not accept FS images (UART only). |
| A malicious web page makes the browser post a form to the device (CSRF, DNS rebinding) | installing arbitrary firmware | Requests whose `Origin` header differs from the device address, or whose `Host` header is not the device IP/name, are rejected (403). |
| Forgotten panel password | no update and no way back | In rescue mode entered by power cycles (physical access) the password is skipped. Passwords are not trimmed of spaces. |
| Power loss while saving settings | empty/truncated configuration | Write to a temporary file, size check, atomic rename. |
| Crash while mounting LittleFS or loading settings | restart loop, also in rescue mode | After 5 failures in a row: **deep rescue mode** – no LittleFS and no settings, only Wi-Fi from the SDK, AP and `/update`. |
| Out of memory during an HTTPS connection (calendar) | restart | Free-memory threshold before connecting; an RTC marker – after a crash during TLS, fetching is paused until a manual refresh. |
| New firmware does not join Wi-Fi | no access | After 25 s it opens the `Dayseemore-Setup` AP (captive portal, http://192.168.4.1) with `/update`. While someone is connected to the AP, STA connection attempts are paused (otherwise the radio hops channels and the phone loses the connection). Wi-Fi comes from our own config, the SDK record, or the stock `/wifi.json` (read only). |
| Bug in the application code → restart loop | no access | **Rescue mode**: after 3 restarts caused by an exception/watchdog, or after 4 quick power cycles, only Wi-Fi, AP and `/update` start, with a QR code on the screen. In deep rescue mode the screen stays dark. |
| Crash before `SafeBoot::begin()` (very early) | → UART | Minimal code before that point. With our bootloader the previous version comes back after 4 failed starts. |
| Power loss while eboot copies | → UART | With our bootloader the installation starts again and finishes. With the standard one it cannot be eliminated; the window lasts a few seconds. |
| Power loss while our bootloader is being written | → UART | The only such moment left: erasing and writing one 4 KB sector, once in the device's life. The panel warns about it, and the step is voluntary. |
| LittleFS damaged/formatted | stock loses its panel CSS/JS, photos, settings | LittleFS is mounted **without auto-format**. Writes only to `/custom/`. Backups `/backup/fs.bin` and `/backup/flash.bin` (full 4 MB). |
| Flash layout different from stock | stock would not find its FS | The same `eagle.flash.4m3m.ld`. `/api/info` shows `layout_ok`. |
| Someone on the network installs arbitrary firmware | (the same in stock) | Optional panel password (HTTP Basic, user `admin`). The open AP is turned off while the network connection works. |

## 7. Going back to the stock firmware

1. Panel → Settings → **Restore stock**. The browser downloads
   [the vendor's `.zip`](https://github.com/GeekMagicClock/smalltv-ultra/raw/main/Ultra-V9.0.50/FW-Smalltv-Ultra-V9.0.50.zip),
   turns it into a `.gz` (the same compressed data, other headers) and sends it; the device checks the MD5 built into the panel.
2. Without the panel or the internet: open `http://<device IP>/update` (or `http://192.168.4.1/update` in AP mode), choose the
   `.zip` or the unpacked `.bin` (the page checks it right away and recognises "Stock GeekMagic firmware
   SmallTV-Ultra-V9.0.50"), then click "Flash stock now".
3. After the restart the stock firmware starts with its previous settings, because its files in LittleFS were not touched.

## 8. Last resort: UART

When the device does not boot at all (e.g. a power cut during the copy):
1. Open the case (2 screws underneath). Connect a 3.3 V USB-UART adapter to TX, RX, GND and 3V3
   (solder points labelled in the photo in the ESPHome database).
2. Short GPIO0 to GND and power on.
3. Write the backup: `esptool --chip esp8266 write_flash 0x0 geekmagic-flash-4MB.bin`
   (the dump from `/backup/flash.bin`) or just the stock image: `esptool write_flash 0x0 FW-Smalltv-Ultra-V9.0.50.bin`.

**Recommendation:** right after the first start of the custom firmware, download `/backup/flash.bin`
and `/backup/fs.bin` and keep them.

## 9. Status and what had to be checked on the device

Done and verified in the build environment:
* compilation (Arduino ESP8266 core 3.1.2, ArduinoJson 7.4.3),
* screen layouts: the same drawing code (`screen*.cpp`) compiled on a PC in the simulator
  (`tools/sim/`) – previews in `docs/img/`,
* screen refresh (since 0.8.0): in both styles, both weather layouts and both languages a partial redraw leaves exactly
  the same pixels as a full one (`tools/sim/test_redraw.cpp`),
* image position (since 0.8.1): the display code from the device (`canvas_tft.cpp`) on a fake ST7789, for every slider
  value – the preview equals the visible part of the display pixel by pixel, the ring keeps 3 px from every edge, and
  the ring and the content never damage each other (`tools/sim/test_matrix.cpp`),
* HTTPS: the real client of the core and BearSSL connect on a PC to a local server with each cipher in turn, and to GitHub and Frankfurter
  (`tools/test_tls/run.sh live`),
* dates with repetition (`schedule.cpp`), mDNS, MQTT packets and the rain calculation: unit tests (`tools/sim/test.sh`),
* cards, notifications, rain, MQTT (a real Mosquitto broker): the actual firmware code running on a PC in the ESP8266 core
  emulator,
* multipart forms (`web_form.cpp`, since version 0.7.1): the core's web server on a PC with memory error detection
  (`tools/test_web_form/run.sh`). In this function the library of core 3.1.2 reads and writes outside the field array and
  waits forever when the connection breaks (`run.sh stock` shows it), so the firmware substitutes its own version,
* the web panel in Chromium against a mock API (saving settings, themes, city search, Wi-Fi scan),
* bootloader and header in our image identical to stock; OTA budget in both directions with a margin,
* permanent bootloader (since 0.9.0): the actual `boot.bin` in QEMU (ESP8266 processor) and the same code on a PC with memory
  error detection. The power goes out at every flash operation in turn, then once more while recovering; the device
  must always end up with a complete, working version. Also with real images (0.8.4 ↔ stock 9.0.50) and together with the
  firmware code on a real LittleFS (`tools/test_boot/run.sh`),
* the `/update` page logic in Chromium against a mock device: lets through the stock image (recognised as
  "SmallTV-Ultra-V9.0.50") and our `.gz`; blocks a "one-way" image, an image without eboot and garbage;
  compresses an image that is too big automatically,
* gzip from the browser and `gzip -9` unpack with the bootloader's `uzlib` code byte for byte.

Originally not verifiable without the device (to check at the first start, ideally with UART attached):
* version 0.7.0: the new display driver (`st7789.cpp`, same registers as before), the `.local` name, MQTT with Home Assistant,
* version 0.7.1: uploading firmware, the panel and the stock copy through the new form reader (`web_form.cpp`),
* version 0.8.0: how the new screens look on the real panel, especially the thin ring at the edge of the case,
* version 0.8.1: how many lines the case really hides (the image position slider),
* version 0.9.0: turning on update protection and installing with the new bootloader. The bootloader itself works on a real device; an installation from
  LittleFS and a return to the previous version have been tested only in simulation so far,
* display colors and orientation (registers in `st7789.cpp`),
* backlight polarity,
* the actual format and contents of `/wifi.json` (whether the password is plain text since 9.0.32),
* stability with Wi-Fi + web server + display (RAM), especially the screenshot for the panel (2 sprites, ~16 KB),
* fetching weather and air quality from Open-Meteo over HTTP,
* performance of drawing anti-aliased fonts (timer refresh every second).

## 10. Directions

On this base you can build your own "screens": clock, weather (e.g. Open-Meteo without an API key), showing
photos/GIFs from the existing album in LittleFS, counters, a REST API for sending images.
Content without changing the firmware: [custom cards and notifications](INTEGRATIONS.md). RAM is the limit (~40 KB of free heap while running).
A full 240×240×16-bit frame buffer (115 KB) does not fit, so we draw directly or with small sprites.
