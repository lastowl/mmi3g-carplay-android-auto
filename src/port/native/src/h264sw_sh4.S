/* written by gen_mc.py, do not edit. SPDX-License-Identifier: MIT */
	.text
	.align 5
slow5:
	mov.l r1,@-r15
	mov.l r2,@-r15
	mov.l r3,@-r15
	mov.l .Lk1,r2
	mov.l @(16,r15),r1
	mov.l .Lk2,r0
	add r0,r1
	mov.l .Lk3,r0
	and r0,r1
	extu.w r1,r0
	mov.b @(r0,r2),r3
	mov r3,r0
	mov.b r0,@(0,r4)
	shlr16 r1
	mov r1,r0
	mov.b @(r0,r2),r3
	mov r3,r0
	mov.b r0,@(2,r4)
	mov.l @(12,r15),r1
	mov.l .Lk4,r0
	add r0,r1
	mov.l .Lk5,r0
	and r0,r1
	extu.w r1,r0
	mov.b @(r0,r2),r3
	mov r3,r0
	mov.b r0,@(1,r4)
	shlr16 r1
	mov r1,r0
	mov.b @(r0,r2),r3
	mov r3,r0
	mov.b r0,@(3,r4)
	mov.l @r15+,r3
	mov.l @r15+,r2
	mov.l @r15+,r1
	rts
	add #8,r15
	.align 2
.Lk1:
	.long mmi_h264_cliptab+4352-80
.Lk2:
	.long 0x00500050
.Lk3:
	.long 0x07ff07ff
.Lk4:
	.long 0x00500050
.Lk5:
	.long 0x07ff07ff
	.align 5
	.global mmi_fh
	.type mmi_fh,@function
mmi_fh:
	mov.l r8,@-r15
	mov.l r9,@-r15
	mov.l r10,@-r15
	mov.l r11,@-r15
	mov.l r12,@-r15
	mov.l r13,@-r15
	mov.l r14,@-r15
	sts.l pr,@-r15
	mov.l @(32,r15),r0
	mov.l @(36,r15),r1
	add #-12,r15
	mov.l r5,@(0,r15)
	mov.l r1,@(8,r15)
	add #-4,r7
	sub r0,r7
	mov.l r7,@(4,r15)
	add #-2,r6
	mov.l .Lk6,r13
	mov.l .Lk7,r14
	mov.l .Lk8,r5
	mov #-5,r7
	bra 1f
	nop
	.align 2
.Lk6:
	.long 0x00100010
.Lk7:
	.long 0x00ff00ff
.Lk8:
	.long 0x07000700
1:
	cmp/eq #16,r0
	bf .Ln33
	bra .Lw20
	nop
.Ln33:
	cmp/eq #8,r0
	bf .Ln34
	bra .Lw27
	nop
.Ln34:
	bra .Lw32
	nop
.Ls12:
	mov.l r1,@-r15
	bsr slow5
	mov.l r2,@-r15
	bra .Lb13
	nop
.Ls14:
	add #4,r4
	mov.l r8,@-r15
	bsr slow5
	mov.l r9,@-r15
	add #-4,r4
	bra .Lb15
	nop
.Lw20:
	.align 5
.Lrow10:
	movua.l @r6,r0
	add #2,r6
	mov r0,r1
	and r14,r1
	shlr8 r0
	and r14,r0
	mov r0,r2
	movua.l @r6,r0
	add #2,r6
	mov r0,r3
	and r14,r3
	shlr8 r0
	and r14,r0
	mov r0,r11
	movua.l @r6,r0
	add #2,r6
	mov r0,r8
	and r14,r8
	shlr8 r0
	and r14,r0
	mov r0,r9
	mov r3,r12
	add r11,r12
	shll2 r12
	sub r2,r12
	sub r8,r12
	add r9,r1
	add r12,r1
	shll2 r12
	add r12,r1
	add r13,r1
	shld r7,r1
	movua.l @r6,r0
	add #2,r6
	mov r0,r10
	and r14,r10
	shlr8 r0
	mov r11,r12
	add r8,r12
	shll2 r12
	sub r3,r12
	sub r9,r12
	add r10,r2
	add r12,r2
	shll2 r12
	add r12,r2
	add r13,r2
	shld r7,r2
	and r14,r0
	mov r0,r11
	mov r1,r12
	or r2,r12
	tst r5,r12
	bf .Ls12
	and r14,r1
	and r14,r2
	shll8 r2
	or r2,r1
	mov.l r1,@(0,r4)
.Lb13:
	movua.l @r6,r0
	add #2,r6
	mov r0,r1
	and r14,r1
	shlr8 r0
	and r14,r0
	mov r0,r2
	mov r10,r12
	add r11,r12
	shll2 r12
	sub r9,r12
	sub r1,r12
	add r2,r8
	add r12,r8
	shll2 r12
	add r12,r8
	add r13,r8
	shld r7,r8
	movua.l @r6,r0
	add #2,r6
	mov r0,r3
	and r14,r3
	shlr8 r0
	mov r11,r12
	add r1,r12
	shll2 r12
	sub r10,r12
	sub r2,r12
	add r3,r9
	add r12,r9
	shll2 r12
	add r12,r9
	add r13,r9
	shld r7,r9
	and r14,r0
	mov r0,r11
	mov r8,r12
	or r9,r12
	tst r5,r12
	bf .Ls14
	and r14,r8
	and r14,r9
	shll8 r9
	or r9,r8
	mov.l r8,@(4,r4)
.Lb15:
	movua.l @r6,r0
	add #2,r6
	mov r0,r8
	and r14,r8
	shlr8 r0
	and r14,r0
	mov r0,r9
	mov r3,r12
	add r11,r12
	shll2 r12
	sub r2,r12
	sub r8,r12
	add r9,r1
	add r12,r1
	shll2 r12
	add r12,r1
	add r13,r1
	shld r7,r1
	movua.l @r6,r0
	add #2,r6
	mov r0,r10
	and r14,r10
	shlr8 r0
	mov r11,r12
	add r8,r12
	shll2 r12
	sub r3,r12
	sub r9,r12
	add r10,r2
	add r12,r2
	shll2 r12
	add r12,r2
	add r13,r2
	shld r7,r2
	and r14,r0
	mov r0,r11
	mov r1,r12
	or r2,r12
	tst r5,r12
	bf .Ls16
	and r14,r1
	and r14,r2
	shll8 r2
	or r2,r1
	mov.l r1,@(8,r4)
.Lb17:
	movua.l @r6,r0
	add #2,r6
	mov r0,r1
	and r14,r1
	shlr8 r0
	and r14,r0
	mov r0,r2
	mov r10,r12
	add r11,r12
	shll2 r12
	sub r9,r12
	sub r1,r12
	add r2,r8
	add r12,r8
	shll2 r12
	add r12,r8
	add r13,r8
	shld r7,r8
	movua.l @r6,r0
	add #2,r6
	mov r0,r3
	and r14,r3
	shlr8 r0
	mov r11,r12
	add r1,r12
	shll2 r12
	sub r10,r12
	sub r2,r12
	add r3,r9
	add r12,r9
	shll2 r12
	add r12,r9
	add r13,r9
	shld r7,r9
	and r14,r0
	mov r0,r11
	mov r8,r12
	or r9,r12
	tst r5,r12
	bf .Ls18
	and r14,r8
	and r14,r9
	shll8 r9
	or r9,r8
	mov.l r8,@(12,r4)
.Lb19:
	mov.l @(0,r15),r0
	add r0,r4
	mov.l @(4,r15),r0
	add r0,r6
	mov.l @(8,r15),r0
	dt r0
	bt/s .Lend11
	mov.l r0,@(8,r15)
	bra .Lrow10
	nop
.Ls16:
	add #8,r4
	mov.l r1,@-r15
	bsr slow5
	mov.l r2,@-r15
	add #-8,r4
	bra .Lb17
	nop
.Ls18:
	add #12,r4
	mov.l r8,@-r15
	bsr slow5
	mov.l r9,@-r15
	add #-12,r4
	bra .Lb19
	nop
.Lend11:
	bra .Lfin9
	nop
.Ls23:
	mov.l r1,@-r15
	bsr slow5
	mov.l r2,@-r15
	bra .Lb24
	nop
.Lw27:
	.align 5
.Lrow21:
	movua.l @r6,r0
	add #2,r6
	mov r0,r1
	and r14,r1
	shlr8 r0
	and r14,r0
	mov r0,r2
	movua.l @r6,r0
	add #2,r6
	mov r0,r3
	and r14,r3
	shlr8 r0
	and r14,r0
	mov r0,r11
	movua.l @r6,r0
	add #2,r6
	mov r0,r8
	and r14,r8
	shlr8 r0
	and r14,r0
	mov r0,r9
	mov r3,r12
	add r11,r12
	shll2 r12
	sub r2,r12
	sub r8,r12
	add r9,r1
	add r12,r1
	shll2 r12
	add r12,r1
	add r13,r1
	shld r7,r1
	movua.l @r6,r0
	add #2,r6
	mov r0,r10
	and r14,r10
	shlr8 r0
	mov r11,r12
	add r8,r12
	shll2 r12
	sub r3,r12
	sub r9,r12
	add r10,r2
	add r12,r2
	shll2 r12
	add r12,r2
	add r13,r2
	shld r7,r2
	and r14,r0
	mov r0,r11
	mov r1,r12
	or r2,r12
	tst r5,r12
	bf .Ls23
	and r14,r1
	and r14,r2
	shll8 r2
	or r2,r1
	mov.l r1,@(0,r4)
