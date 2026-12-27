#To be inserted at 8006ae8c
.include "../../Globals.s"
.include "../Header.s"

# Original Line
	stfs	f0, 0x0624 (r31)

# Update array of previous inputs
	lbz	r4, MEX_UCFPrevX(r31)
	stb	r4, MEX_UCF2fX(r31)
	lbz	r4, MEX_UCFCurrX(r31)
	stb	r4, MEX_UCFPrevX(r31)

# Store current
# (the controller's own, as Slippi's fix reads it: the game's stick is cut to a circle and its difference is not the
# same number. The pad queue's entry the game took this frame, +2 for stick X)
	stwu	r1, -0x20(r1)
	stw	r0, 0x8(r1)
	stw	r5, 0xC(r1)
	stw	r6, 0x10(r1)
	stw	r7, 0x14(r1)
	lis	r4, 0x804C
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
	lbz	r0, 0x8(r5)		# analog A, which no pad sends: a recording's mark for a game without the next fix
	lbz	r6, 0x2(r5)		# stick X
	lbz	r7, 0x3(r5)		# stick Y
	extsb	r6, r6
	extsb	r7, r7

# A stick pushed all the way along an axis (80 or more, the other axis at 6 or less) is 1.0, as Slippi's fix
# has it: cut to the circle it comes out at 79 of 80
	cmpwi	r0, 0xCC
	beq	3f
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
	stw	r0, 0x620(r31)
	li	r0, 0
	stw	r0, 0x624(r31)
	b	3f
1:	cmpwi	r5, 80
	blt	3f
	cmpwi	r4, 7
	bge	3f
	rlwinm	r0, r7, 0, 0, 0
	oris	r0, r0, 0x3F80
	stw	r0, 0x624(r31)
	li	r0, 0
	stw	r0, 0x620(r31)
3:	mr	r4, r6

	lwz	r0, 0x8(r1)
	lwz	r5, 0xC(r1)
	lwz	r6, 0x10(r1)
	lwz	r7, 0x14(r1)
	addi	r1, r1, 0x20
	stb	r4, MEX_UCFCurrX(r31)