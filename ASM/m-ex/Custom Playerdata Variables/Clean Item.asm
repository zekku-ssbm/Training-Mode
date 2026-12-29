#To be inserted @ 80268754
.include "../../Globals.s"
.include "../Header.s"

# An item starts with zeros, as a fighter does, not with what an item before it left in its memory: one that is made again
# from a recording has some numbers of its own that its maker doesn't write (a boomerang's trail)
	cmpwi	r3, 0
	beq	0f
	stwu	r1, -0x10(r1)
	stw	r3, 0x8(r1)
	load	r4, 0x804a0be0
	lwz	r4, 0x20(r4)
	branchl	r12, 0x8000c160
	lwz	r3, 0x8(r1)
	addi	r1, r1, 0x10
0:	mr.	r6, r3			# Original Line
