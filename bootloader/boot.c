/* Dayseemore OS permanent bootloader for the ESP8266.
 * Based on eboot from the ESP8266 Arduino core, Copyright (c) 2015-2016 Ivan Grokhotkov. All rights reserved.
 * Redistribution and use is permitted according to the conditions of the 3-clause BSD license
 * to be found in the LICENSE file.
 */
// Różnice względem eboot:
//  * zapisuje zadanie w trwałej pamięci, więc instalacja przerwana zanikiem zasilania zaczyna się od nowa,
//  * czyta obraz także z pliku w LittleFS (lista bloków w zadaniu), a nie tylko z ciągłego obszaru,
//  * wersję, której firmware nie potwierdzi w BOOT_TRIES startach, zastępuje poprzednią,
//  * nigdy nie zmienia sektora 0, czyli siebie - także gdy wgrywany jest oryginalny firmware,
//  * po zapisie każdego sektora sprawdza go odczytem.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "flash.h"
#include "eboot_command.h"
#include <uzlib.h>
#include "boot_job.h"

#ifndef BOOT_TEST
#define SWRST do { (*((volatile uint32_t*) 0x60000700)) |= 0x80000000; } while (0)
#else  // tools/test_boot
extern int load_app(void);
extern void leave(int how);
#define SWRST leave(3)
#endif

extern void ets_wdt_enable(void);
extern void ets_wdt_disable(void);
extern uint32_t crc_update(uint32_t crc, const uint8_t* data, size_t length);

#define ALIGNED __attribute__((aligned(4)))   // SPIRead i SPIWrite wymagają adresów podzielnych przez 4

struct boot_job job ALIGNED;
uint8_t source[FLASH_SECTOR_SIZE] ALIGNED;
uint8_t sector[FLASH_SECTOR_SIZE] ALIGNED;
uint8_t written[FLASH_SECTOR_SIZE] ALIGNED;
uint8_t gzip_dict[32768] ALIGNED;
const struct boot_image* in;
uint32_t in_pos;  // numer kolejnych 4 KB obrazu

#ifndef BOOT_TEST
int load_app(void)
{
    image_header_t header;
    uint32_t pos = APP_START_OFFSET;
    if (SPIRead(pos, &header, sizeof(header))) {
        return 1;
    }
    pos += sizeof(header);
    for (uint32_t i = 0; i < header.num_segments; ++i) {
        section_header_t section;
        if (SPIRead(pos, &section, sizeof(section))) {
            return 2;
        }
        pos += sizeof(section);
        const uint32_t a = section.address;
        // RAM danych, IRAM (32 albo 48 KB) i rejestry; kod w irom0 działa wprost z flash.
        if (a < 0x40000000 || (a >= 0x40100000 && a < 0x4010C000) || a >= 0x60000000) {
            if (SPIRead(pos, (void*)a, section.size)) {
                return 3;
            }
        }
        pos += section.size;
    }
    asm volatile("" ::: "memory");
    asm volatile("mov.n a1, %0\n"
                 "mov.n a3, %1\n"
                 "jx a3\n" : : "r"(0x3ffffff0), "r"(header.entry));
    __builtin_unreachable();
}
#endif

static int read_next(struct uzlib_uncomp* m)
{
    uint32_t skip = 0;
    uint32_t addr = in->src + in_pos * FLASH_SECTOR_SIZE;
    if (!in->src) {
        const uint32_t n = in_pos / 2;
        addr = BOOT_FS_ADDR + in->blk[n] * BOOT_FS_BLOCK + (in_pos & 1) * FLASH_SECTOR_SIZE;
        if (n && !(in_pos & 1)) {
            // Blok n > 0 pliku w LittleFS zaczyna się od ctz(n) + 1 wskaźników.
            for (uint32_t b = n; skip += 4, !(b & 1); b >>= 1) {}
        }
    }
    in_pos++;
    if (SPIRead(addr, source, sizeof(source))) {
        return -1;
    }
    m->source = source + skip;
    m->source_limit = source + sizeof(source);
    return *(m->source++);
}

// Zeruje pole stanu zadania.
static void done(uint32_t* field)
{
    *field = 0;
    SPIWrite(BOOT_JOB_ADDR + ((uint8_t*)field - (uint8_t*)&job), field, sizeof(*field));
}

enum { CHECK, WRITE, SAVE_AND_WRITE };

// CHECK: rozpakowuje obraz z kontrolą sumy, niczego nie zapisując. WRITE: wgrywa go od sektora 1 do końca.
// SAVE_AND_WRITE: zadanie jest dopiero w RAM, więc zapisuje je przed pierwszą zmianą firmware.
static int copy(const struct boot_image* image, int mode)
{
    struct uzlib_uncomp m;
    memset(&m, 0, sizeof(m));
    m.source_read_cb = read_next;
    in = image;
    in_pos = 0;
    if (read_next(&m) < 0) {
        return 4;
    }
    const bool gzip = source[0] == 0x1f && source[1] == 0x8b;
    if (gzip) {
        in_pos = 0;
        m.source = m.source_limit = NULL;
        uzlib_init();
        uzlib_uncompress_init(&m, gzip_dict, sizeof(gzip_dict));
        if (uzlib_gzip_parse_header(&m) != TINF_OK) {
            return 5;
        }
    } else if (!image->src || source[0] != 0xe9) {
        return 5;
    }
    uint32_t crc = ~0;
    bool last = false;
    for (uint32_t daddr = 0; !last; daddr += FLASH_SECTOR_SIZE) {
        if (daddr >= BOOT_FS_ADDR) {
            return 1;
        }
        if (gzip) {
            memset(sector, 0xff, sizeof(sector));
            m.dest_start = m.dest = sector;
            m.dest_limit = sector + sizeof(sector);
            const int res = uzlib_uncompress(&m);
            if (res != TINF_DONE && res != TINF_OK) {
                return 6;
            }
            crc = uzlib_crc32(sector, m.dest - sector, crc);
            last = res == TINF_DONE;
            if (last) {
                for (int i = 0; i < 4; i++) {
                    crc ^= (uint32_t)uzlib_get_byte(&m) << (8 * i);
                }
                if (~crc) {
                    return 7;  // inna suma niż w pliku .gz
                }
            }
            if (m.dest == sector) {
                break;  // koniec obrazu dokładnie na granicy sektora
            }
        } else {
            if (SPIRead(image->src + daddr, sector, sizeof(sector))) {
                return 3;
            }
            last = daddr + FLASH_SECTOR_SIZE >= image->size;
        }
        if (mode == CHECK || !daddr) {
            continue;  // sektor 0 to ten bootloader
        }
        if (daddr == FLASH_SECTOR_SIZE) {
            if (mode == SAVE_AND_WRITE) {
                job.touched = 0;
                SPIEraseSector(BOOT_JOB_ADDR / FLASH_SECTOR_SIZE);
                SPIWrite(BOOT_JOB_ADDR, &job, sizeof(job));
            } else {
                done(&job.touched);
            }
        }
        int left = 4;
        do {
            if (!--left) {
                return 9;
            }
            SPIEraseSector(daddr / FLASH_SECTOR_SIZE);
            SPIWrite(daddr, sector, sizeof(sector));
            SPIRead(daddr, written, sizeof(written));
        } while (memcmp(written, sector, sizeof(sector)));
    }
    return 0;
}

// Uszkodzony obraz odpada w próbie, zanim cokolwiek zmieni. 0: wgrany.
static int install(const struct boot_image* image, int mode)
{
    ets_wdt_disable();
    int res = copy(image, CHECK);
    if (!res) {
        res = copy(image, mode);
    }
    ets_wdt_enable();
    ets_printf("cp:%d\n", res);
    return res;
}

int main(void)
{
    struct eboot_command cmd;
    int res = 0;

    SPIRead(BOOT_JOB_ADDR, &job, sizeof(job));
    bool valid = job.magic == BOOT_MAGIC && job.crc == crc_update(0xffffffff, (const uint8_t*)&job.magic, BOOT_CRC_LEN);

    if (eboot_command_read(&cmd) == 0) {
        // Polecenie z Arduino (nasz firmware bez miejsca w LittleFS, oryginał, ESPHome): ciągły obraz.
        if (cmd.action == ACTION_COPY_RAW && !cmd.args[1]) {
            const bool same = valid && job.installed && job.img[0].src == cmd.args[0] && job.img[0].size == cmd.args[2];
            if (!same) {  // po resecie w trakcie kopiowania to samo zadanie już jest zapisane
                memset(&job, 0xff, sizeof(job));
                job.confirmed = 0;
                job.magic = BOOT_MAGIC;
                job.img[0].src = cmd.args[0];
                job.img[0].size = cmd.args[2];
                job.crc = crc_update(0xffffffff, (const uint8_t*)&job.magic, BOOT_CRC_LEN);
            }
            res = install(&job.img[0], same ? WRITE : SAVE_AND_WRITE);
            if (!res) {
                done(&job.installed);
            }
            valid = false;
        }
        eboot_command_clear();
    }
    if (valid && job.rolled) {
        bool back = false;
        if (job.installed) {
            res = install(&job.img[0], WRITE);
            if (!res) {
                done(&job.installed);
            } else if (job.touched) {
                done(&job.rolled);  // zły plik: zostaje dotychczasowa wersja, bez prób przy każdym starcie
            } else {
                back = true;
            }
        }
        if (!res && job.confirmed) {
            uint32_t k = 0;
            while (k < BOOT_TRIES && !job.tries[k]) {
                k++;
            }
            if (k < BOOT_TRIES) {
                done(&job.tries[k]);
            } else {
                back = true;
            }
        }
        if (back && job.img[1].size != 0xffffffff) {
            const int old = install(&job.img[1], WRITE);
            if (!old || !res) {
                done(&job.rolled);  // także gdy poprzednia wersja jest uszkodzona, a nowa kompletna
            }
            if (!old) {
                res = 0;
            }
        }
    }
    if (res && job.touched) {
        res = 0;  // zły obraz, ale nic jeszcze nie zmieniono: startuje dotychczasowy firmware
    }
    if (!res) {
        res = load_app();
    }
    ets_printf("e:%d\n", res);
    SWRST;
    while (true) {}
}
