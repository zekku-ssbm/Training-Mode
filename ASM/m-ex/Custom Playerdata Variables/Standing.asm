#To be inserted @ 8016c5c0
.include "../../Globals.s"
.include "../Header.s"

# How many are ahead of a player (r3, his slot): a grab, a burial and a sleep hold who is behind shorter. Practice counts no stocks,
# so a recording says how it was in its game
	mulli	r4, r3, 0xE90
	addis	r4, r4, 0x8045
	lwz	r4, 0x3080+0xB0(r4)
	cmpwi	r4, 0
	beq	0f
	lwz	r4, 0x2C(r4)
	cmpwi	r4, 0
	beq	0f
	lbz	r4, TM_Standing(r4)
	cmpwi	r4, 0
	beq	0f
	subi	r3, r4, 1
	blr
0:	mflr	r0			# Original Line
