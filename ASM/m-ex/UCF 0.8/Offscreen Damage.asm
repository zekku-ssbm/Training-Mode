#To be inserted at 8006a880
.include "../../Globals.s"
.include "../Header.s"

# Is he far enough off the screen to take damage? The game asks the magnifier, which is drawn or not by the camera.
# Slippi's own rule for its online games is the stage's camera bounds (BrawlOffscreenDamage): so it is for a
# recording of such a game, which marks its fighters (Extra_Mark, the Lab's extra.c)
	lbz	r12, MEX_align(r31)
	rlwinm	r0, r12, 0, 24, 29
	cmpwi	r0, 0x58
	bne	4f
	rlwinm.	r0, r12, 0, 31, 31
	bne	0f
4:	branchl	r12, 0x802fc998		# Original Line
	b	3f

0:	lbz	r3, 0x221F(r31)		# asleep
	rlwinm.	r3, r3, 0, 25, 25
	bne	1f
	lwz	r3, 0x10(r31)		# on his way up as a star or against the screen
	cmpwi	r3, 4
	beq	1f
	cmpwi	r3, 6
	beq	1f
	branchl	r12, 0x80224a54		# left
	lfs	f2, 0xB0(r31)
	fcmpo	cr0, f2, f1
	blt	2f
	branchl	r12, 0x80224a68		# right
	lfs	f2, 0xB0(r31)
	fcmpo	cr0, f2, f1
	bgt	2f
	branchl	r12, 0x80224a80		# top
	lfs	f2, 0xB4(r31)
	fcmpo	cr0, f2, f1
	bgt	2f
	branchl	r12, 0x80224a98		# bottom
	lfs	f2, 0xB4(r31)
	fcmpo	cr0, f2, f1
	blt	2f
1:	li	r3, 0
	b	3f
2:	li	r3, 1
3:
