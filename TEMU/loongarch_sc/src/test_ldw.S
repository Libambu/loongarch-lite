# ld.w rd, rj, si12
#   .data @ 0x80010000 = 0x11223344, 0x80010004 = 0x55667788
#   a0 = 0x80010000
#   a1 = mem[0x80010000] = 0x11223344
#   a2 = mem[0x80010004] = 0x55667788
#include "trap.h"
    .org 0x0
    .text
    .global _start
_start:
    lu12i.w $a0, -0x7fff0
    ld.w    $a1, $a0, 0
    ld.w    $a2, $a0, 4
    HIT_GOOD_TRAP

    .data
    .word 0x11223344
    .word 0x55667788
