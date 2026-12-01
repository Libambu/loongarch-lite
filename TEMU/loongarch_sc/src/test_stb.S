# st.b rd, rj, si12     only the low 8 bits are written
#   .data [0x80010000] = 0x11223344   bytes(LE): 44 33 22 11
#   store 0xA5 at offset 1 -> 44 A5 22 11 = 0x1122A544
#   a2 = read back = 0x1122A544   (only one byte changed)
#include "trap.h"
    .org 0x0
    .text
    .global _start
_start:
    lu12i.w $a0, -0x7fff0
    addi.w  $a1, $zero, 0x5a5
    st.b    $a1, $a0, 1
    ld.w    $a2, $a0, 0
    HIT_GOOD_TRAP

    .data
    .word 0x11223344
