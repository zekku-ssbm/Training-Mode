#To be inserted at 800d4d68
.include "../../Globals.s"
.include "../Header.s"

# ...and goes on by the speed kept there (Screen Fall Start.asm)
	lfs	f1, 0x34(r30)		# Original Line: gravity
	lbz	r12, MEX_align(r31)
	rlwinm	r11, r12, 0, 24, 28
	cmpwi	r11, 0x58
	bne	0f
	rlwinm.	r11, r12, 0, 29, 29
	beq	0f
	lfs	f2, 0x38(r30)		# never faster than this
	fneg	f2, f2
	lfs	f3, 0x2348(r31)
	fsubs	f3, f3, f1
	fcmpo	cr0, f3, f2
	bge	1f
	fmr	f3, f2
1:	stfs	f3, 0x2348(r31)
	lfs	f0, 0x2360(r31)
	fadds	f0, f0, f3
	stfs	f0, 0x2360(r31)
	lfs	f3, 0x234C(r31)
	lfs	f0, 0x2364(r31)
	fadds	f0, f0, f3
	stfs	f0, 0x2364(r31)
	branch	r12, 0x800d4d84
0:
