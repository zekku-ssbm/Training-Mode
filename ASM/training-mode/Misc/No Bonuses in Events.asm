#To be inserted at 80039450
.include "../Globals.s"

# As a match ends Melee sums up every player's bonuses (and once a second while it runs). Several are averages, and one
# asserts that there is something to divide by: hits with no attack on the count, as the state loads of the events leave
# it, stop the game there. Nothing in an event shows a bonus.

	load	r12,0x80479d30
	lbz	r12,0x0(r12)			#major scene
	cmpwi	r12,43
	bne	Original
	blr

Original:
	mflr	r0
