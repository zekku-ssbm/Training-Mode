#To be inserted @ 801d32d0
.include "../../Globals.s"
.include "../Header.s"

# Is the player on Pokemon Stadium's screen to be seen (r3, the screen)? Melee asks the camera. In a game over Slippi it is where he is:
# 120 to either side, from 20 below to 80 above. A recording's screen goes on as in its game, with the random numbers it draws
	lwz	r4, 0x2C(r3)
	lha	r4, 0xEE(r4)		# whose picture it is
	cmplwi	r4, 6
	bge	0f
	mulli	r4, r4, 0xE90
	addis	r4, r4, 0x8045
	lwz	r4, 0x3080+0xB0(r4)
	cmpwi	r4, 0
	beq	0f
	lwz	r4, 0x2C(r4)
	cmpwi	r4, 0
	beq	0f
	lbz	r5, TM_Screen(r4)
	cmpwi	r5, 0
	beq	0f
	li	r3, 0
	lis	r5, 0x42F0		# 120
	stwu	r1, -0x10(r1)
	stw	r5, 0x8(r1)
	lfs	f1, 0x8(r1)
	lfs	f2, 0xB0(r4)
	fcmpo	cr0, f2, f1
	bgt	1f
	fneg	f1, f1
	fcmpo	cr0, f2, f1
	blt	1f
	lis	r5, 0x42A0		# 80
	stw	r5, 0x8(r1)
	lfs	f1, 0x8(r1)
	lfs	f2, 0xB4(r4)
	fcmpo	cr0, f2, f1
	bgt	1f
	lis	r5, 0xC1A0		# -20
	stw	r5, 0x8(r1)
	lfs	f1, 0x8(r1)
	fcmpo	cr0, f2, f1
	blt	1f
	li	r3, 1
1:	addi	r1, r1, 0x10
	blr
0:	mflr	r0			# Original Line
