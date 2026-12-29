#To be inserted at 80080e80
.include "../../Globals.s"
.include "../Header.s"

# ...drawn in front of the camera without being put there himself (Screen Fall Start.asm)
	lbz	r12, MEX_align(r30)
	rlwinm	r11, r12, 0, 24, 28
	cmpwi	r11, 0x58
	bne	0f
	rlwinm.	r11, r12, 0, 29, 29
	beq	0f
	branchl	r12, 0x800310b8
	branchl	r12, 0x80369808		# the camera's view, the other way round
	stwu	r1, -0x20(r1)
	addi	r4, r30, 0x2350
	addi	r5, r1, 0x10
	branchl	r12, 0x80342aa8
	lwz	r3, 0x10(r1)
	stw	r3, 0x38(r31)
	lwz	r3, 0x14(r1)
	stw	r3, 0x3C(r31)
	lwz	r3, 0x18(r1)
	stw	r3, 0x40(r31)
	addi	r1, r1, 0x20
	branch	r12, 0x80080ee4
0:	branchl	r12, 0x800310b8		# Original Line