.Lb24:
	movua.l @r6,r0
	add #2,r6
	mov r0,r1
	and r14,r1
	shlr8 r0
	and r14,r0
	mov r0,r2
	mov r10,r12
	add r11,r12
	shll2 r12
	sub r9,r12
	sub r1,r12
	add r2,r8
	add r12,r8
	shll2 r12
	add r12,r8
	add r13,r8
	shld r7,r8
	movua.l @r6,r0
	add #2,r6
	mov r0,r3
	and r14,r3
	shlr8 r0
	mov r11,r12
	add r1,r12
	shll2 r12
	sub r10,r12
	sub r2,r12
	add r3,r9
	add r12,r9
	shll2 r12
	add r12,r9
	add r13,r9
	shld r7,r9
	and r14,r0
	mov r0,r11
	mov r8,r12
	or r9,r12
	tst r5,r12
	bf .Ls25
	and r14,r8
	and r14,r9
	shll8 r9
	or r9,r8
	mov.l r8,@(4,r4)
.Lb26:
	mov.l @(0,r15),r0
	add r0,r4
	mov.l @(4,r15),r0
	add r0,r6
	mov.l @(8,r15),r0
	dt r0
	bt/s .Lend22
	mov.l r0,@(8,r15)
	bra .Lrow21
	nop
.Ls25:
	add #4,r4
	mov.l r8,@-r15
	bsr slow5
	mov.l r9,@-r15
	add #-4,r4
	bra .Lb26
	nop
.Lend22:
	bra .Lfin9
	nop
.Lw32:
	.align 5
.Lrow28:
	movua.l @r6,r0
	add #2,r6
	mov r0,r1
	and r14,r1
	shlr8 r0
	and r14,r0
	mov r0,r2
	movua.l @r6,r0
	add #2,r6
	mov r0,r3
	and r14,r3
	shlr8 r0
	and r14,r0
	mov r0,r11
	movua.l @r6,r0
	add #2,r6
	mov r0,r8
	and r14,r8
	shlr8 r0
	and r14,r0
	mov r0,r9
	mov r3,r12
	add r11,r12
	shll2 r12
	sub r2,r12
	sub r8,r12
	add r9,r1
	add r12,r1
	shll2 r12
	add r12,r1
	add r13,r1
	shld r7,r1
	movua.l @r6,r0
	add #2,r6
	mov r0,r10
	and r14,r10
	shlr8 r0
	mov r11,r12
	add r8,r12
	shll2 r12
	sub r3,r12
	sub r9,r12
	add r10,r2
	add r12,r2
	shll2 r12
	add r12,r2
	add r13,r2
	shld r7,r2
	and r14,r0
	mov r0,r11
	mov r1,r12
	or r2,r12
	tst r5,r12
	bf .Ls30
	and r14,r1
	and r14,r2
	shll8 r2
	or r2,r1
	mov.l r1,@(0,r4)
.Lb31:
	mov.l @(0,r15),r0
	add r0,r4
	mov.l @(4,r15),r0
	add r0,r6
	mov.l @(8,r15),r0
	dt r0
	bt/s .Lend29
	mov.l r0,@(8,r15)
	bra .Lrow28
	nop
.Ls30:
	mov.l r1,@-r15
	bsr slow5
	mov.l r2,@-r15
	bra .Lb31
	nop
.Lend29:
	bra .Lfin9
	nop
.Lfin9:
	add #12,r15
	lds.l @r15+,pr
	mov.l @r15+,r14
	mov.l @r15+,r13
	mov.l @r15+,r12
	mov.l @r15+,r11
	mov.l @r15+,r10
	mov.l @r15+,r9
	mov.l @r15+,r8
	rts
	nop
	.align 5
	.global mmi_fv
	.type mmi_fv,@function
mmi_fv:
	mov.l r8,@-r15
	mov.l r9,@-r15
	mov.l r10,@-r15
	mov.l r11,@-r15
	mov.l r12,@-r15
	mov.l r13,@-r15
	mov.l r14,@-r15
	sts.l pr,@-r15
	mov.l @(32,r15),r0
	mov.l @(36,r15),r1
	add #-20,r15
	mov.l r0,@(0,r15)
	mov.l r1,@(16,r15)
	mov.l r7,@(12,r15)
	sub r7,r6
	sub r7,r6
	mov.l r6,@(8,r15)
	add #-1,r1
	mul.l r1,r5
	sts macl,r0
	add r0,r4
	mov.l r4,@(4,r15)
	neg r5,r0
	lds r0,macl
	mov.l .Lk35,r12
	mov.l .Lk36,r13
	mov.l .Lk37,r14
	mov #-5,r5
	bra .Lstrip38
	nop
	.align 2
.Lk35:
	.long 0x00100010
.Lk36:
	.long 0x00ff00ff
.Lk37:
	.long 0x07000700
	.align 5
.Lstrip38:
	mov.l @(4,r15),r0
	lds r0,mach
	mov.l @(8,r15),r6
	mov.l @(12,r15),r7
	mov.l @(16,r15),r4
	mov #-1,r0
	mov.l r0,@-r15
	movua.l @r6,r0
	add r7,r6
	and r13,r0
	mov r0,r1
	movua.l @r6,r0
	add r7,r6
	and r13,r0
	mov r0,r2
	movua.l @r6,r0
	add r7,r6
	and r13,r0
	mov r0,r3
	movua.l @r6,r0
	add r7,r6
	and r13,r0
	mov r0,r8
	movua.l @r6,r0
	add r7,r6
	and r13,r0
	mov r0,r9
.Ll40:
	movua.l @r6,r0
	add r7,r6
	and r13,r0
	mov r0,r10
	mov r3,r11
	add r8,r11
	shll2 r11
	sub r2,r11
	sub r9,r11
	add r10,r1
	add r11,r1
	shll2 r11
	add r11,r1
	add r12,r1
	shld r5,r1
	dt r4
	bt/s .Lda39
	mov.l r1,@-r15
	movua.l @r6,r0
	add r7,r6
	and r13,r0
	mov r0,r1
	mov r8,r11
	add r9,r11
	shll2 r11
	sub r3,r11
	sub r10,r11
	add r1,r2
	add r11,r2
	shll2 r11
	add r11,r2
	add r12,r2
	shld r5,r2
	dt r4
	bt/s .Lda39
	mov.l r2,@-r15
	movua.l @r6,r0
	add r7,r6
	and r13,r0
	mov r0,r2
	mov r9,r11
	add r10,r11
	shll2 r11
	sub r8,r11
	sub r1,r11
	add r2,r3
	add r11,r3
	shll2 r11
	add r11,r3
	add r12,r3
	shld r5,r3
	dt r4
	bt/s .Lda39
	mov.l r3,@-r15
	movua.l @r6,r0
	add r7,r6
	and r13,r0
	mov r0,r3
	mov r10,r11
	add r1,r11
	shll2 r11
	sub r9,r11
	sub r2,r11
	add r3,r8
	add r11,r8
	shll2 r11
	add r11,r8
	add r12,r8
	shld r5,r8
	dt r4
	bt/s .Lda39
	mov.l r8,@-r15
	movua.l @r6,r0
	add r7,r6
	and r13,r0
	mov r0,r8
	mov r1,r11
	add r2,r11
	shll2 r11
	sub r10,r11
	sub r3,r11
	add r8,r9
	add r11,r9
	shll2 r11
	add r11,r9
	add r12,r9
	shld r5,r9
	dt r4
	bt/s .Lda39
	mov.l r9,@-r15
	movua.l @r6,r0
	add r7,r6
	and r13,r0
	mov r0,r9
	mov r2,r11
	add r3,r11
	shll2 r11
	sub r1,r11
	sub r8,r11
	add r9,r10
	add r11,r10
	shll2 r11
	add r11,r10
	add r12,r10
	shld r5,r10
	dt r4
	bt/s .Lda39
	mov.l r10,@-r15
	bra .Ll40
	nop
.Lda39:
	neg r7,r7
	add r7,r6
	sts mach,r4
	movua.l @r6,r0
	add r7,r6
	shlr8 r0
	and r13,r0
	mov r0,r1
	movua.l @r6,r0
	add r7,r6
	shlr8 r0
	and r13,r0
	mov r0,r2
	movua.l @r6,r0
	add r7,r6
	shlr8 r0
	and r13,r0
	mov r0,r3
	movua.l @r6,r0
	add r7,r6
	shlr8 r0
	and r13,r0
	mov r0,r8
	movua.l @r6,r0
	add r7,r6
	shlr8 r0
	and r13,r0
	mov r0,r9
	bra .Lgo41
	nop
