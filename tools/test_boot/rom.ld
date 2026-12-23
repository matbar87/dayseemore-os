ENTRY(_start)
SECTIONS
{
  .x1 0x40000030 : { *(.rom.vector1) }
  .x2 0x40000050 : { *(.rom.vector2) }
  .x3 0x40000070 : { *(.rom.vector3) }
  .x4 0x40000100 : { *(.rom.exception) }
  .r0 0x50000000 : { *(.rom.reset) }
  .r1 0x400024CC : { *(.rom.printf) }
  .r2 0x40002FA0 : { *(.rom.nop1) }
  .r3 0x400030F0 : { *(.rom.nop2) }
  .r4 0x40004A00 : { *(.rom.SPIEraseSector) }
  .r5 0x40004A4C : { *(.rom.SPIWrite) }
  .r6 0x40004B1C : { *(.rom.SPIRead) }
  .r7 0x4000DC88 : { *(.rom.divsi3) }
  .r8 0x4000DEA8 : { *(.rom.memcmp) }
  .r9 0x4000E190 : { *(.rom.memset) }
  .r10 0x4000E21C : { *(.rom.udivsi3) }
  .r11 0x40140000 : { *(.rom.landing) }
  .text 0x40200000 : { *(.literal*) *(.text*) }
  .data 0x3FFC0000 : { *(.rodata*) *(.data*) *(.bss*) *(COMMON) }
}
