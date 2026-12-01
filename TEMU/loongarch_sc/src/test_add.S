# add.w rd, rj, rk      (32-bit wraparound, must use uint32 arithmetic)
#   a0 = 0x80000000
#   a1 = 0xFFFFFFFF
#   a2 = a0 + a1 = 0x7FFFFFFF    <- overflow wraps
#   a3 = a1 + a1 = 0xFFFFFFFE
#include "trap.h"
    .org 0x0
    .text
    .global _start
_start:
    lu12i.w $a0, -0x80000
    addi.w  $a1, $zero, -1
    add.w   $a2, $a0, $a1
    add.w   $a3, $a1, $a1
    HIT_GOOD_TRAP

    .data
    .word 0x12345678
