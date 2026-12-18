# Third-party components

Dayseemore OS's own code is under the MIT licence ([LICENSE](LICENSE)). The firmware image is built with,
and contains, the components below. Each keeps its own licence.

| Component | Where | Licence |
|---|---|---|
| Arduino ESP8266 core 3.1.2 (incl. Espressif NONOS SDK, lwIP, BearSSL, LittleFS) | linked into the firmware; downloaded by `tools/setup_toolchain.sh` | core: LGPL-2.1; SDK: Espressif licence; lwIP: BSD; BearSSL: MIT; LittleFS: BSD-3-Clause |
| TFT_eSPI 2.5.43 | linked into the firmware | FreeBSD (BSD-2-Clause) and MIT parts – see the library's `license.txt` |
| ArduinoJson 7.4.3 | linked into the firmware | MIT |
| uzlib (fragment) | `firmware/geekmagic_custom/src/uzlib/` | zlib – [LICENSE](firmware/geekmagic_custom/src/uzlib/LICENSE) |
| Barlow font | `fonts/` (converted into `fonts.cpp`) | SIL Open Font License 1.1 – [OFL.txt](fonts/OFL.txt) |
| Weather and air-quality data | fetched at run time from Open-Meteo | data CC BY 4.0 – attribution: Open-Meteo.com |
| Exchange rates | fetched at run time from the NBP API | public data of Narodowy Bank Polski |

The Arduino ESP8266 core is LGPL-2.1: if you distribute firmware images, the source of this project and the
exact core version (pinned in `tools/setup_toolchain.sh`) let anyone rebuild and relink it.

## Not covered by the MIT licence

* The original GeekMagic firmware is **not** part of this repository: it belongs to GeekMagic and has no stated
  redistribution licence. `tools/get_stock.sh` downloads it from the vendor's own GitHub repository for local use
  (`release/stock/` is ignored by git).
* "GeekMagic" and "SmallTV" are names of their owner. This project is not affiliated with or endorsed by
  GeekMagic; the names are used only to say which device the firmware runs on.
