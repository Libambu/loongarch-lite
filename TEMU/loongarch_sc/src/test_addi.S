# addi.w rd, rj, si12   (signed 12-bit immediate)
#   a0 = 1
#   a1 = 1 + (-1) = 0
#   a2 = -2048 = 0xFFFFF800      <- sign extension
#   a3 = 2047  = 0x000007FF
#include "trap.h"
    .org 0x0
    .text
    .global _start
_start:
    addi.w  $a0, $zero, 1
    addi.w  $a1, $a0, -1
    addi.w  $a2, $zero, -2048
    addi.w  $a3, $zero, 2047
    HIT_GOOD_TRAP

    .data
    .word 0x12345678
