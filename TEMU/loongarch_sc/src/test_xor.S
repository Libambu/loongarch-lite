# xor rd, rj, rk
#   a0 = 0x000000FF
#   a1 = 0x0000000F
#   a2 = a0 ^ a1 = 0x000000F0
#   a3 = 0
#include "trap.h"
    .org 0x0
    .text
    .global _start
_start:
    addi.w $a0, $zero, 0xff
    addi.w $a1, $zero, 0x0f
    xor    $a2, $a0, $a1
    xor    $a3, $a0, $a0
    HIT_GOOD_TRAP

    .data
    .word 0x12345678
