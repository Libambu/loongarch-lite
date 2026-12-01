# andi rd, rj, ui12     (ZERO extended)
#   a0 = 0x800000FF
#   a1 = a0 & 0xFF  = 0x000000FF
#   a2 = a0 & 0x000 = 0x00000000
#include "trap.h"
    .org 0x0
    .text
    .global _start
_start:
    lu12i.w $a0, -0x80000
    ori     $a0, $a0, 0x0ff
    andi    $a1, $a0, 0xff
    andi    $a2, $a0, 0x000
    HIT_GOOD_TRAP

    .data
    .word 0x12345678