.Ls43:
	mov.l r11,@-r15
	bsr slow5
	mov.l r1,@-r15
	bra .Lb44
	nop
.Ls45:
	mov.l r11,@-r15
	bsr slow5
	mov.l r2,@-r15
	bra .Lb46
	nop
.Ls47:
	mov.l r11,@-r15
	bsr slow5
	mov.l r3,@-r15
	bra .Lb48
	nop
	.align 2
.Ldb42x:
	bra .Ldb42
	nop
	.align 5
.Lgo41:
.Ll55:
	movua.l @r6,r0
	add r7,r6
	shlr8 r0
	and r13,r0
	mov r0,r10
	mov r3,r11
	add r8,r11
	shll2 r11
	sub r2,r11
	sub r9,r11
	add r10,r1
	add r11,r1
	shll2 r11
	add r11,r1
	add r12,r1
	shld r5,r1
	mov.l @r15+,r11
	mov r1,r0
	or r11,r0
	tst r14,r0
	bf .Ls43
	and r13,r1
	and r13,r11
	shll8 r1
	or r11,r1
	mov.l r1,@r4
.Lb44:
	mov.l @r15,r0
	cmp/pz r0
	sts macl,r0
	bf/s .Ldb42x
	add r0,r4
	movua.l @r6,r0
	add r7,r6
	shlr8 r0
	and r13,r0
	mov r0,r1
	mov r8,r11
	add r9,r11
	shll2 r11
	sub r3,r11
	sub r10,r11
	add r1,r2
	add r11,r2
	shll2 r11
	add r11,r2
	add r12,r2
	shld r5,r2
	mov.l @r15+,r11
	mov r2,r0
	or r11,r0
	tst r14,r0
	bf .Ls45
	and r13,r2
	and r13,r11
	shll8 r2
	or r11,r2
	mov.l r2,@r4
.Lb46:
	mov.l @r15,r0
	cmp/pz r0
	sts macl,r0
	bf/s .Ldb42x
	add r0,r4
	movua.l @r6,r0
	add r7,r6
	shlr8 r0
	and r13,r0
	mov r0,r2
	mov r9,r11
	add r10,r11
	shll2 r11
	sub r8,r11
	sub r1,r11
	add r2,r3
	add r11,r3
	shll2 r11
	add r11,r3
	add r12,r3
	shld r5,r3
	mov.l @r15+,r11
	mov r3,r0
	or r11,r0
	tst r14,r0
	bf .Ls47
	and r13,r3
	and r13,r11
	shll8 r3
	or r11,r3
	mov.l r3,@r4
.Lb48:
	mov.l @r15,r0
	cmp/pz r0
	sts macl,r0
	bf/s .Ldb42x
	add r0,r4
	movua.l @r6,r0
	add r7,r6
	shlr8 r0
	and r13,r0
	mov r0,r3
	mov r10,r11
	add r1,r11
	shll2 r11
	sub r9,r11
	sub r2,r11
	add r3,r8
	add r11,r8
	shll2 r11
	add r11,r8
	add r12,r8
	shld r5,r8
	mov.l @r15+,r11
	mov r8,r0
	or r11,r0
	tst r14,r0
	bf .Ls49
	and r13,r8
	and r13,r11
	shll8 r8
	or r11,r8
	mov.l r8,@r4
.Lb50:
	mov.l @r15,r0
	cmp/pz r0
	sts macl,r0
	bf/s .Ldb42
	add r0,r4
	movua.l @r6,r0
	add r7,r6
	shlr8 r0
	and r13,r0
	mov r0,r8
	mov r1,r11
	add r2,r11
	shll2 r11
	sub r10,r11
	sub r3,r11
	add r8,r9
	add r11,r9
	shll2 r11
	add r11,r9
	add r12,r9
	shld r5,r9
	mov.l @r15+,r11
	mov r9,r0
	or r11,r0
	tst r14,r0
	bf .Ls51
	and r13,r9
	and r13,r11
	shll8 r9
	or r11,r9
	mov.l r9,@r4
.Lb52:
	mov.l @r15,r0
	cmp/pz r0
	sts macl,r0
	bf/s .Ldb42
	add r0,r4
	movua.l @r6,r0
	add r7,r6
	shlr8 r0
	and r13,r0
	mov r0,r9
	mov r2,r11
	add r3,r11
	shll2 r11
	sub r1,r11
	sub r8,r11
	add r9,r10
	add r11,r10
	shll2 r11
	add r11,r10
	add r12,r10
	shld r5,r10
	mov.l @r15+,r11
	mov r10,r0
	or r11,r0
	tst r14,r0
	bf .Ls53
	and r13,r10
	and r13,r11
	shll8 r10
	or r11,r10
	mov.l r10,@r4
.Lb54:
	mov.l @r15,r0
	cmp/pz r0
	sts macl,r0
	bf/s .Ldb42
	add r0,r4
	bra .Ll55
	nop
.Ls49:
	mov.l r11,@-r15
	bsr slow5
	mov.l r8,@-r15
	bra .Lb50
	nop
.Ls51:
	mov.l r11,@-r15
	bsr slow5
	mov.l r9,@-r15
	bra .Lb52
	nop
.Ls53:
	mov.l r11,@-r15
	bsr slow5
	mov.l r10,@-r15
	bra .Lb54
	nop
.Ldb42:
	add #4,r15
	mov.l @(4,r15),r0
	add #4,r0
	mov.l r0,@(4,r15)
	mov.l @(8,r15),r0
	add #4,r0
	mov.l r0,@(8,r15)
	mov.l @(0,r15),r0
	add #-4,r0
	tst r0,r0
	bt/s 9f
	mov.l r0,@(0,r15)
	bra .Lstrip38
	nop
9:
	add #20,r15
	lds.l @r15+,pr
	mov.l @r15+,r14
	mov.l @r15+,r13
	mov.l @r15+,r12
	mov.l @r15+,r11
	mov.l @r15+,r10
	mov.l @r15+,r9
	mov.l @r15+,r8
	rts
	nop
	.align 5
	.global mmi_fhv
	.type mmi_fhv,@function
mmi_fhv:
	mov.l r8,@-r15
	mov.l r9,@-r15
	mov.l r10,@-r15
	mov.l r11,@-r15
	mov.l r12,@-r15
	mov.l r13,@-r15
	mov.l r14,@-r15
	sts.l pr,@-r15
	mov.l @(32,r15),r2
	mov.l @(36,r15),r1
	mov.l .Lk56,r0
	add r0,r15
	mov.l r1,@(12,r15)
	mov.l r2,@(4,r15)
	sub r7,r6
	sub r7,r6
	add #-2,r6
	add #-4,r7
	sub r2,r7
	mov.l r7,@(0,r15)
	mov r1,r7
	add #5,r7
	add #-1,r1
	mul.l r1,r5
	sts macl,r0
	add r0,r4
	mov.l r4,@(8,r15)
	neg r5,r0
	lds r0,macl
	mov r15,r4
	add #32,r4
	mov.l r4,@(16,r15)
	mov #-1,r5
	mov r2,r0
	mov.l .Lk57,r13
	mov.l .Lk58,r14
	bra 1f
	nop
	.align 2
.Lk56:
	.long -704
.Lk57:
	.long 0x44004400
.Lk58:
	.long 0x00ff00ff
1:
	cmp/eq #16,r0
	bf .Ln69
	bra .Lw62
	nop
.Ln69:
	cmp/eq #8,r0
	bf .Ln70
	bra .Lw65
	nop
.Ln70:
	bra .Lw68
	nop
.Lw62:
	.align 5
