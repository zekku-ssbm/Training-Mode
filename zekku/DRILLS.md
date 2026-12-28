# The drills on the page "Drills"

Five events that are not the original's. The code is in `patch/events/drills/source`: `drill.c` is what they share (rounds, the count, the box on screen, placing fighters), and each drill is one file that includes it. `FORMAT.md` says how a routine opens one and sets its options by name.

In all of them: the box shows right ones out of tries, how many in a row, and the last try, green or red. A round starts over by itself; D-Pad Left starts it over at once, uncounted. The menu has the options, Reset Count and Help.

| Drill | Fighters | You | Right when | Numbers in the box |
|---|---|---|---|---|
| Tech Chase | any | hit or grab the opponent after they land | before they are free again. After a hit they land again and choose again | frames from their tech or getup to your hit |
| Laser Landing | Fox, Falco | short hop, shoot, fast fall | you landed within the frames set after a laser no higher than set | those frames, that height |
| Escape a Throw | any | DI the throw, then act | the DI turned it as far as set, you acted in time, and no hit until 20 frames later | degrees and side of the DI, frames until you acted |
| Float Cancel | Peach | attack out of a low float and land | the attack began in the float, no higher than set, and its hitbox came out | height as the attack began |
| Dash Dance | any | dash into the opponent's reach, out again and back in | you were outside their attack's reach as it came, and back within the distance set, on your feet, before they were free | frames of their lag left as you got back |

Dash Dance has no dash attack: it takes them along, from a dash of any length, so there is no reach to be out of. A grab counts as an attack with its catch as the reach, but not of Samus, Link and Young Link, whose line is no hitbox of theirs: they do another one.

## Options, by the names a routine sets them with

The first value is the one it opens with. Numbers are as shown.

| Drill | Options |
|---|---|
| Tech Chase | the page `Tech Options`, below, with `Lie Still` at 100. `Distance` Random, Near, Far. `Their Percent` 0 to 200 (40). `After a Hit` Next Landing, New Round |
| Laser Landing | `Land Within` 0 to 30 frames (5). `Height` 0 to 40 (14). `Opponent` Stand, Crouch, Shield |
| Escape a Throw | `Forward Throw`, `Back Throw`, `Up Throw`, `Down Throw` On, Off. `Your Percent` 0 to 200 (40). `DI Needed` 0 to 18 degrees (9). `DI` Either Way, Away, In. `Act Within` 0 to 60 frames (10). `Follow-Up` On, Off |
| Float Cancel | `Height` 0 to 40 (8). `Opponent` Shield, Stand |
| Dash Dance | `Attack` Forward Smash, Down Smash, Forward Tilt, Up Tilt, Down Tilt, Jab, Grab, Random. `Random Attacks > ` and an attack's name: 0 to 100 (25 each), chances next to each other for when Attack is Random. `Back Within` 0 to 40 (20) |

## The original's events: options of ours

| Event | Option |
|---|---|
| Training Lab | `General > Fastfall Sound`, `General > Act Sound`, `General > Color Overlays`, `General > Short Hop Indicator` Off, On |
| Wavedash Training | `Short Hop Indicator` Off, On (On) |
| Ledgedash Training | `Auto-Reset` On, Off, Swap on Success. `Keep Ledge Invincibility`, `Color Overlays` Off, On |
| L-Cancel Training | `Target Intangibility` Off, Short, Medium, Long, Always: 15, 30, 60 frames from a hit on |

The first value is the one it opens with. The first frame to act on is the one after landing lag, hitstun, shieldstun, a throw, a tech or an attack; a move of one fighter alone (a special) is not followed. In the Lab a color is green for as many frames as a drill counts as right, three in free practice; in Ledgedash Training for as long as the ledge's time lasts.

`patch/tmdata/source/cues.c` does the sounds, the colors and the hops, for any event with functions of its own: include `cues_menu.h`, put its rows in the menu. Their rules are in `cues_logic.h`, without a call into the game; `zekku/test` tries them on a PC.

A page's options may be named without the page: `Tech in Place` is `Tech Options > Tech in Place`.

## Tech Options

One page, the same in Tech Chase and in the Lab (`CPU Options > Tech Options`). The code is `patch/events/techs`: `techs.c` the options and what the opponent does, `techs_pick.h` the rules alone, `hide.c` a fighter nobody sees, `techs_frames.h` the frames. `gcc -std=gnu99 -o t techs_test.c && ./t` in `zekku/test` checks the rules on a PC.

| Option | Values | |
|---|---|---|
| `Tech Option` | Random, Neutral, Away, Towards, None | the original's |
| `Get Up Option` | Random, Stand, Away, Towards, Attack | the original's |
| `Tech Invisibility` | Off, On, One Frame | On: the opponent is gone after the frame their techs can be told apart by. One Frame: they are unseen as they fall and tech, and seen for that frame alone |
| `Extra Frames` | 0 to 20 (0) | with On: seen for so many more. The line below says which frames are left |
| `Getup Invisibility` | Off, On | the same for the getups after a missed tech |
| `Tech Sound` | Off, On | a sound on that frame |
| `Tech in Place`, `Tech Toward`, `Tech Away`, `Missed Tech` | 0 to 100 (25 each) | chances next to each other, they need not add up to 100. For `Tech Option` Random |
| `Stand`, `Roll Toward`, `Roll Away`, `Getup Attack` | 0 to 100 (25 each) | the same for `Get Up Option` Random |
| `Lie Still` | 0 to 100 (0) | how often they wait before the getup, 1 to 30 frames |
| `Tech Lockout` | 0 to 40 frames (0) | no tech so soon after their last one's landing. The game allows a press every 40 frames |
| `Early Press` | 0 to 100 (0) | hit while tumbling, with no stun left: how often they had pressed already and can't tech for 40 frames |

Toward and away are judged from where you are as they touch the ground.

An unseen fighter is gone with its shadow, its dust, what it holds, its name tag, the second Ice Climber, and the camera's turning after it. It moves, collides and is hit as ever, and what is heard stays. It is back on the frame the game lets it be hit again, on any hit, and with the pause menu; and it is never unseen in a recording that is watched or a moment that was loaded in the middle of a tech.

All of a fighter's techs go on one frame. Were it a frame for each, the frame would tell which it is. `zekku/readable.py` finds the frames in the game's own animations and says how.

After an unseen tech the game says from which frame it could be read and how many frames later you moved, if you had not moved before you could tell.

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

`combo_rules.h` has the rules and calls nothing of the game: `python zekku/test/combo.py` compiles it for the PC and plays 100,000 made-up combos against a second version of them.
