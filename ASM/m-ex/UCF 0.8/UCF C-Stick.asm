#To be inserted at 8006b460
.include "../../Globals.s"
.include "../Header.s"

# A C-stick pushed all the way along an axis (80 or more, the other axis at 6 or less) is 1.0, as the stick is
# (UCF Store Inputs.asm), at the place and under the conditions Slippi's fix has them: a controller moves the fighter,
# and Zelda is not steering Din's Fire
	mr	r3, r31
	branchl	r12, 0x800a2040		# is he a CPU's
	cmpwi	r3, 0
	bne	9f
	lwz	r3, 0x4(r31)
	cmpwi	r3, 19
	bne	0f
	lwz	r3, 0x10(r31)
	cmpwi	r3, 349
	beq	3f

# The pad queue's entry the game took this frame, +4 for C-stick X
0:	lis	r4, 0x804C
	ori	r4, r4, 0x1F78
	lwz	r5, 0x8(r4)		# queue
	lbz	r6, 0x1(r4)		# next to read
	lbz	r0, 0x0(r4)		# entries
	subic.	r6, r6, 1
	bge	0f
	add	r6, r6, r0
0:	mulli	r6, r6, 0x30
	add	r5, r5, r6
	lbz	r6, 0x618(r31)		# controller port
	mulli	r6, r6, 0xC
	add	r5, r5, r6
	lbz	r0, 0x8(r5)		# a recording's mark for a game without the fix
	cmpwi	r0, 0xCC
	beq	3f
	lbz	r6, 0x4(r5)
	lbz	r7, 0x5(r5)
	extsb	r6, r6
	extsb	r7, r7
	srawi	r0, r6, 31
	xor	r4, r6, r0
	subf	r4, r0, r4		# |X|
	srawi	r0, r7, 31
	xor	r5, r7, r0
	subf	r5, r0, r5		# |Y|
	cmpwi	r4, 80
	blt	1f
	cmpwi	r5, 7
	bge	3f
	rlwinm	r0, r6, 0, 0, 0		# its sign
	oris	r0, r0, 0x3F80
	stw	r0, 0x638(r31)
	li	r0, 0
	stw	r0, 0x63C(r31)
	b	3f
1:	cmpwi	r5, 80
	blt	3f
	cmpwi	r4, 7
	bge	3f
	rlwinm	r0, r7, 0, 0, 0
	oris	r0, r0, 0x3F80
	stw	r0, 0x63C(r31)
	li	r0, 0
	stw	r0, 0x638(r31)

# What the rules of UCF 0.84 look at: the controller's own stick Y two frames back, and since when the stick is where a
# shield drop has it, at the rim and far enough down, having got there fast
3:	lis	r4, 0x804C
	ori	r4, r4, 0x1F78
	lwz	r5, 0x8(r4)
	lbz	r6, 0x1(r4)
	lbz	r0, 0x0(r4)
	subic.	r6, r6, 1
	bge	0f
	add	r6, r6, r0
0:	mulli	r6, r6, 0x30
	add	r5, r5, r6
	lbz	r6, 0x618(r31)
	mulli	r6, r6, 0xC
	add	r5, r5, r6
	lbz	r7, 0x3(r5)		# stick Y
	lbz	r4, UCF84_Y+1(r31)
	stb	r4, UCF84_Y+2(r31)
	lbz	r5, UCF84_Y(r31)
	stb	r5, UCF84_Y+1(r31)
	stb	r7, UCF84_Y(r31)
	extsb	r4, r4
	extsb	r7, r7
	subf	r7, r4, r7
	mullw	r7, r7, r7		# (how far in two frames)
	bl	4f
	.float	-0.6125
	.float	80
	.long	0x38D1B717		# 0.0001
4:	mflr	r4
	li	r6, 0
	lfs	f1, 0x624(r31)
	lfs	f2, 0x0(r4)
	fcmpo	cr0, f1, f2
	bgt	8f
	stwu	r1, -0x20(r1)
	lfs	f2, 0x4(r4)
	lfs	f3, 0x8(r4)
	fabs	f1, f1
	fmsubs	f1, f1, f2, f3
	fctiwz	f1, f1
	stfd	f1, 0x10(r1)
	lwz	r5, 0x14(r1)
	addi	r5, r5, 2
	mullw	r5, r5, r5
	lfs	f1, 0x620(r31)
	fabs	f1, f1
	fmsubs	f1, f1, f2, f3
	fctiwz	f1, f1
	stfd	f1, 0x10(r1)
	lwz	r0, 0x14(r1)
	addi	r1, r1, 0x20
	addic	r0, r0, 2
	mullw	r0, r0, r0
	add	r5, r5, r0
	cmpwi	r5, 6400		# at the rim
	ble	8f
	lbz	r5, UCF84_Drop(r31)
	cmpwi	r5, 0
	bne	5f
	lbz	r0, 0x671(r31)
	cmplwi	r0, 2
	bge	8f
	cmpwi	r7, 1936
	ble	8f
5:	mr	r6, r5
	cmpwi	r5, 0xFF
	beq	8f
	addi	r6, r5, 1
8:	stb	r6, UCF84_Drop(r31)

# Original Line
9:	lbz	r3, 0x0678 (r31)