.Lrow60:
	movua.l @r6,r0
	add #2,r6
	mov r0,r1
	and r14,r1
	shlr8 r0
	and r14,r0
	mov r0,r2
	movua.l @r6,r0
	add #2,r6
	mov r0,r3
	and r14,r3
	shlr8 r0
	and r14,r0
	mov r0,r11
	movua.l @r6,r0
	add #2,r6
	mov r0,r8
	and r14,r8
	shlr8 r0
	and r14,r0
	mov r0,r9
	mov r3,r12
	add r11,r12
	shll2 r12
	sub r2,r12
	sub r8,r12
	add r9,r1
	add r12,r1
	shll2 r12
	add r12,r1
	add r13,r1
	movua.l @r6,r0
	add #2,r6
	mov r0,r10
	and r14,r10
	shlr8 r0
	mov r11,r12
	add r8,r12
	shll2 r12
	sub r3,r12
	sub r9,r12
	add r10,r2
	add r12,r2
	shll2 r12
	add r12,r2
	add r13,r2
	and r14,r0
	mov r0,r11
	and r1,r5
	and r2,r5
	mov.l r1,@(0,r4)
	mov.l r2,@(4,r4)
	movua.l @r6,r0
	add #2,r6
	mov r0,r1
	and r14,r1
	shlr8 r0
	and r14,r0
	mov r0,r2
	mov r10,r12
	add r11,r12
	shll2 r12
	sub r9,r12
	sub r1,r12
	add r2,r8
	add r12,r8
	shll2 r12
	add r12,r8
	add r13,r8
	movua.l @r6,r0
	add #2,r6
	mov r0,r3
	and r14,r3
	shlr8 r0
	mov r11,r12
	add r1,r12
	shll2 r12
	sub r10,r12
	sub r2,r12
	add r3,r9
	add r12,r9
	shll2 r12
	add r12,r9
	add r13,r9
	and r14,r0
	mov r0,r11
	and r8,r5
	and r9,r5
	mov.l r8,@(8,r4)
	mov.l r9,@(12,r4)
	movua.l @r6,r0
	add #2,r6
	mov r0,r8
	and r14,r8
	shlr8 r0
	and r14,r0
	mov r0,r9
	mov r3,r12
	add r11,r12
	shll2 r12
	sub r2,r12
	sub r8,r12
	add r9,r1
	add r12,r1
	shll2 r12
	add r12,r1
	add r13,r1
	movua.l @r6,r0
	add #2,r6
	mov r0,r10
	and r14,r10
	shlr8 r0
	mov r11,r12
	add r8,r12
	shll2 r12
	sub r3,r12
	sub r9,r12
	add r10,r2
	add r12,r2
	shll2 r12
	add r12,r2
	add r13,r2
	and r14,r0
	mov r0,r11
	and r1,r5
	and r2,r5
	mov.l r1,@(16,r4)
	mov.l r2,@(20,r4)
	movua.l @r6,r0
	add #2,r6
	mov r0,r1
	and r14,r1
	shlr8 r0
	and r14,r0
	mov r0,r2
	mov r10,r12
	add r11,r12
	shll2 r12
	sub r9,r12
	sub r1,r12
	add r2,r8
	add r12,r8
	shll2 r12
	add r12,r8
	add r13,r8
	movua.l @r6,r0
	add #2,r6
	mov r0,r3
	and r14,r3
	shlr8 r0
	mov r11,r12
	add r1,r12
	shll2 r12
	sub r10,r12
	sub r2,r12
	add r3,r9
	add r12,r9
	shll2 r12
	add r12,r9
	add r13,r9
	and r14,r0
	mov r0,r11
	and r8,r5
	and r9,r5
	mov.l r8,@(24,r4)
	mov.l r9,@(28,r4)
	add #32,r4
	mov.l @(0,r15),r0
	dt r7
	bt/s .Lend61
	add r0,r6
	bra .Lrow60
	nop
.Lend61:
	bra .Lfin59
	nop
.Lw65:
	.align 5
.Lrow63:
	movua.l @r6,r0
	add #2,r6
	mov r0,r1
	and r14,r1
	shlr8 r0
	and r14,r0
	mov r0,r2
	movua.l @r6,r0
	add #2,r6
	mov r0,r3
	and r14,r3
	shlr8 r0
	and r14,r0
	mov r0,r11
	movua.l @r6,r0
	add #2,r6
	mov r0,r8
	and r14,r8
	shlr8 r0
	and r14,r0
	mov r0,r9
	mov r3,r12
	add r11,r12
	shll2 r12
	sub r2,r12
	sub r8,r12
	add r9,r1
	add r12,r1
	shll2 r12
	add r12,r1
	add r13,r1
	movua.l @r6,r0
	add #2,r6
	mov r0,r10
	and r14,r10
	shlr8 r0
	mov r11,r12
	add r8,r12
	shll2 r12
	sub r3,r12
	sub r9,r12
	add r10,r2
	add r12,r2
	shll2 r12
	add r12,r2
	add r13,r2
	and r14,r0
	mov r0,r11
	and r1,r5
	and r2,r5
	mov.l r1,@(0,r4)
	mov.l r2,@(4,r4)
	movua.l @r6,r0
	add #2,r6
	mov r0,r1
	and r14,r1
	shlr8 r0
	and r14,r0
	mov r0,r2
	mov r10,r12
	add r11,r12
	shll2 r12
	sub r9,r12
	sub r1,r12
	add r2,r8
	add r12,r8
	shll2 r12
	add r12,r8
	add r13,r8
	movua.l @r6,r0
	add #2,r6
	mov r0,r3
	and r14,r3
	shlr8 r0
	mov r11,r12
	add r1,r12
	shll2 r12
	sub r10,r12
	sub r2,r12
	add r3,r9
	add r12,r9
	shll2 r12
	add r12,r9
	add r13,r9
	and r14,r0
	mov r0,r11
	and r8,r5
	and r9,r5
	mov.l r8,@(8,r4)
	mov.l r9,@(12,r4)
	add #32,r4
	mov.l @(0,r15),r0
	dt r7
	bt/s .Lend64
	add r0,r6
	bra .Lrow63
	nop
.Lend64:
	bra .Lfin59
	nop
.Lw68:
	.align 5
.Lrow66:
	movua.l @r6,r0
	add #2,r6
	mov r0,r1
	and r14,r1
	shlr8 r0
	and r14,r0
	mov r0,r2
	movua.l @r6,r0
	add #2,r6
	mov r0,r3
	and r14,r3
	shlr8 r0
	and r14,r0
	mov r0,r11
	movua.l @r6,r0
	add #2,r6
	mov r0,r8
	and r14,r8
	shlr8 r0
	and r14,r0
	mov r0,r9
	mov r3,r12
	add r11,r12
	shll2 r12
	sub r2,r12
	sub r8,r12
	add r9,r1
	add r12,r1
	shll2 r12
	add r12,r1
	add r13,r1
	movua.l @r6,r0
	add #2,r6
	mov r0,r10
	and r14,r10
	shlr8 r0
	mov r11,r12
	add r8,r12
	shll2 r12
	sub r3,r12
	sub r9,r12
	add r10,r2
	add r12,r2
	shll2 r12
	add r12,r2
	add r13,r2
	and r14,r0
	mov r0,r11
	and r1,r5
	and r2,r5
	mov.l r1,@(0,r4)
	mov.l r2,@(4,r4)
	add #32,r4
	mov.l @(0,r15),r0
	dt r7
	bt/s .Lend67
	add r0,r6
	bra .Lrow66
	nop
.Lend67:
	bra .Lfin59
	nop
.Lfin59:
	mov.l .Lk71,r0
	and r0,r5
	cmp/eq r0,r5
	bt 2f
	mov.l .Lk72,r0
	add r0,r15
	mov #1,r0
	lds.l @r15+,pr
	mov.l @r15+,r14
	mov.l @r15+,r13
	mov.l @r15+,r12
	mov.l @r15+,r11
	mov.l @r15+,r10
	mov.l @r15+,r9
	mov.l @r15+,r8
	rts
	nop
	.align 2
.Lk71:
	.long 0x40004000
.Lk72:
	.long 704
2:
	mov.l .Lk73,r12
	mov.l .Lk74,r13
	mov.l .Lk75,r14
	bra .Lstrip76
	nop
	.align 2
.Lk73:
	.long 0x68006800
.Lk74:
	.long 0x58985898
.Lk75:
	.long 0x3fff3fff
	.align 5
.Lstrip76:
	mov.l @(8,r15),r0
	lds r0,fpul
	mov.l @(16,r15),r6
	mov.l @(12,r15),r4
	mov.l .Lk77,r7
	mov #-6,r5
	mov #-1,r0
	mov.l r0,@-r15
	bra 3f
	nop
	.align 2
.Lk77:
	.long 0x5b795b7a
3:
	mov.l @r6,r1
	add #32,r6
	mov.l @r6,r2
	add #32,r6
	mov.l @r6,r3
	add #32,r6
	mov.l @r6,r8
	add #32,r6
	mov.l @r6,r9
	add #32,r6
