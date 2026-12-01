# ld.b rd, rj, si12     load 1 byte and SIGN extend to 32 bits
#   .data [0x80010000] = 0x112233A5   bytes(LE): A5 33 22 11
#   a1 = ld.b offset 0 = 0xA5 -> 0xFFFFFFA5
#   a2 = ld.b offset 1 = 0x33 -> 0x00000033
#include "trap.h"
    .org 0x0
    .text
    .global _start
_start:
    lu12i.w $a0, -0x7fff0
    ld.b    $a1, $a0, 0
    ld.b    $a2, $a0, 1
    HIT_GOOD_TRAP

    .data
    .word 0x112233A5
