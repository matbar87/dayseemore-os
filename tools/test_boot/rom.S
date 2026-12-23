// Namiastka ROM dla testu w QEMU: funkcje pod prawdziwymi adresami, start bootloadera i powrót z niego.
  .macro rom name, to
  .section .rom.\name, "ax"
  j 1f
  .align 4
2: .word \to
  .align 4
1: l32r a9, 2b
  jx a9
  .endm
  rom SPIRead, apiRead
  rom SPIWrite, romWrite
  rom SPIEraseSector, romErase
  rom memcmp, memcmp
  rom memset, memset
  rom divsi3, __divsi3
  rom udivsi3, __udivsi3
  rom landing, started
  rom reset, _start    // tu zaczyna procesor w QEMU

// Wyjątek procesora: bootloader zrobił coś niedozwolonego.
  .irp n, 1, 2, 3
  .section .rom.vector\n, "ax"
  j exception
  .endr
  .section .rom.exception, "ax"
  .literal_position
exception:
  rsr a2, exccause
  rsr a3, epc1
  movi a1, 0x3FFE0000
  movi a9, crash
  jx a9

  .section .rom.nop1, "ax"
  ret.n
  .section .rom.nop2, "ax"
  ret.n

// ets_printf("e:...") poprzedza reset procesora; inne napisy pomijamy.
  .section .rom.printf, "ax"
  j 1f
  .align 4
2: .word swReset
  .align 4
1: l8ui a9, a2, 0
  movi a10, 'e'
  beq a9, a10, 3f
  ret.n
3: l32r a9, 2b
  jx a9

  .text
  .align 4
  .literal_position
  .global _start
_start:
  movi a1, 0x3FFE0000
  movi a0, tests
  jx a0

  .align 4
  .global saveAndBoot
saveAndBoot:
  movi a9, saved
  s32i a0, a9, 0
  s32i a1, a9, 4
  s32i a12, a9, 8
  s32i a13, a9, 12
  s32i a14, a9, 16
  s32i a15, a9, 20
  movi a1, 0x3FFFFE00
  jx a2

  .align 4
  .global leave
leave:
  movi a9, howLeft
  s32i a2, a9, 0
  movi a9, saved
  l32i a0, a9, 0
  l32i a1, a9, 4
  l32i a12, a9, 8
  l32i a13, a9, 12
  l32i a14, a9, 16
  l32i a15, a9, 20
  ret.n

  .section .bss, "aw", @nobits
  .align 4
saved: .space 24