.Ll79:
	mov.l @r6,r10
	add #32,r6
	add r10,r1
	mov r3,r11
	add r8,r11
	mov r2,r0
	add r9,r0
	sub r0,r1
	add r12,r1
	shlr2 r1
	and r14,r1
	sub r0,r1
	add r11,r1
	add r13,r1
	shlr2 r1
	and r14,r1
	add r11,r1
	add r7,r1
	shld r5,r1
	dt r4
	bt/s .Lda78
	mov.l r1,@-r15
	mov.l @r6,r1
	add #32,r6
	add r1,r2
	mov r8,r11
	add r9,r11
	mov r3,r0
	add r10,r0
	sub r0,r2
	add r12,r2
	shlr2 r2
	and r14,r2
	sub r0,r2
	add r11,r2
	add r13,r2
	shlr2 r2
	and r14,r2
	add r11,r2
	add r7,r2
	shld r5,r2
	dt r4
	bt/s .Lda78
	mov.l r2,@-r15
	mov.l @r6,r2
	add #32,r6
	add r2,r3
	mov r9,r11
	add r10,r11
	mov r8,r0
	add r1,r0
	sub r0,r3
	add r12,r3
	shlr2 r3
	and r14,r3
	sub r0,r3
	add r11,r3
	add r13,r3
	shlr2 r3
	and r14,r3
	add r11,r3
	add r7,r3
	shld r5,r3
	dt r4
	bt/s .Lda78
	mov.l r3,@-r15
	mov.l @r6,r3
	add #32,r6
	add r3,r8
	mov r10,r11
	add r1,r11
	mov r9,r0
	add r2,r0
	sub r0,r8
	add r12,r8
	shlr2 r8
	and r14,r8
	sub r0,r8
	add r11,r8
	add r13,r8
	shlr2 r8
	and r14,r8
	add r11,r8
	add r7,r8
	shld r5,r8
	dt r4
	bt/s .Lda78
	mov.l r8,@-r15
	mov.l @r6,r8
	add #32,r6
	add r8,r9
	mov r1,r11
	add r2,r11
	mov r10,r0
	add r3,r0
	sub r0,r9
	add r12,r9
	shlr2 r9
	and r14,r9
	sub r0,r9
	add r11,r9
	add r13,r9
	shlr2 r9
	and r14,r9
	add r11,r9
	add r7,r9
	shld r5,r9
	dt r4
	bt/s .Lda78
	mov.l r9,@-r15
	mov.l @r6,r9
	add #32,r6
	add r9,r10
	mov r2,r11
	add r3,r11
	mov r1,r0
	add r8,r0
	sub r0,r10
	add r12,r10
	shlr2 r10
	and r14,r10
	sub r0,r10
	add r11,r10
	add r13,r10
	shlr2 r10
	and r14,r10
	add r11,r10
	add r7,r10
	shld r5,r10
	dt r4
	bt/s .Lda78
	mov.l r10,@-r15
	bra .Ll79
	nop
.Lda78:
	lds r7,mach
	mov.l .Lk80,r7
	mov.l .Lk81,r5
	sts fpul,r4
	add #-28,r6
	mov.l @r6,r1
	add #-32,r6
	mov.l @r6,r2
	add #-32,r6
	mov.l @r6,r3
	add #-32,r6
	mov.l @r6,r8
	add #-32,r6
	mov.l @r6,r9
	add #-32,r6
	bra .Lgo82
	nop
	.align 2
.Lk80:
	.long 0x00ff00ff
.Lk81:
	.long 0x03000300
.Ls84:
	mov.l r11,@-r15
	bsr slow6
	mov.l r1,@-r15
	bra .Lb85
	nop
.Ls86:
	mov.l r11,@-r15
	bsr slow6
	mov.l r2,@-r15
	bra .Lb87
	nop
.Ls88:
	mov.l r11,@-r15
	bsr slow6
	mov.l r3,@-r15
	bra .Lb89
	nop
.Ldb83x:
	bra .Ldb83
	nop
	.align 5
.Lgo82:
.Ll96:
	mov.l @r6,r10
	add #-32,r6
	add r10,r1
	mov r3,r11
	add r8,r11
	mov r2,r0
	add r9,r0
	sub r0,r1
	add r12,r1
	shlr2 r1
	and r14,r1
	sub r0,r1
	add r11,r1
	add r13,r1
	shlr2 r1
	and r14,r1
	add r11,r1
	sts mach,r0
	add r0,r1
	shlr2 r1
	shlr2 r1
	shlr2 r1
	mov.l @r15+,r11
	mov r1,r0
	or r11,r0
	tst r5,r0
	bf .Ls84
	and r7,r1
	and r7,r11
	shll8 r1
	or r11,r1
	mov.l r1,@r4
.Lb85:
	mov.l @r15,r0
	cmp/pz r0
	sts macl,r0
	bf/s .Ldb83x
	add r0,r4
	mov.l @r6,r1
	add #-32,r6
	add r1,r2
	mov r8,r11
	add r9,r11
	mov r3,r0
	add r10,r0
	sub r0,r2
	add r12,r2
	shlr2 r2
	and r14,r2
	sub r0,r2
	add r11,r2
	add r13,r2
	shlr2 r2
	and r14,r2
	add r11,r2
	sts mach,r0
	add r0,r2
	shlr2 r2
	shlr2 r2
	shlr2 r2
	mov.l @r15+,r11
	mov r2,r0
	or r11,r0
	tst r5,r0
	bf .Ls86
	and r7,r2
	and r7,r11
	shll8 r2
	or r11,r2
	mov.l r2,@r4
.Lb87:
	mov.l @r15,r0
	cmp/pz r0
	sts macl,r0
	bf/s .Ldb83x
	add r0,r4
	mov.l @r6,r2
	add #-32,r6
	add r2,r3
	mov r9,r11
	add r10,r11
	mov r8,r0
	add r1,r0
	sub r0,r3
	add r12,r3
	shlr2 r3
	and r14,r3
	sub r0,r3
	add r11,r3
	add r13,r3
	shlr2 r3
	and r14,r3
	add r11,r3
	sts mach,r0
	add r0,r3
	shlr2 r3
	shlr2 r3
	shlr2 r3
	mov.l @r15+,r11
	mov r3,r0
	or r11,r0
	tst r5,r0
	bf .Ls88
	and r7,r3
	and r7,r11
	shll8 r3
	or r11,r3
	mov.l r3,@r4
.Lb89:
	mov.l @r15,r0
	cmp/pz r0
	sts macl,r0
	bf/s .Ldb83x
	add r0,r4
	mov.l @r6,r3
	add #-32,r6
	add r3,r8
	mov r10,r11
	add r1,r11
	mov r9,r0
	add r2,r0
	sub r0,r8
	add r12,r8
	shlr2 r8
	and r14,r8
	sub r0,r8
	add r11,r8
	add r13,r8
	shlr2 r8
	and r14,r8
	add r11,r8
	sts mach,r0
	add r0,r8
	shlr2 r8
	shlr2 r8
	shlr2 r8
	mov.l @r15+,r11
	mov r8,r0
	or r11,r0
	tst r5,r0
	bf .Ls90
	and r7,r8
	and r7,r11
	shll8 r8
	or r11,r8
	mov.l r8,@r4
.Lb91:
	mov.l @r15,r0
	cmp/pz r0
	sts macl,r0
	bf/s .Ldb83
	add r0,r4
	mov.l @r6,r8
	add #-32,r6
	add r8,r9
	mov r1,r11
	add r2,r11
	mov r10,r0
	add r3,r0
	sub r0,r9
	add r12,r9
	shlr2 r9
	and r14,r9
	sub r0,r9
	add r11,r9
	add r13,r9
	shlr2 r9
	and r14,r9
	add r11,r9
	sts mach,r0
	add r0,r9
	shlr2 r9
	shlr2 r9
	shlr2 r9
	mov.l @r15+,r11
	mov r9,r0
	or r11,r0
	tst r5,r0
	bf .Ls92
	and r7,r9
	and r7,r11
	shll8 r9
	or r11,r9
	mov.l r9,@r4
.Lb93:
	mov.l @r15,r0
	cmp/pz r0
	sts macl,r0
	bf/s .Ldb83
	add r0,r4
	mov.l @r6,r9
	add #-32,r6
	add r9,r10
	mov r2,r11
	add r3,r11
	mov r1,r0
	add r8,r0
	sub r0,r10
	add r12,r10
	shlr2 r10
	and r14,r10
	sub r0,r10
	add r11,r10
	add r13,r10
	shlr2 r10
	and r14,r10
	add r11,r10
	sts mach,r0
	add r0,r10
	shlr2 r10
	shlr2 r10
	shlr2 r10
	mov.l @r15+,r11
	mov r10,r0
	or r11,r0
	tst r5,r0
	bf .Ls94
	and r7,r10
	and r7,r11
	shll8 r10
	or r11,r10
	mov.l r10,@r4
.Lb95:
	mov.l @r15,r0
	cmp/pz r0
	sts macl,r0
	bf/s .Ldb83
	add r0,r4
	bra .Ll96
	nop
.Ls90:
	mov.l r11,@-r15
	bsr slow6
	mov.l r8,@-r15
	bra .Lb91
	nop
.Ls92:
	mov.l r11,@-r15
	bsr slow6
	mov.l r9,@-r15
	bra .Lb93
	nop
.Ls94:
	mov.l r11,@-r15
	bsr slow6
	mov.l r10,@-r15
	bra .Lb95
	nop
.Ldb83:
	add #4,r15
	mov.l @(8,r15),r0
	add #4,r0
	mov.l r0,@(8,r15)
	mov.l @(16,r15),r0
	add #8,r0
	mov.l r0,@(16,r15)
	mov.l @(4,r15),r0
	add #-4,r0
	tst r0,r0
	bt/s 9f
	mov.l r0,@(4,r15)
	bra .Lstrip76
	nop
9:
	mov.l .Lk97,r0
	add r0,r15
	mov #0,r0
	lds.l @r15+,pr
	mov.l @r15+,r14
	mov.l @r15+,r13
	mov.l @r15+,r12
	mov.l @r15+,r11
	mov.l @r15+,r10
	mov.l @r15+,r9
	mov.l @r15+,r8
	rts
	nop
	.align 2
.Lk97:
	.long 704
	.align 5
