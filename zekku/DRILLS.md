# The drills on the page "Drills"

Six events that are not the original's. The code is in `patch/events/drills/source`: `drill.c` is what they share (rounds, the count, the box on screen, placing fighters), and each drill is one file that includes it. `FORMAT.md` says how a routine opens one and sets its options by name.

In all of them: the box shows right ones out of tries, how many in a row, and the last try, green or red. A round starts over by itself; D-Pad Left starts it over at once, uncounted. The menu has the options, Reset Count and Help.

| Drill | Fighters | You | Right when | Numbers in the box |
|---|---|---|---|---|
| Tech Chase | any | hit or grab the opponent after they land | before they are free again. After a hit they land again and choose again | frames from their tech or getup to your hit |
| Edgeguard | any, stage with ledges | stop an opponent hit off the stage | they are KO'd, with a hit of yours or with you holding the ledge | your hits |
| Laser Landing | Fox, Falco | short hop, shoot, fast fall | you landed within the frames set after a laser no higher than set | those frames, that height |
| Escape a Throw | any | DI the throw, then act | the DI turned it as far as set, you acted in time, and no hit until 20 frames later | degrees and side of the DI, frames until you acted |
| Float Cancel | Peach | attack out of a low float and land | the attack began in the float, no higher than set, and its hitbox came out | height as the attack began |
| Dash Dance | any | dash into the opponent's reach, out again and back in | you were outside their attack's reach as it came, and back within the distance set, on your feet, before they were free | frames of their lag left as you got back |

## Options, by the names a routine sets them with

The first value is the one it opens with. Numbers are as shown.

| Drill | Options |
|---|---|
| Tech Chase | `Tech in Place`, `Tech Toward`, `Tech Away`, `Missed Tech` 0 to 100 (25 each): chances next to each other, they need not add up to 100. `Distance` Random, Near, Far. `Their Percent` 0 to 200 (40). `After a Hit` Next Landing, New Round |
| Edgeguard | `Side` Random, Left, Right. `Knockback Min`, `Knockback Max` 0 to 250 (85, 115), `Angle Min`, `Angle Max` 0 to 90 (40, 60; 0 is straight out), `Their Percent Min`, `Their Percent Max` 0 to 300 (60, 100): each round picks between the two. `Your Percent` 0 to 300 (0). `Double Jump` On, Off |
| Laser Landing | `Land Within` 0 to 30 frames (5). `Height` 0 to 40 (14). `Opponent` Stand, Crouch, Shield |
| Escape a Throw | `Forward Throw`, `Back Throw`, `Up Throw`, `Down Throw` On, Off. `Your Percent` 0 to 200 (40). `DI Needed` 0 to 18 degrees (9). `DI` Either Way, Away, In. `Act Within` 0 to 60 frames (10). `Follow-Up` On, Off |
| Float Cancel | `Height` 0 to 40 (8). `Opponent` Shield, Stand |
| Dash Dance | `Attack` Forward Smash, Down Smash, Forward Tilt, Random. `Back Within` 0 to 40 (20) |

## Adding one

A file that includes `drill.c`, with `Start` (a round begins) and `Play` (a frame of it), handed to `Drill_Init`; `Drill_Judge` once a try is over; a line in `build.py`, an `EventDesc` in `events.c`, and the number of the page's events in `ASM/training-mode/Globals.s`.

# Combo Training's new options

The event is the original's; `patch/events/combo/source` is what its assembly did, in C, with these added. All start out off, and then it plays as it always did. The first value is the one it opens with.

| Page | Options |
|---|---|
| (first) | `CPU Percent` 0 to 999 (0). `DI Behavior` the original's and Center DI. `Post Hitstun Action` the original's and Jump, Shield, Random, None. `After a Combo` Start Over, Repeat Until Right, Keep Going |
| `By Percent` | `Ranges` Off, Two Ranges, Three Ranges. `Range 2 From`, `Range 3 From` 0 to 300 (40, 80); the lower one always comes first, and a percent counts as on screen after the hit. `Range 1`, `Range 2`, `Range 3`, each with `DI Behavior`, `Post Hitstun Action`, `Tech Option`; Range 1 is the same as the options outside. `Knockdown Percent`: `Move` (no throws: they always do), `Stale Level` 0 to 9, the percent it starts to knock down at (by the hitbox that hit them last; A: Range 2 begins there), `Show Moves`, `Show Their DI` On, Off |
| `Goal` | `Goal` None, KO, 2 Hits to 10 Hits: with one the box counts, and a KO is always right. `In a Row` 1 to 10. `Combo Ends` After Their Action (30 frames), 45 Frames in Control (Slippi's punish rule), Once They Can Act. `Start Over After` 0 to 180 frames (0) |
| `Start` | `Place` Saved Positions, On Stage, Platforms, Anywhere. `CPU Side` Saved, Random. `Random Percent` Off, Up to 10, 20, 40, 80 More. `Giant Punch` Saved, None, Full, Random |
| `Defense` | `Tech Option`, `SDI Behavior`, `Grab Mash-Out` the original's. `SDI Direction` With DI, To the Ground, Away. `SDI Inputs` 1 to 7 (2). `If No Ground` With DI, Away, No SDI. `Slide-Off DI` Off, On. `Survival DI Moves`: a list, Off, On. `Action Delay` 0 to 60 frames (0) |

`combo_rules.h` has the rules and calls nothing of the game: `python zekku/tests/combo.py` compiles it for the PC and plays 100,000 made-up combos against a second version of them.
