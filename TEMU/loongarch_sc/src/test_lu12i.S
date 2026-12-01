# lu12i.w rd, si20      rd = sext(si20) << 12
#   a0 = 0x00000000
#   a1 = 0x00001000
#   a2 = 0xFFFFF000      (si20 = -1)
#   a3 = 0x7FFFF000      (si20 = 0x7FFFF, max positive)
#include "trap.h"
    .org 0x0
    .text
    .global _start
_start:
    lu12i.w $a0, 0x0
    lu12i.w $a1, 0x1
    lu12i.w $a2, -0x1
    lu12i.w $a3, 0x7ffff
    HIT_GOOD_TRAP

    .data
    .word 0x12345678