slow6:
	mov.l r1,@-r15
	mov.l r2,@-r15
	mov.l r3,@-r15
	mov.l .Lk98,r2
	mov.l @(16,r15),r1
	mov.l .Lk99,r0
	add r0,r1
	mov.l .Lk100,r0
	and r0,r1
	extu.w r1,r0
	mov.b @(r0,r2),r3
	mov r3,r0
	mov.b r0,@(0,r4)
	shlr16 r1
	mov r1,r0
	mov.b @(r0,r2),r3
	mov r3,r0
	mov.b r0,@(2,r4)
	mov.l @(12,r15),r1
	mov.l .Lk101,r0
	add r0,r1
	mov.l .Lk102,r0
	and r0,r1
	extu.w r1,r0
	mov.b @(r0,r2),r3
	mov r3,r0
	mov.b r0,@(1,r4)
	shlr16 r1
	mov r1,r0
	mov.b @(r0,r2),r3
	mov r3,r0
	mov.b r0,@(3,r4)
	mov.l @r15+,r3
	mov.l @r15+,r2
	mov.l @r15+,r1
	rts
	add #8,r15
	.align 2
.Lk98:
	.long mmi_h264_cliptab+4352-160
.Lk99:
	.long 0x00a000a0
.Lk100:
	.long 0x03ff03ff
.Lk101:
	.long 0x00a000a0
.Lk102:
	.long 0x03ff03ff
	.section .rodata
	.align 2
.Llpsn:
	.byte 6,5,4,4,3,3,3,3,2,2,2,2,2,2,2,2,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1
	.text
	.align 5
	.global h264_bin
	.type h264_bin,@function
h264_bin:
	mov.w @r5,r3
	mov.l @(24,r4),r2
	mov.l @r4,r1
	add r3,r2
	mov r1,r0
	mov #-6,r6
	shld r6,r0
	and #3,r0
	mov.b @(r0,r2),r0
	mov.l @(8,r4),r6
	extu.b r0,r0
	sub r0,r1
	mov r1,r7
	shld r6,r7
	mov.l @(4,r4),r3
	cmp/hi r3,r7
	bf .Lblps
	mov.w @(4,r2),r0
	mov.w .Lbk255,r7
	cmp/hi r7,r1
	bf/s .Lbren
	mov.w r0,@r5
	mov.l r1,@r4
.Lbret:
	shlr2 r0
	shlr r0
	rts
	and #1,r0
.Lbren:
	add r1,r1
	add #-1,r6
	mov.l r1,@r4
	cmp/pz r6
	bt/s .Lbret
	mov.l r6,@(8,r4)
.Lbfill:
	add #16,r6
	mov.l @(12,r4),r2
	shll16 r3
	mov.l r6,@(8,r4)
	mov.b @r2+,r1
	extu.b r1,r1
	shll8 r1
	or r1,r3
	mov.b @r2+,r1
	extu.b r1,r1
	or r1,r3
	mov.l r2,@(12,r4)
	bra .Lbret
	mov.l r3,@(4,r4)
.Lblps:
	sub r7,r3
	mov r0,r1
	shlr2 r0
	shlr r0
	mov.l .Lk103,r7
	mov.b @(r0,r7),r7
	mov.w @(6,r2),r0
	mov.w @r5,r2
	shld r7,r1
	mov.w r0,@r5
	sub r7,r6
	mov.l r1,@r4
	mov.l r3,@(4,r4)
	mov.l r6,@(8,r4)
	mov r2,r0
	xor #8,r0
	cmp/pz r6
	bt .Lbret
	bra .Lbfill
	nop
	.align 1
.Lbk255:
	.word 255
	.align 2
.Lk103:
	.long .Llpsn
.Lrefill:
	mov.l @(0,r11),r2
	shll16 r5
	mov.l @(12,r2),r2
	add #16,r6
	mov.b @r2+,r3
	extu.b r3,r3
	shll8 r3
	or r3,r5
	mov.b @r2+,r3
	extu.b r3,r3
	or r3,r5
	mov.l @(0,r11),r3
	rts
	mov.l r2,@(12,r3)
	.align 5
	.global h264_resid
	.type h264_resid,@function
h264_resid:
	tst r7,r7
	bt .Lr4body
	mov.w @r7,r3
	mov.l @(24,r4),r2
	mov.l @r4,r1
	add r3,r2
	mov r1,r0
	mov #-6,r3
	shld r3,r0
	and #3,r0
	mov.b @(r0,r2),r0
	mov.l @(8,r4),r3
	extu.b r0,r0
	sub r0,r1
	mov r1,r0
	shld r3,r0
	mov.l @(4,r4),r3
	cmp/hi r3,r0
	bf .Lr4lps
	mov.w @(4,r2),r0
	mov.w .Lrk255,r3
	cmp/hi r3,r1
	bf/s .Lr4ren
	mov.w r0,@r7
	tst #8,r0
	mov.l r1,@r4
	bf .Lr4body
	rts
	mov #0,r0
.Lr4ren:
	add r1,r1
	mov.l @(8,r4),r3
	mov.l r1,@r4
	add #-1,r3
	cmp/pz r3
	bt/s 1f
	mov.l r3,@(8,r4)
	add #16,r3
	mov.l @(12,r4),r2
	mov.l r3,@(8,r4)
	mov.l @(4,r4),r3
	shll16 r3
	mov.b @r2+,r1
	extu.b r1,r1
	shll8 r1
	or r1,r3
	mov.b @r2+,r1
	extu.b r1,r1
	or r1,r3
	mov.l r2,@(12,r4)
	mov.l r3,@(4,r4)
1:
	tst #8,r0
	bf .Lr4body
	rts
	mov #0,r0
.Lr4lps:
	sub r0,r3
	mov.l @r4,r0
	mov.l r3,@(4,r4)
	sub r1,r0
	mov r0,r1
	shlr2 r0
	shlr r0
	mov.l .Lk104,r3
	mov.b @(r0,r3),r3
	mov.w @(6,r2),r0
	mov.w @r7,r2
	shld r3,r1
	mov.w r0,@r7
	mov.l @(8,r4),r0
	mov.l r1,@r4
	sub r3,r0
	cmp/pz r0
	bt/s 2f
	mov.l r0,@(8,r4)
	add #16,r0
	mov.l @(12,r4),r1
	mov.l r0,@(8,r4)
	mov.l @(4,r4),r3
	shll16 r3
	mov.b @r1+,r0
	extu.b r0,r0
	shll8 r0
	or r0,r3
	mov.b @r1+,r0
	extu.b r0,r0
	or r0,r3
	mov.l r1,@(12,r4)
	mov.l r3,@(4,r4)
2:
	mov r2,r0
	tst #8,r0
	bt .Lr4body
	rts
	mov #0,r0
	.align 1
.Lrk255:
	.word 255
	.align 2
.Lk104:
	.long .Llpsn
.Lr4body:
	mov.l r8,@-r15
	mov.l r9,@-r15
	mov.l r10,@-r15
	mov.l r11,@-r15
	mov.l r12,@-r15
	mov.l r13,@-r15
	mov.l r14,@-r15
	sts.l pr,@-r15
	add #-32,r15
	mov r15,r11
	mov.l r4,@(0,r11)
	mov.l r6,@(4,r11)
	mov.l r5,@(20,r11)
	mov.l @(24,r4),r8
	mov #-6,r9
	mov #-1,r10
	add #-4,r8
	extu.b r10,r10
	mov.l @(4,r4),r5
	mov.l @(8,r4),r6
	mov.l @r4,r4
	mov.l @(20,r11),r1
	mov.l @r1,r7
	mov.l @(16,r1),r12
	mov.l @(4,r1),r13
	mov.l @(12,r1),r0
	add r7,r12
	mov.l r7,@(24,r11)
	mov r7,r2
	add #-2,r12
	add r2,r2
	sub r2,r0
	mov.l r0,@(8,r11)
.Lr4top:
	mov.w @r7,r1
	mov r4,r0
	shld r9,r0
	add r8,r1
	mov.b @(r0,r1),r2
	extu.b r2,r2
	sub r2,r4
	mov r4,r3
	shld r6,r3
	cmp/hi r5,r3
	bf/s .Ld105l
	mov.w @(8,r1),r0
	mov.w r0,@r7
	cmp/hi r10,r4
	bf .Ld105r
.Ld105b:
	tst #8,r0
	bf .Lr4one
.Ld105c:
.Lr4next:
	cmp/eq r7,r12
	bf/s .Lr4top
	add #2,r7
	bra .Lr4lev
	mov.l r7,@-r15
.Ld105r:
	add r4,r4
	add #-1,r6
	cmp/pz r6
	bt .Ld105b
	bsr .Lrefill
	nop
	bra .Ld105b
	nop
.Ld105l:
	sub r3,r5
	mov r2,r3
	shlr2 r3
	shlr r3
	mov.l .Lk106,r0
	mov.b @(r0,r3),r3
	mov.w @(10,r1),r0
	mov.w @r7,r1
	shld r3,r2
	mov.w r0,@r7
	sub r3,r6
	cmp/pz r6
	bt/s 1f
	mov r2,r4
	bsr .Lrefill
	nop
