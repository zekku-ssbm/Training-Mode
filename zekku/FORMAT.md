# Files on the card, the box in RAM, and drills

What this edition of Training Mode reads from outside, and says to it. Numbers are big-endian. All of it is optional: with none of these files on card A it is the Training Mode it was made from.

## A routine

Steps, played one after another. A step is a recording (a moment of a game, opened in the Training Lab) or a drill (any event). The steps are ordered by number. With at least one on card A the game starts straight in the first. Hold D-Pad Up a second for the next step, D-Pad Down for the one before; a step never ends by itself. Leaving through the menu leaves the routine; the same event picked again goes on with it.

### A recording as a step
An ordinary recording of the Training Lab (`TMREC*`) whose name begins `ML !`:

    ML !03,300 Combo        step 3, 300 seconds (may be left out), named Combo

Its fighters are read from its header. Zelda and Sheik stand there as each other, as the original's Import needs it.
Settings that make it one to play: HMN Mode Off, CPU Mode Playback, Auto Restore On. It waits frozen until a controller, on any port, moves. While it waits, a tap of D-Pad Down plays HMN slot 1 against CPU slot 1 once; a tap of D-Pad Up plays HMN slot 2 against the last CPU slot in use, when HMN slot 2 is in use (that CPU slot is then left out of random picks).

### Data behind a recording's own
From the next multiple of 4 after the six bytes of menu settings. The original never reads there. Layout and meaning: `patch/events/lab/source/extra.c` (`ZKX1`): random seeds, the controllers' own sticks, Fountain of Dreams' platforms, Randall, items, which fighter the game took first.

### Drills as steps: the file ZKROUTINE
A card file of game `GTME`, company `01`, name `ZKROUTINE`, not scrambled as Melee's saves are.

| At | | |
|---|---|---|
| 0x0 | char[4] | `ZKD1` |
| 0x4 | u16 | number of records, 40 at most |
| 0x6 | u16 | size of a record, 0x250 |
| 0x20 | | the records |

A record:

| At | | |
|---|---|---|
| 0x00 | u8 | step number, in one order with the recordings' |
| 0x01 | u8 | number of options, 8 at most |
| 0x02 | u16 | seconds, 0 is none |
| 0x04 | u8 | fighter, Melee's character select number; 0xFF the event's own |
| 0x05 | u8 | costume |
| 0x06 | u8 | CPU fighter, 0xFF the event's own |
| 0x07 | u8 | CPU costume |
| 0x08 | s16 | stage, Melee's external number; -1 the event's own |
| 0x10 | char[32] | the event, by its name in the menu |
| 0x30 | char[32] | the step's name on screen |
| 0x50 | 8 x char[40], char[24] | options: where, and the value |

An option is named as the event's own menu names it, folders joined by ` > `: `CPU Options > Shield` = `On`. A value is one of the option's words, or a number for one that counts. One that is not there is passed over.

## Opening a drill: adding an event

1. `patch/events/<name>/source/<name>.c` with `Event_Init`, `Event_Update`, `Event_Think` and `Event_Menu`, as `wavedash.c` has them.
2. One line in `PARTS` of `zekku/build.py`: folder, source, symbol `evFunction`, base .dat, `Ev<Name>.dat`.
3. In `patch/tmdata/source/events.c`, and nowhere else: an `EventDesc` with its `EventMatchData`, and its place in `Drills_Events`, the page for events that are not the original's (`DRILLS_NUM` above it: how many).

It is then in the menu, and in a routine by its name. What the routine gives an event, with nothing for it to do:
- fighter, costume, CPU, stage (`isChooseCPU`, `isSelectStage` and `playerKind` -1 in its EventDesc say what it takes);
- its options, set by name after `Event_Init`, `onOptionChange` called as the menu does;
- D-Pad Up and Down held, the step's name and time, pausing. **An event does not use D-Pad Up or Down for itself**, nor End the match when it is done: it goes on until the player does.

What an event does for the routine: when a try is over, `event_vars->Drill_Count(is_good)`, 1 or 0, once. Tries, right ones and time played go into the box. It may be called outside a routine too: nothing happens.

## The box in RAM
`RoutineBox` in `patch/tmdata/source/events.h`, there from the first step on. Found by its first eight bytes, `MLROUBOX`, and its own address after them (copies elsewhere have the wrong one). It says the step, what the game is doing, and per step the frames played (not waiting, not paused), the tries and the right ones. To go to a step from outside: write `ask_step`, then a new number into `ask`; `taken` becomes that number when the game acts on it, `answer` when the step plays.
