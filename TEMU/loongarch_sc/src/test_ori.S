# ori rd, rj, ui12      (ZERO extended, unlike addi.w)
#   a0 = 0x00000100
#   a1 = 0x000001FF
#   a2 = 0x00000FFF      <- ui12 = 0xFFF stays positive
#   a3 = 0x00000900
#include "trap.h"
    .org 0x0
    .text
    .global _start
_start:
    addi.w $a0, $zero, 0x100
    ori    $a1, $a0, 0x0ff
    ori    $a2, $zero, 0xfff
    ori    $a3, $a0, 0x800
    HIT_GOOD_TRAP

    .data
    .word 0x12345678
