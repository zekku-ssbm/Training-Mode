#To be inserted at 8008653c
.include "../../Globals.s"
.include "../Header.s"

# Whispy looks at which side each fighter is on before he blows. Slippi's online games leave out one who is dying
# (WhispyBlowDirFix): so it is for a recording of such a game, which marks its fighters (Extra_Mark, the Lab's extra.c)
	lwz	r12, 0x2C(r29)
	lbz	r3, MEX_align(r12)
	rlwinm	r0, r3, 0, 24, 28
	cmpwi	r0, 0x58
	bne	0f
	rlwinm.	r0, r3, 0, 30, 30
	beq	0f
	lwz	r3, 0x10(r12)
	cmpwi	r3, 0xB
	bgt	0f
	li	r0, 0			# on neither side
	branch	r12, 0x8008655c

0:	lfs	f1, 0x20(sp)		# Original Line
