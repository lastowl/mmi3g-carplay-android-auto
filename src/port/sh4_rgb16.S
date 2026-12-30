/* SPDX-License-Identifier: GPL-3.0-only
 * I420 to 16-bit colour (5 red, 6 green, 5 blue), two rows at a time, eight pixels (half a cache line) per step; see sh4_rgb.S.
 * Every second pixel, like a chessboard, is taken 4 levels brighter before the lowest bits are dropped, so that slow colour
 * changes stay smooth. end - d a multiple of 16 pixels, d and d2 32-byte aligned. The tables hold finished 16-bit parts. */
#define L r4
#define L2 r5
#define U r6
#define V r7
#define D r8
#define D2 r9
#define T r10
#define LASTV r11
#define LASTU r12
#define B r13
#define R r14
#define G r3
        .text
        .little
.macro  PIX s,d,o,up
        mov.b   @\s+,r0
        extu.b  r0,r0
        shll2   r0
.if \up
        add     #16,r0
.endif
        mov.l   @(r0,B),r1
        mov.l   @(r0,G),r2
        mov.l   @(r0,R),r0
        or      r2,r1
        or      r1,r0
        mov.w   r0,@(\o,\d)
.endm
/* the three table pointers for the next pair of u and v */
.macro  UV
        mov.b   @U+,r0
        shll2   r0
        shll2   r0
        mov.l   @(r0,T),B
        add     #4,r0
        mov.l   @(r0,T),G
        mov.b   @V+,r0
        shll2   r0
        shll2   r0
        add     #8,r0
        mov.l   @(r0,T),R
        add     #4,r0
        mov.l   @(r0,T),r1
        add     r1,G
.endm
.macro  FOUR o
        PIX     L,D,\o,0
        PIX     L,D,\o+2,1
        PIX     L2,D2,\o,1
        PIX     L2,D2,\o+2,0
.endm
.macro  BODY name,push
        .globl  \name
        .type   \name,@function
        .align  5
\name:
        mov.l   r8,@-r15
        mov.l   r9,@-r15
        mov.l   r10,@-r15
        mov.l   r11,@-r15
        mov.l   r12,@-r15
        mov.l   r13,@-r15
        mov.l   r14,@-r15
        mov.l   @(28,r15),D
        mov.l   @(32,r15),D2
        mov.l   @(40,r15),r0
        mov.l   @r0,T
        mov     #1,LASTU                /* 1,1 = no pointers yet; no plain colour looks like that */
        mov     #1,LASTV
        .align  5
1:      mov     D,r0
        tst     #16,r0
        bf      0f
        movca.l r0,@D
        movca.l r0,@D2
0:      mov.l   @U,r1
        mov.l   @V,r2
        cmp/eq  LASTU,r1
        bf/s    2f
        cmp/eq  LASTV,r2
        bt/s    4f                      /* the same plain colour as the eight pixels before */
        add     #4,U
        add     #-4,U
2:      swap.b  r1,r0                   /* four times the same u? */
        cmp/eq  r1,r0
        bf/s    5f
        swap.w  r1,r0
        cmp/eq  r1,r0
        bf/s    5f
        swap.b  r2,r0
        cmp/eq  r2,r0
        bf/s    5f
        swap.w  r2,r0
        cmp/eq  r2,r0
        bf/s    5f
        mov     r1,LASTU
        mov     r2,LASTV
        UV
        add     #3,U
        add     #-1,V
4:      mov.l   @L,r1
        mov.l   @(4,L),r2
        cmp/eq  r1,r2
        bf/s    3f
        add     #4,V
        mov.l   @L2,r2
        cmp/eq  r1,r2
        bf/s    3f
        mov.l   @(4,L2),r2
        cmp/eq  r1,r2
        bf/s    3f
        swap.b  r1,r2
        cmp/eq  r1,r2
        bf/s    3f
        swap.w  r1,r2
        cmp/eq  r1,r2
        bf/s    3f
        extu.b  r1,r0                   /* sixteen times the same brightness */
        shll2   r0
        mov.l   @(r0,B),r1
        mov.l   @(r0,G),r2
        or      r1,r2
        mov.l   @(r0,R),r1
        add     #16,r0
        or      r1,r2                   /* r2: the plain pixel */
        mov.l   @(r0,B),r1
        mov.l   r1,@-r15
        mov.l   @(r0,G),r1
        mov.l   @(r0,R),r0
        or      r1,r0
        mov.l   @r15+,r1
        or      r1,r0                   /* r0: the brighter one */
        mov     r2,r1
        shll16  r1
        or      r0,r1                   /* second row: bright, plain */
        shll16  r0
        or      r0,r2                   /* first row: plain, bright */
        add     #8,L
        add     #8,L2
.irp o,0,4,8
        mov.l   r2,@(\o,D)
        mov.l   r1,@(\o,D2)
.endr
        mov.l   r2,@(12,D)
        bra     8f
        mov.l   r1,@(12,D2)
        .align  4
3:      FOUR    0
        FOUR    4
        FOUR    8
        FOUR    12
        bra     8f
        nop
        .align  4
5:      mov     #1,LASTU
        mov     #1,LASTV
.irp o,0,4,8,12
        UV
        FOUR    \o
.endr
8:
.if \push
        mov     D,r0
        tst     #16,r0
        bt      7f
        ocbwb   @D
        ocbwb   @D2
7:
.endif
        mov.l   @(36,r15),r1
        add     #16,D
        cmp/hs  r1,D
        bt/s    9f
        add     #16,D2
        bra     1b
        nop
9:      mov.l   @r15+,r14
        mov.l   @r15+,r13
        mov.l   @r15+,r12
        mov.l   @r15+,r11
        mov.l   @r15+,r10
        mov.l   @r15+,r9
        rts
        mov.l   @r15+,r8
        .size   \name,.-\name
.endm
        BODY    mmi_sh4_rgb16,0
        BODY    mmi_sh4_rgb16_push,1