1:
	mov r1,r0
	tst #8,r0
	bf 2f
	bra .Lr4one
	nop
2:
	bra .Ld105c
	nop
	.align 2
.Lk106:
	.long .Llpsn
.Lr4one:
	mov.l r7,@-r15
	mov r7,r14
	add r13,r14
	mov.w @r14,r1
	mov r4,r0
	shld r9,r0
	add r8,r1
	mov.b @(r0,r1),r2
	extu.b r2,r2
	sub r2,r4
	mov r4,r3
	shld r6,r3
	cmp/hi r5,r3
	bf/s .Ld107l
	mov.w @(8,r1),r0
	mov.w r0,@r14
	cmp/hi r10,r4
	bf .Ld107r
.Ld107b:
	tst #8,r0
	bt .Lr4next
.Ld107c:
	bra .Lr4lev
	nop
.Ld107r:
	add r4,r4
	add #-1,r6
	cmp/pz r6
	bt .Ld107b
	bsr .Lrefill
	nop
	bra .Ld107b
	nop
.Ld107l:
	sub r3,r5
	mov r2,r3
	shlr2 r3
	shlr r3
	mov.l .Lk108,r0
	mov.b @(r0,r3),r3
	mov.w @(10,r1),r0
	mov.w @r14,r1
	shld r3,r2
	mov.w r0,@r14
	sub r3,r6
	cmp/pz r6
	bt/s 1f
	mov r2,r4
	bsr .Lrefill
	nop
1:
	mov r1,r0
	tst #8,r0
	bf 2f
	bra .Ld107c
	nop
2:
	bra .Lr4next
	nop
	.align 2
.Lk108:
	.long .Llpsn
.Lr4lev:
	mov.l @r15,r0
	mov.l @(24,r11),r1
	cmp/eq r0,r1
	mov.l @(20,r11),r0
	movt r2
	mov.l @(8,r0),r12
	mov.l r2,@(16,r11)
	mov r12,r13
	add #10,r13
	add #2,r12
	mov r12,r0
	add #6,r0
	mov.l r0,@(12,r11)
	mov.l @(0,r11),r0
	mov.l @(20,r0),r14
.Lr4coef:
	mov.w @r12,r1
	mov r4,r0
	shld r9,r0
	add r8,r1
	mov.b @(r0,r1),r2
	extu.b r2,r2
	sub r2,r4
	mov r4,r3
	shld r6,r3
	cmp/hi r5,r3
	bf/s .Ld109l
	mov.w @(8,r1),r0
	mov.w r0,@r12
	cmp/hi r10,r4
	bf .Ld109r
.Ld109b:
	tst #8,r0
	bf .Lr4gt1
.Ld109c:
	mov.l @(12,r11),r0
	cmp/eq r0,r12
	bt/s .Lr4sign
	mov #1,r7
	add #2,r12
.Lr4sign:
	add #-1,r6
	cmp/pz r6
	bf .Lr4sfill
.Lr4sback:
	mov r4,r3
	shld r6,r3
	cmp/hs r3,r5
	bf .Lr4store
	sub r3,r5
	neg r7,r7
.Lr4store:
	mov.l @r15+,r0
	mov.l @(8,r11),r1
	add r0,r0
	mov.l @(r0,r1),r2
	mov.l @(4,r11),r1
	swap.w r2,r0
	extu.w r0,r0
	mul.l r0,r7
	extu.w r2,r2
	add r1,r2
	sts macl,r0
	shll16 r0
	or r2,r0
	mov.l r0,@r14
	cmp/eq r15,r11
	bf/s .Lr4coef
	add #4,r14
	mov.l @(16,r11),r0
	neg r0,r0
	add #2,r0
	mov.l @(0,r11),r1
	mov.l r4,@r1
	mov.l r5,@(4,r1)
	mov.l r6,@(8,r1)
	mov.l r14,@(20,r1)
	add #32,r15
	lds.l @r15+,pr
	mov.l @r15+,r14
	mov.l @r15+,r13
	mov.l @r15+,r12
	mov.l @r15+,r11
	mov.l @r15+,r10
	mov.l @r15+,r9
	rts
	mov.l @r15+,r8
.Lr4sfill:
	bsr .Lrefill
	nop
	bra .Lr4sback
	nop
.Ld109r:
	add r4,r4
	add #-1,r6
	cmp/pz r6
	bt .Ld109b
	bsr .Lrefill
	nop
	bra .Ld109b
	nop
.Ld109l:
	sub r3,r5
	mov r2,r3
	shlr2 r3
	shlr r3
	mov.l .Lk110,r0
	mov.b @(r0,r3),r3
	mov.w @(10,r1),r0
	mov.w @r12,r1
	shld r3,r2
	mov.w r0,@r12
	sub r3,r6
	cmp/pz r6
	bt/s 1f
	mov r2,r4
	bsr .Lrefill
	nop
1:
	mov r1,r0
	tst #8,r0
	bf 2f
	bra .Lr4gt1
	nop
2:
	bra .Ld109c
	nop
	.align 2
.Lk110:
	.long .Llpsn
.Lr4gt1:
	mov #2,r7
.Lr4c2top:
	mov.w @r13,r1
	mov r4,r0
	shld r9,r0
	add r8,r1
	mov.b @(r0,r1),r2
	extu.b r2,r2
	sub r2,r4
	mov r4,r3
	shld r6,r3
	cmp/hi r5,r3
	bf/s .Ld111l
	mov.w @(8,r1),r0
	mov.w r0,@r13
	cmp/hi r10,r4
	bf .Ld111r
.Ld111b:
	tst #8,r0
	bt .Lr4c2done
.Ld111c:
	add #1,r7
	mov r7,r0
	cmp/eq #15,r0
	bf .Lr4c2top
	mov #0,r1
3:
	add #-1,r6
	cmp/pz r6
	bt 4f
	bsr .Lrefill
	nop
4:
	mov r4,r3
	shld r6,r3
	cmp/hs r3,r5
	bf 5f
	sub r3,r5
	mov r1,r0
	cmp/eq #20,r0
	bt 5f
	bra 3b
	add #1,r1
5:
	mov #1,r7
6:
	tst r1,r1
	bt 8f
	add #-1,r1
	add #-1,r6
	cmp/pz r6
	bt 7f
	bsr .Lrefill
	nop
7:
	mov r4,r3
	shld r6,r3
	cmp/hs r3,r5
	bf/s 6b
	add r7,r7
	sub r3,r5
	bra 6b
	add #1,r7
8:
	add #14,r7
.Lr4c2done:
	mov.l @(20,r11),r0
	mov.l @(8,r0),r12
	mov.l @(20,r0),r0
	mov.l r12,@(12,r11)
	add r12,r0
	cmp/eq r0,r13
	bt 9f
	add #2,r13
9:
	bra .Lr4sign
	nop
.Ld111r:
	add r4,r4
	add #-1,r6
	cmp/pz r6
	bt .Ld111b
	bsr .Lrefill
	nop
	bra .Ld111b
	nop
.Ld111l:
	sub r3,r5
	mov r2,r3
	shlr2 r3
	shlr r3
	mov.l .Lk112,r0
	mov.b @(r0,r3),r3
	mov.w @(10,r1),r0
	mov.w @r13,r1
	shld r3,r2
	mov.w r0,@r13
	sub r3,r6
	cmp/pz r6
	bt/s 1f
	mov r2,r4
	bsr .Lrefill
	nop
1:
	mov r1,r0
	tst #8,r0
	bf 2f
	bra .Ld111c
	nop
2:
	bra .Lr4c2done
	nop
	.align 2
.Lk112:
	.long .Llpsn
	.align 5
	.global h264_resid8
	.type h264_resid8,@function
h264_resid8:
	mov.l r8,@-r15
	mov.l r9,@-r15
	mov.l r10,@-r15
	mov.l r11,@-r15
	mov.l r12,@-r15
	mov.l r13,@-r15
	mov.l r14,@-r15
	sts.l pr,@-r15
	add #-32,r15
	mov r15,r11
	mov.l r4,@(0,r11)
	mov.l r6,@(4,r11)
	mov.l r5,@(20,r11)
	mov.l @(24,r4),r8
	mov #-6,r9
	mov #-1,r10
	add #-4,r8
	extu.b r10,r10
	mov.l @(4,r4),r5
	mov.l @(8,r4),r6
	mov.l @r4,r4
	mov.l @(20,r11),r1
	mov.l @(16,r1),r7
	mov.l @r1,r0
	mov.l r0,@(24,r11)
	mov.l @(4,r1),r0
	mov.l r0,@(28,r11)
	mov.l @(12,r1),r0
	mov r7,r12
	add #63,r12
	mov r7,r2
	add #1,r2
	shll2 r2
	sub r2,r0
	mov.l r0,@(8,r11)
