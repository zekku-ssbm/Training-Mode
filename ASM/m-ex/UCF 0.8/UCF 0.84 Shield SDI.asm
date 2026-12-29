#To be inserted at 80093294
.include "../../Globals.s"
.include "../Header.s"

# The same for a shield that is hit, along the ground (UCF 0.84). r4 the fighter, r5 the common numbers. The stick a frame ago is
# compared with its sign there, and so it is here
	cmpw	r3, r0			# Original Line
	blt	0f
	ucf84_else 1f, r6, r4
	lbz	r6, 0x673(r4)
	cmplwi	r6, 2
	bge	1f
	lfs	f3, 0x628(r4)
	lfs	f0, 0x4B0(r5)
	fcmpo	cr0, f3, f0
	bge	1f
	lbz	r6, MEX_UCFCurrX(r4)
	lbz	r7, MEX_UCF2fX(r4)
	extsb	r6, r6
	extsb	r7, r7
	subf	r6, r7, r6
	mullw	r6, r6, r6
	cmpwi	r6, 3844
	ble	1f
	li	r6, 0
	cmpwi	r6, 1
	b	0f
1:	cmpw	r3, r0
0:
