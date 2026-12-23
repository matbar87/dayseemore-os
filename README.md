# Dayseemore OS

**SMART DISPLAY FIRMWARE** · *More to see. Every day.*

**English** · [Polski](README-PL.md)

Custom firmware for the GeekMagic SmallTV Ultra (ESP8266, 240×240 display), installed over Wi-Fi.
The key principle: **it can always be replaced over Wi-Fi, and you can always go back to the original firmware**.

Detailed analysis of the stock firmware, flash map, size budget and risks: **[docs/ANALYSIS.md](docs/ANALYSIS.md)**.

> Status: version 0.10.0. Language: **English by default**, Polish selectable in the panel (Settings → Język / Language).
>
> **Install:** take `release/dayseemore-os-v0.10.0.bin.gz` and follow [release/README.md](release/README.md).

Every screen comes in two styles, **Ring** (default) and **Field**, selectable in the panel:

![Screens, Ring style](docs/img/screens_ring.png)

![Screens, Field style](docs/img/screens_field.png)

## Features

* **modules and the Store**: a new device starts with the weather, clock, timer, stopwatch and custom cards; you add the rest in the panel →
  **Modules**. Calendar, Gmail, tasks, Pomodoro, reminders, NBP rates, day of year, internet status and notifications are built in;
  another 28 come from the [Store](https://github.com/matbar87/dayseemore-store): electricity price, aurora, public holidays, frosty windscreen, pollen,
  Shelly and Tasmota plugs, parcels, trash collection… New ones appear without a firmware update, and you can write your own:
  [docs/MODULES.md](docs/MODULES.md),
* **two screen styles** (panel → Appearance) with the same data: *Ring* shows countdown progress, the time of day or
  today's events along the edge of the screen; in *Field* the top of the screen is a plane of color and a countdown is
  a level that drops with time,
* **weather screen**: clock, date alternating with the panel address, current and feels-like temperature, today's
  min/max, icon, humidity, chance of rain, wind with direction, sunrise and sunset, UV index, pressure and air quality
  (European AQI). Two layouts to choose from: a big clock with three pages of data (default; a new page every
  1–6 s, 2 s to start with) or everything at once. Data: Open-Meteo, no API key,
* **timer**: count down h:m:s or to a given date with repetition (once, daily, workdays, weekly, monthly,
  yearly); the alarm flashes the whole screen at full brightness,
* **stopwatch**: manual (start/pause in the panel) or counted from a date with repetition,
* **Google Calendar**: the current / next event today and the following ones, from the calendars you choose,
  through your own Apps Script (HTTPS with certificate check) – guide: [docs/CALENDAR.md](docs/CALENDAR.md);
  events on screen rotate every few seconds (1–6 s), refresh from every 5 min to once a day,
  automatic retry after a failed fetch (10/20 min), after 3 failures in a row a pause until refreshed in the panel,
* **forecast for tomorrow and the day after** (own screen): description and icon, min/max, average daytime
  temperature (9–18), chance and amount of rain, max wind; the same data in the panel (Weather),
* **next event** with a countdown to its start (own screen),
* **Pomodoro**: focus sessions and breaks, daily goal, 7-day statistics; the end of a phase takes over the screen,
* **Gmail** (optional, same script): new unread messages from today, sender and subject of the 3 newest,
  with its own refresh interval (as do tasks and the calendar),
* **Google Tasks** (optional, same script with the "Google Tasks API" service): tasks for today, overdue,
  number of open tasks and the nearest due date,
* **Smart Reminder**: up to 6 reminders (medicine, watering plants, bills…), one-off or repeating –
  daily, workdays, weekly, monthly, yearly or **every N days**; when due, the reminder screen takes over
  the display (the screen flashes), confirm with "Done" in the panel (`POST /api/reminder i=N|all`)
  and the previous screen returns,
* **detailed air quality**: PM2.5, PM10, NO₂, O₃, a 12 h AQI forecast and the best time to air the room,
* **NBP exchange rates** (Polish central bank, table A, in PLN; EUR, GBP, USD and gold by default) with a
  chart of the last 30 quotes – fetched through [Frankfurter](https://frankfurter.dev/) at boot and on workdays from 12:20 until today's rate is out,
* **custom cards**: up to 6 screens of your own (title, big value, description, chart) fed by your Google script or
  an HTTP request – without changing the firmware, guide: [docs/INTEGRATIONS.md](docs/INTEGRATIONS.md),
  and **[22 ready-made cards](docs/CARDS.md)** to paste into the script: trash collection, parcels, bills, budget, departures, laundry, weather warnings…
* **notifications** from a phone, a script or Home Assistant: a short full-screen message with a duration and priority,
* **[Android app](android/README.md)** ([download the APK](https://github.com/matbar87/dayseemore-os/releases/download/app/dayseemore-app.apk)):
  finds the devices on the network, live preview, timer, stopwatch and Pomodoro with their settings, messages on the
  screen, settings entered once for several devices,
* **MQTT** with Home Assistant discovery (optional): screen, brightness, rotation, notifications, timer and Pomodoro,
* **rain for 2 hours**: when it will start and stop, from 15-minute precipitation; in the rotation only when expected,
* **night clock** (optional): big dark-red digits and the outside temperature instead of the rotation at night,
* **consistent colors**: all screens use the selected theme's palette (separate colors only for alarms,
  the air-quality scale and the night clock),
* **day of year**: day number, year progress, days left, ISO week,
* **internet status**: ping (ICMP) to the router and 1.1.1.1 every 20 s, losses, Wi-Fi signal, 10-minute history,
* switching screens from the panel and automatic rotation (6 s per screen by default, one time for all or each its own, custom order,
  time windows – e.g. Pomodoro only 8:00–17:00),
* image position (panel → Appearance): the case hides the bottom lines of the display (8 px by default), so the image
  is laid out only on the visible part; the preview in the panel and the app shows exactly that part,
* **one-click return to stock**: the panel downloads the original firmware from [the vendor's repository](https://github.com/GeekMagicClock/smalltv-ultra/tree/main/Ultra-V9.0.50)
  and installs it (the device checks its MD5); a copy can also be stored on the device for later,
* **web panel in English or Polish** (also works on phones from 360 px wide): live screen preview, city search,
  weather interval, 17 ready-made themes (Amber by default) and 7 colors (applied instantly), brightness and night mode, Wi-Fi with
  scanning, time zone, panel password, restart, settings reset, firmware update, settings backup in the browser
  and in a file, color test (dark greys and theme line colors) with a choice of the panel's gamma curve (when a
  dark background glows too much or gets a tint),
* **update from the panel**: the panel checks the version on GitHub and installs it with one click,
* **update protection** (optional, turned on in the panel): a permanent bootloader finishes an update cut off by a power
  failure, and when the new version does not work, the previous one comes back by itself; you can also go back from the panel,
* `/update`: firmware upload validated in the browser and on the device (including the inside of `.gz` files:
  image header and unpacked size) with an MD5 checked before the copy is scheduled.
  It recognises the GeekMagic stock firmware, compresses images that are too big, and blocks images that
  would leave no way back,
* protection against requests from other sites (Origin/Host header checks) and an optional panel password,
* **QR codes instead of typing addresses**: with no Wi-Fi the screen shows a code that joins the `Dayseemore-Setup` network
  and then one that opens the panel (http://192.168.4.1); once connected to your Wi-Fi, a code with the new address
  (for 10 s, can be turned off in the panel: Clock),
* rescue mode after repeated crashes or 4 quick power cycles (then without the panel password,
  in case it was forgotten), with a QR code on the screen; if crashes continue there too – deep mode without the file
  system, the settings and the screen,
* backups: `/backup/flash.bin` (all 4 MB) and `/backup/fs.bin` (LittleFS),
* does not modify the stock firmware's data. Wi-Fi and brightness are read from its files, read-only.

## Ready-made firmware

The current version lives in **[release/](release/)**: `dayseemore-os-v<version>.bin.gz` (the file to upload),
`panel.gz` (the web panel), `latest.json` (for updates from the panel), SHA-256 checksums and the `check_image.py` report. The stock firmware is not included (it is GeekMagic's) –
the guide says where to get it, and `tools/get_stock.sh` downloads and verifies it.
Installation guide (which file, how to flash it, update protection, going back to stock): **[release/README.md](release/README.md)**.

The workflow `.github/workflows/firmware.yml` runs the tests and the build **only** on a push to `main`, a `v*`
tag or a manual run (working branches build nothing). On `main` it publishes the release
**Releases → `v<version>`** with `geekmagic_custom.bin.gz` (the same bytes as the file in `release/`), `panel.gz`,
SHA-256 checksums and the `check_image.py` report.

## Building

```bash
./build.sh
```

On the first run `tools/setup_toolchain.sh` downloads into `.sdk/` from GitHub: Arduino ESP8266 core 3.1.2
(the same version the vendor uses), ArduinoJson 7.4.3 and arduino-cli. You also need `ctags`
(e.g. `apt install universal-ctags`) and `zopfli` (`python3 -m pip install zopfli==0.2.3.post1`; the build fails without it). The output goes to `build/geekmagic_custom.bin` and `.bin.gz`,
and the automatic check `tools/check_image.py` runs at the end.

The build is reproducible. To refresh `release/` after a build:

```bash
tools/update_release.sh
```

It copies only an image that `check_image.py` rates as safe ("BEZPIECZNY").

## First install (from the stock firmware)

1. Check the image:

   ```bash
   python3 tools/check_image.py release/dayseemore-os-v0.10.0.bin.gz
   ```

2. Open `http://<device IP>/update` (the stock firmware's page) and upload **`release/dayseemore-os-v<version>.bin.gz`**
   (or your own `build/geekmagic_custom.bin.gz`).
   The raw `.bin` (≈612 KB) is bigger than the stock page's limit (536 KB); the `.gz` (≈430 KB) fits.
3. After the restart open `http://<IP>/` (or `http://dayseemore.local/`).
   If the device does not join your Wi-Fi, scan the QR codes on its screen (they join the `Dayseemore-Setup` network
   and open the panel).
   On the first visit the browser downloads the panel from GitHub and stores it on the device (a few seconds). Without
   internet in the browser, point it to the `release/panel.gz` file.
4. **Download the backups right away**: `/backup/flash.bin` and `/backup/fs.bin`.

## Going back to stock

Panel → **Settings → Return to the stock firmware → Restore stock**: the browser downloads the original firmware from the
vendor's GitHub page and the device installs it. With no internet in the browser, download [the vendor's `.zip`](https://github.com/GeekMagicClock/smalltv-ultra/raw/main/Ultra-V9.0.50/FW-Smalltv-Ultra-V9.0.50.zip)
beforehand and choose it at `http://<IP>/update` (no need to unpack it), or store a copy on the device
(**Save a copy on the device**, 364 KB) and restore from it at any time.

## Updating this firmware to a newer version

Since version 0.7.0 a new version fits next to the running one and installs **directly**:

* panel → **Settings → Software → Check for updates → Update** (file from GitHub, MD5 checked on the device),
* or manually: `http://<IP>/update` and the file `release/dayseemore-os-v<version>.bin.gz`.

After the update the browser stores the matching panel on the device by itself.

**Update protection** (since 0.9.0): panel → Settings → **Update protection → Turn on protection** replaces the startup program
of the device (the first 4 KB of the flash) with a [permanent one](bootloader/boot.c). From then on:

* an installation cut off by a power failure starts again and finishes by itself,
* a new version that does not start properly 4 times in a row is replaced with the previous one,
* the previous version stays on the device and can be restored from the panel. It takes about 430 KB, and
  the first update with protection on runs without it. When there is not enough room, the panel shows which photos added in
  the stock firmware you can delete. The files of the stock firmware itself stay, because returning to stock needs them.

This is voluntary. Writing the 4 KB takes a fraction of a second, but a power cut at that very moment means a UART repair,
so download `/backup/flash.bin` first. Without protection updates work as before.

**From version 0.6.3 or older** (≈670 KB, only ≈377 KB free) the first update still takes two steps:

1. panel → Settings → **Restore stock** (the copy stored on the device earlier), or upload
   the original `FW-Smalltv-Ultra-V9.0.50.bin` at `/update`,
2. on the stock firmware's `/update` page upload the new `release/dayseemore-os-v<version>.bin.gz` (stock limit 536 KB).

Settings (`/custom/config.txt`) and the stock copy usually stay in the device memory, but the settings file
sometimes disappears after going through the stock firmware. The panel therefore keeps a copy of the settings
(without passwords) in the browser and, when the device reports empty settings, offers to restore them with one
click (including the calendar URL and token – the Apps Script does not need to change). The settings file can also
be downloaded and loaded in panel → Settings → Settings backup. `build.sh` tells you whether a version updates
directly or needs this path.
Details and the UART emergency procedure: [docs/ANALYSIS.md](docs/ANALYSIS.md#7-going-back-to-the-stock-firmware).

## Layout

```
firmware/geekmagic_custom/   firmware code:
  main.cpp                     Wi-Fi, web server and panel API
  screen*.cpp                  screen layouts - shared with the simulator (screen_style.cpp: both styles)
  ui.cpp                       screen choice and rotation, refresh, alarm, night mode, when to show a QR code (qr.cpp)
  weather.cpp, rain.cpp        Open-Meteo: forecast, air quality, rain for 2 hours
  cards.cpp, notify.cpp        custom cards and notifications
  modules.cpp, expr.cpp        modules from the Store and the expressions in their recipes
  mqtt.cpp                     MQTT and Home Assistant discovery
  calendar.cpp, fx.cpp         Google (calendar, Gmail, Tasks via Apps Script), NBP exchange rates
  timers.cpp, schedule.cpp     timer, stopwatch, dates with repetition
  settings.cpp                 settings (/custom/config.txt), themes in themes.h
  ota.cpp, safe_boot.cpp       safe update, rescue mode, backups
  boot.cpp                     previous version and jobs for the permanent bootloader
  st7789.cpp, mdns.cpp         own display driver and .local name (smaller than the libraries)
bootloader/                  permanent bootloader (boot.c, based on eboot) and its tested binary boot.bin
web/panel.html               web panel -> build/panel.gz, kept in the device's file system (not in the firmware image)
web/update.html              /update page and panel installer, inside the firmware image (web_update.h; tools/make_web.py)
web/calendar_apps_script.gs  the Google Apps Script (the panel inserts the token and the enabled services)
examples/                    ready-made custom cards for the script: cards*.gs in English, karty*.gs in Polish
fonts/, tools/make_fonts.py  Barlow font (OFL) -> compact GMF format (RLE, 4-bit alpha) with Polish characters (fonts.cpp),
                             drawn by font_render.cpp (shared with the simulator)
tools/sim/                   PC screen simulator (render.sh -> docs/img/) and tests (test.sh)
tools/test_web_form/         multipart form test: the core's web server running on a PC (run.sh)
tools/test_boot/             bootloader tests: a power cut at every flash operation, on a PC and in QEMU (run.sh)
tools/test_cards/            tests of the ready-made cards on simulated Google services (node test.js)
tools/test_modules/          module tests on a PC: recipes, ready data, Google cards (run.sh)
tools/test_tls/              HTTPS test: the client of the device and real servers, on a PC (run.sh live)
tools/test_panel/            tests of the web panel in a browser with a simulated device and Store (run.sh)
tools/check_image.py         image and OTA budget validation before flashing
tools/update_release.sh      copies the built image into release/
tools/update_app.sh          checks the signed Android app and copies it into release/
tools/setup_toolchain.sh     build environment setup
build.sh                     build with settings matching the stock firmware (4M3M, DIO, 40 MHz)
release/                     current firmware (.bin.gz, checksums, check_image report) and the install guide
android/                     Dayseemore App for Android phones (Kotlin)
tools/get_stock.sh           downloads and verifies the original firmware from the vendor (not redistributed here)
docs/                        ANALYSIS.md (stock firmware analysis), CALENDAR.md (Google setup), INTEGRATIONS.md (cards, notifications, MQTT), CARDS.md (ready-made cards), MODULES.md (modules and the Store); Polish versions: *-PL.md
```

## Licence and disclaimer

Dayseemore OS is open source under the **[MIT licence](LICENSE)**: you may use, change, fork and
redistribute it, also commercially, as long as the copyright notice and the licence text stay with it.
Third-party components keep their own licences – see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

**At your own risk.** This is unofficial firmware. It is not made, endorsed or supported by GeekMagic;
"GeekMagic" and "SmallTV" are only used to name the device it runs on. Installing it may void the
manufacturer's warranty. The project takes care to keep the way back to the stock firmware open
(image checks, update protection, rescue mode), but a power cut during flashing or a hardware fault can still
leave the device needing a UART reflash. The software comes without any warranty (see the licence).
