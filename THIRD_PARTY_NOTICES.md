# Third-party components

Dayseemore OS's own code is under the MIT licence ([LICENSE](LICENSE)). The firmware image is built with,
and contains, the components below. Each keeps its own licence.

| Component | Where | Licence |
|---|---|---|
| Arduino ESP8266 core 3.1.2 (incl. Espressif NONOS SDK, lwIP, BearSSL, LittleFS) | linked into the firmware; downloaded by `tools/setup_toolchain.sh` | core: LGPL-2.1; SDK: Espressif licence; lwIP: BSD; BearSSL: MIT; LittleFS: BSD-3-Clause |
| TFT_eSPI 2.5.43 (fragment) | the ST7789 start-up register values and one gamma curve in `st7789.cpp` / `display.cpp`; the library itself is no longer linked | FreeBSD (BSD-2-Clause), © 2023 Bodmer – notice below |
| ArduinoJson 7.4.3 | linked into the firmware | MIT |
| eboot (from the Arduino ESP8266 core) | `bootloader/boot.c` is based on it; `bootloader/boot.bin` also contains uzlib | BSD-3-Clause, © 2015-2016 Ivan Grokhotkov – [LICENSE](bootloader/LICENSE); uzlib: zlib |
| uzlib (fragment) | `firmware/geekmagic_custom/src/uzlib/` | zlib – [LICENSE](firmware/geekmagic_custom/src/uzlib/LICENSE) |
| Barlow font | `fonts/` (converted into `fonts.cpp`) | SIL Open Font License 1.1 – [OFL.txt](fonts/OFL.txt) |
| Barlow font (subset) | `android/app/src/main/res/font/`, inside the Android app | SIL Open Font License 1.1 – [OFL.txt](android/app/src/main/assets/OFL.txt) |
| Kotlin standard library | inside the Android app; downloaded by Gradle | Apache-2.0 |
| Weather and air-quality data | fetched at run time from Open-Meteo | data CC BY 4.0 – attribution: Open-Meteo.com |
| Exchange rates | fetched at run time from [Frankfurter](https://frankfurter.dev/) | public data of Narodowy Bank Polski |

The Arduino ESP8266 core is LGPL-2.1: if you distribute firmware images, the source of this project and the
exact core version (pinned in `tools/setup_toolchain.sh`) let anyone rebuild and relink it.

TFT_eSPI notice (FreeBSD licence):

> Copyright (c) 2023 Bodmer (https://github.com/Bodmer). All rights reserved.
>
> Redistribution and use in source and binary forms, with or without modification, are permitted provided that
> the following conditions are met: 1. Redistributions of source code must retain the above copyright notice,
> this list of conditions and the following disclaimer. 2. Redistributions in binary form must reproduce the
> above copyright notice, this list of conditions and the following disclaimer in the documentation and/or
> other materials provided with the distribution.
>
> THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED
> WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
> PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY
> DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
> PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
> CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
> OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

## Not covered by the MIT licence

* The original GeekMagic firmware is **not** part of this repository: it belongs to GeekMagic and has no stated
  redistribution licence. `tools/get_stock.sh` downloads it from the vendor's own GitHub repository for local use
  (`release/stock/` is ignored by git).
* "GeekMagic" and "SmallTV" are names of their owner. This project is not affiliated with or endorsed by
  GeekMagic; the names are used only to say which device the firmware runs on.