.Lr8top:
	mov.b @r7+,r0
	mov.l @(24,r11),r14
	add r0,r14
	mov.w @r14,r1
	mov r4,r0
	shld r9,r0
	add r8,r1
	mov.b @(r0,r1),r2
	extu.b r2,r2
	sub r2,r4
	mov r4,r3
	shld r6,r3
	cmp/hi r5,r3
	bf/s .Ld113l
	mov.w @(8,r1),r0
	mov.w r0,@r14
	cmp/hi r10,r4
	bf .Ld113r
.Ld113b:
	tst #8,r0
	bf .Lr8one
.Ld113c:
.Lr8next:
	cmp/eq r7,r12
	bf .Lr8top
	add #1,r7
	bra .Lr8lev
	mov.l r7,@-r15
.Ld113r:
	add r4,r4
	add #-1,r6
	cmp/pz r6
	bt .Ld113b
	bsr .Lrefill
	nop
	bra .Ld113b
	nop
.Ld113l:
	sub r3,r5
	mov r2,r3
	shlr2 r3
	shlr r3
	mov.l .Lk114,r0
	mov.b @(r0,r3),r3
	mov.w @(10,r1),r0
	mov.w @r14,r1
	shld r3,r2
	mov.w r0,@r14
	sub r3,r6
	cmp/pz r6
	bt/s 1f
	mov r2,r4
	bsr .Lrefill
	nop
1:
	mov r1,r0
	tst #8,r0
	bf 2f
	bra .Lr8one
	nop
2:
	bra .Ld113c
	nop
	.align 2
.Lk114:
	.long .Llpsn
.Lr8one:
	mov.l r7,@-r15
	mov #63,r0
	mov.b @(r0,r7),r0
	mov.l @(28,r11),r14
	add r0,r14
	mov.w @r14,r1
	mov r4,r0
	shld r9,r0
	add r8,r1
	mov.b @(r0,r1),r2
	extu.b r2,r2
	sub r2,r4
	mov r4,r3
	shld r6,r3
	cmp/hi r5,r3
	bf/s .Ld115l
	mov.w @(8,r1),r0
	mov.w r0,@r14
	cmp/hi r10,r4
	bf .Ld115r
.Ld115b:
	tst #8,r0
	bt .Lr8next
.Ld115c:
	bra .Lr8lev
	nop
.Ld115r:
	add r4,r4
	add #-1,r6
	cmp/pz r6
	bt .Ld115b
	bsr .Lrefill
	nop
	bra .Ld115b
	nop
.Ld115l:
	sub r3,r5
	mov r2,r3
	shlr2 r3
	shlr r3
	mov.l .Lk116,r0
	mov.b @(r0,r3),r3
	mov.w @(10,r1),r0
	mov.w @r14,r1
	shld r3,r2
	mov.w r0,@r14
	sub r3,r6
	cmp/pz r6
	bt/s 1f
	mov r2,r4
	bsr .Lrefill
	nop
1:
	mov r1,r0
	tst #8,r0
	bf 2f
	bra .Ld115c
	nop
2:
	bra .Lr8next
	nop
	.align 2
.Lk116:
	.long .Llpsn
.Lr8lev:
	mov.l @r15,r0
	mov r12,r1
	add #-62,r1
	cmp/eq r0,r1
	mov.l @(20,r11),r0
	movt r2
	mov.l @(8,r0),r12
	mov.l r2,@(16,r11)
	mov r12,r13
	add #10,r13
	add #2,r12
	mov r12,r0
	add #6,r0
	mov.l r0,@(12,r11)
	mov.l @(0,r11),r0
	mov.l @(20,r0),r14
.Lr8coef:
	mov.w @r12,r1
	mov r4,r0
	shld r9,r0
	add r8,r1
	mov.b @(r0,r1),r2
	extu.b r2,r2
	sub r2,r4
	mov r4,r3
	shld r6,r3
	cmp/hi r5,r3
	bf/s .Ld117l
	mov.w @(8,r1),r0
	mov.w r0,@r12
	cmp/hi r10,r4
	bf .Ld117r
.Ld117b:
	tst #8,r0
	bf .Lr8gt1
.Ld117c:
	mov.l @(12,r11),r0
	cmp/eq r0,r12
	bt/s .Lr8sign
	mov #1,r7
	add #2,r12
.Lr8sign:
	add #-1,r6
	cmp/pz r6
	bf .Lr8sfill
.Lr8sback:
	mov r4,r3
	shld r6,r3
	cmp/hs r3,r5
	bf .Lr8store
	sub r3,r5
	neg r7,r7
.Lr8store:
	mov.l @r15+,r0
	mov.l @(8,r11),r1
	shll2 r0
	mov.l @(r0,r1),r2
	mov.l @(4,r11),r1
	swap.w r2,r0
	extu.w r0,r0
	mul.l r0,r7
	extu.w r2,r2
	add r1,r2
	sts macl,r0
	add #2,r0
	shlr2 r0
	shll16 r0
	or r2,r0
	mov.l r0,@r14
	cmp/eq r15,r11
	bf/s .Lr8coef
	add #4,r14
	mov.l @(16,r11),r0
	neg r0,r0
	add #2,r0
	mov.l @(0,r11),r1
	mov.l r4,@r1
	mov.l r5,@(4,r1)
	mov.l r6,@(8,r1)
	mov.l r14,@(20,r1)
	add #32,r15
	lds.l @r15+,pr
	mov.l @r15+,r14
	mov.l @r15+,r13
	mov.l @r15+,r12
	mov.l @r15+,r11
	mov.l @r15+,r10
	mov.l @r15+,r9
	rts
	mov.l @r15+,r8
.Lr8sfill:
	bsr .Lrefill
	nop
	bra .Lr8sback
	nop
.Ld117r:
	add r4,r4
	add #-1,r6
	cmp/pz r6
	bt .Ld117b
	bsr .Lrefill
	nop
	bra .Ld117b
	nop
.Ld117l:
	sub r3,r5
	mov r2,r3
	shlr2 r3
	shlr r3
	mov.l .Lk118,r0
	mov.b @(r0,r3),r3
	mov.w @(10,r1),r0
	mov.w @r12,r1
	shld r3,r2
	mov.w r0,@r12
	sub r3,r6
	cmp/pz r6
	bt/s 1f
	mov r2,r4
	bsr .Lrefill
	nop
1:
	mov r1,r0
	tst #8,r0
	bf 2f
	bra .Lr8gt1
	nop
2:
	bra .Ld117c
	nop
	.align 2
.Lk118:
	.long .Llpsn
.Lr8gt1:
	mov #2,r7
.Lr8c2top:
	mov.w @r13,r1
	mov r4,r0
	shld r9,r0
	add r8,r1
	mov.b @(r0,r1),r2
	extu.b r2,r2
	sub r2,r4
	mov r4,r3
	shld r6,r3
	cmp/hi r5,r3
	bf/s .Ld119l
	mov.w @(8,r1),r0
	mov.w r0,@r13
	cmp/hi r10,r4
	bf .Ld119r
.Ld119b:
	tst #8,r0
	bt .Lr8c2done
.Ld119c:
	add #1,r7
	mov r7,r0
	cmp/eq #15,r0
	bf .Lr8c2top
	mov #0,r1
3:
	add #-1,r6
	cmp/pz r6
	bt 4f
	bsr .Lrefill
	nop
4:
	mov r4,r3
	shld r6,r3
	cmp/hs r3,r5
	bf 5f
	sub r3,r5
	mov r1,r0
	cmp/eq #20,r0
	bt 5f
	bra 3b
	add #1,r1
5:
	mov #1,r7
6:
	tst r1,r1
	bt 8f
	add #-1,r1
	add #-1,r6
	cmp/pz r6
	bt 7f
	bsr .Lrefill
	nop
7:
	mov r4,r3
	shld r6,r3
	cmp/hs r3,r5
	bf/s 6b
	add r7,r7
	sub r3,r5
	bra 6b
	add #1,r7
8:
	add #14,r7
.Lr8c2done:
	mov.l @(20,r11),r0
	mov.l @(8,r0),r12
	mov.l @(20,r0),r0
	mov.l r12,@(12,r11)
	add r12,r0
	cmp/eq r0,r13
	bt 9f
	add #2,r13
9:
	bra .Lr8sign
	nop
.Ld119r:
	add r4,r4
	add #-1,r6
	cmp/pz r6
	bt .Ld119b
	bsr .Lrefill
	nop
	bra .Ld119b
	nop
.Ld119l:
	sub r3,r5
	mov r2,r3
	shlr2 r3
	shlr r3
	mov.l .Lk120,r0
	mov.b @(r0,r3),r3
	mov.w @(10,r1),r0
	mov.w @r13,r1
	shld r3,r2
	mov.w r0,@r13
	sub r3,r6
	cmp/pz r6
	bt/s 1f
	mov r2,r4
	bsr .Lrefill
	nop
1:
	mov r1,r0
	tst #8,r0
	bf 2f
	bra .Ld119c
	nop
2:
	bra .Lr8c2done
	nop
	.align 2
.Lk120:
	.long .Llpsn
	.section .note.GNU-stack,"",@progbits
