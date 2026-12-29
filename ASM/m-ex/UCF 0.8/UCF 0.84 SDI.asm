#To be inserted at 8008e54c
.include "../../Globals.s"
.include "../Header.s"

# SDI over two frames: a stick that was not far enough out a frame ago and has come far since two frames ago counts, though the
# game thinks he has held it (UCF 0.84). r3 the fighter, r4 the common numbers; less than: he moves
	cmpw	r0, r5			# Original Line
	blt	0f
	ucf84_else 1f, r6, r3
	lbz	r6, 0x673(r3)
	cmplwi	r6, 2
	blt	2f
	lbz	r6, 0x674(r3)
	cmplwi	r6, 2
	bge	1f
2:	lfs	f0, 0x628(r3)
	lfs	f4, 0x62C(r3)
	fmuls	f0, f0, f0
	fmadds	f0, f4, f4, f0
	lfs	f4, 0x4B0(r4)
	fmuls	f4, f4, f4
	fcmpo	cr0, f0, f4
	bge	1f
	lbz	r6, MEX_UCFCurrX(r3)
	lbz	r7, MEX_UCF2fX(r3)
	extsb	r6, r6
	extsb	r7, r7
	subf	r6, r7, r6
	mullw	r6, r6, r6
	lbz	r7, UCF84_Y(r3)
	lbz	r8, UCF84_Y+2(r3)
	extsb	r7, r7
	extsb	r8, r8
	subf	r7, r8, r7
	mullw	r7, r7, r7
	add	r6, r6, r7
	cmpwi	r6, 3844
	ble	1f
	li	r6, 0
	cmpwi	r6, 1
	b	0f
1:	cmpw	r0, r5
0:
