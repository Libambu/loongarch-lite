# pcaddu12i rd, si20    rd = PC + (sext(si20) << 12)   (PC of current insn!)
#   0x80000000: addi.w    $a1, $zero, 0
#   0x80000004: pcaddu12i $a0, 0x1   -> a0 = 0x80000004 + 0x1000 = 0x80001004
#   0x80000008: pcaddu12i $a2, 0x0   -> a2 = 0x80000008 + 0x0000 = 0x80000008
#include "trap.h"
    .org 0x0
    .text
    .global _start
_start:
    addi.w      $a1, $zero, 0
    pcaddu12i   $a0, 0x1
    pcaddu12i   $a2, 0x0
    HIT_GOOD_TRAP

    .data
    .word 0x12345678
