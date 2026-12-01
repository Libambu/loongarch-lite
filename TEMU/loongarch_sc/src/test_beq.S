# beq rj, rd, offs16    target = PC + sext(offs16) << 2   (PC, not PC+4)
#   0x80000000  addi.w $a0,$zero,7
#   0x80000004  addi.w $a1,$zero,7
#   0x80000008  beq $a0,$a1,1f      taken -> 0x80000010
#   0x8000000c  addi.w $a2,$zero,111   SKIPPED  -> a2 stays 0
#   0x80000010  addi.w $a3,$zero,222   -> a3 = 222 = 0xDE
#   0x80000014  beq $a0,$zero,2f    not taken
#   0x80000018  addi.w $a4,$zero,333   -> a4 = 333 = 0x14D
#   0x8000001c  HIT_GOOD_TRAP
#include "trap.h"
    .org 0x0
    .text
    .global _start
_start:
    addi.w $a0, $zero, 7
    addi.w $a1, $zero, 7
    beq    $a0, $a1, 1f
    addi.w $a2, $zero, 111
1:
    addi.w $a3, $zero, 222
    beq    $a0, $zero, 2f
    addi.w $a4, $zero, 333
2:
    HIT_GOOD_TRAP

    .data
    .word 0x12345678
