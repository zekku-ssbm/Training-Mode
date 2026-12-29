#To be inserted at 800d65ec
.include "../../Globals.s"
.include "../Header.s"

# Out of a crouch: a stick at the rim that went there this very frame gets up from further down (UCF 0.84), or a dash back out of
# crouch turned into standing up slowly. r4 the common numbers, r5 the fighter
	lfs	f0, 0x94(r4)		# Original Line
	ucf84_else 0f, r6, r5
	lbz	r6, 0x670(r5)
	cmpwi	r6, 1
	bge	0f
	mflr	r7
	bl	1f
	.float	0.59
	.float	80
	.long	0x38D1B717		# 0.0001
1:	mflr	r8
	mtlr	r7
	lfs	f2, 0x4(r8)
	lfs	f3, 0x8(r8)
	stwu	r1, -0x20(r1)
	lfs	f1, 0x620(r5)
	fabs	f1, f1
	fmsubs	f1, f1, f2, f3
	fctiwz	f1, f1
	stfd	f1, 0x10(r1)
	lwz	r6, 0x14(r1)
	addi	r6, r6, 2
	mullw	r6, r6, r6
	lfs	f1, 0x624(r5)
	fabs	f1, f1
	fmsubs	f1, f1, f2, f3
	fctiwz	f1, f1
	stfd	f1, 0x10(r1)
	lwz	r7, 0x14(r1)
	addi	r1, r1, 0x20
	addi	r7, r7, 2
	mullw	r7, r7, r7
	add	r6, r6, r7
	cmpwi	r6, 6400
	ble	0f
	lfs	f0, 0x0(r8)
0:
