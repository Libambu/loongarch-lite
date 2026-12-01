# or rd, rj, rk
#   a0 = 0x000000F0
#   a1 = 0x0000000F
#   a2 = a0 | a1 = 0x000000FF
#   a3 = 0
#include "trap.h"
    .org 0x0
    .text
    .global _start
_start:
    addi.w $a0, $zero, 0xf0
    ori    $a1, $zero, 0x00f
    or     $a2, $a0, $a1
    or     $a3, $zero, $zero
    HIT_GOOD_TRAP

    .data
    .word 0x12345678
