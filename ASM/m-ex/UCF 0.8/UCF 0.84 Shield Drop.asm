#To be inserted at 8009a0b8
.include "../../Globals.s"
.include "../Header.s"

# Down through a platform out of shield: the stick far enough down, or for a second frame where a shield drop has it (UCF 0.84,
# UCF C-Stick.asm counts them). r4 the fighter; equal: he drops
	cror	2, 0, 2			# Original Line
	beq	0f
	ucf84_else 1f, r6, r4
	lbz	r6, UCF84_Drop(r4)
	cmplwi	r6, 2
	blt	1f
	crset	2
	b	0f
1:	crclr	2
0:
