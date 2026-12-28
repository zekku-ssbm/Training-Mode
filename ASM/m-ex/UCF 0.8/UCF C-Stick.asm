#To be inserted at 8006b460
.include "../../Globals.s"
.include "../Header.s"

# A C-stick pushed all the way along an axis (80 or more, the other axis at 6 or less) is 1.0, as the stick is
# (UCF Store Inputs.asm), at the place and under the conditions Slippi's fix has them: a controller moves the fighter,
# and Zelda is not steering Din's Fire
	mr	r3, r31
	branchl	r12, 0x800a2040		# is he a CPU's
	cmpwi	r3, 0
	bne	3f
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

# Original Line
3:	lbz	r3, 0x0678 (r31)
