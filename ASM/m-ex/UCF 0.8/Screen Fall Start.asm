#To be inserted at 800d4c1c
.include "../../Globals.s"
.include "../Header.s"

# A fighter who fell against the screen starts to slide down it. Melee moves him, by where the camera is; in Slippi's
# online games he stays where he died and only his model slides (FreezeDeadUpFallPhysics), which Nana sees: so it is for a
# recording of such a game, which marks its fighters (Extra_Mark, the Lab's extra.c)
	stw	r0, 0x2344(r31)		# Original Line
	lbz	r12, MEX_align(r31)
	rlwinm	r11, r12, 0, 24, 28
	cmpwi	r11, 0x58
	bne	0f
	rlwinm.	r11, r12, 0, 29, 29
	beq	0f
	lfs	f0, 0x84(r31)		# his speed is kept in two of the action's variables that are free by now
	stfs	f0, 0x2348(r31)
	lfs	f0, 0x88(r31)
	stfs	f0, 0x234C(r31)
	li	r11, 0
	stw	r11, 0x80(r31)
	stw	r11, 0x84(r31)
	stw	r11, 0x88(r31)
0:
