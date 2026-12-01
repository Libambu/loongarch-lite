# st.w rd, rj, si12
#   a0 = 0x80010000
#   st.w -> [0x80010000] = 0x000007FF
#   a2 = read back      = 0x000007FF
#   a3 = neighbour word = 0x55667788   (must NOT be overwritten)
#include "trap.h"
    .org 0x0
    .text
    .global _start
_start:
    lu12i.w $a0, -0x7fff0
    addi.w  $a1, $zero, 0x7ff
    st.w    $a1, $a0, 0
    ld.w    $a2, $a0, 0
    ld.w    $a3, $a0, 4
    HIT_GOOD_TRAP

    .data
    .word 0x11223344
    .word 0x55667788
