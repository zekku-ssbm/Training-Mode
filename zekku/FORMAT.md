# Files and RAM box

What a program needs to write recordings this build opens, and to follow a Routine while the game runs. All numbers are big endian; `s8`, `u16` and so on are signed or unsigned with that many bits, `float` is 32 bits.

## 1. A recording on the memory card

The original's own format, unchanged. A file is a GameCube save with game code `GTME`, maker `01` and a file name that starts with `TMREC`. The Lab exports one from its Recording menu; [tm_replay](https://github.com/AlexanderHarrison/tm_replay) makes one from a Slippi replay.

Melee keeps a save's data in scrambled blocks. In a `.gci` file (a 64-byte directory entry, then the card's blocks of 8192 bytes) they start at `0x1EB0`: one of 400 bytes, then as many of 8192 as it takes. Unscrambled, a block is

| At | Size | |
|---|---|---|
| 0x00 | 16 | checksum |
| 0x10 | 2 | the block's number, from 0 |
| 0x15 | 2 | length of the whole data, at most 65535 |
| 0x20 | rest | data |

The scramble and the checksum are Melee's; `obfuscation.c` in tm_replay has both. The blocks' data put together is:

| At | Type | |
|---|---|---|
| 0x00 | u16 | version, 1 |
| 0x02 | u16[3] | picture: width, height, format |
| 0x08 | u8[4] | player's fighter and costume, CPU's fighter and costume |
| 0x0C | u16[2] | stage, external ID and internal ID |
| 0x10 | u8[2], u16, u8[3] | month, day, year, hour, minute, second |
| 0x17 | char[32] | name, ends with a 0 |
| 0x38 | u32[3] | where the picture, the recording and the settings start |

The recording is an LZ77-compressed `RecordingSave`: `MatchInit` (312 bytes), `Savestate` (54616), six player slots and six CPU slots (21608 each). A slot is an `int` with the frame it starts on, an `int` with how many frames it has (0: not in use) and 3600 frames of 6 bytes: buttons, stick X and Y, C-stick X and Y, trigger (full at 140).

The settings are the last 6 bytes, one each, as the Recording menu has them:

| Byte | |
|---|---|
| 0 | HMN Mode: 0 Off, 1 Record, 2 Playback |
| 1 | HMN Record Slot: 0 Random, 1 to 6 |
| 2 | CPU Mode: 0 Off, 1 Control, 2 Record, 3 Playback |
| 3 | CPU Record Slot: 0 Random, 1 to 6 |
| 4 | Loop Input Playback |
| 5 | Auto Restore |

The structures are in `patch/events/lab/source/lab.h` and `patch/tmdata/source/events.h`.

## 2. A Routine

Steps, 40 at most, played one after another in the order of their numbers. A step is a recording (a moment in the Training Lab) or a drill (any event). With at least one on card A the game starts straight in the first. Hold B as the character select comes up to choose by hand.

### A recording as a step

Every recording whose name starts with `ML !`:

```
ML !NN Name
ML !NN,SSS Name
```

`NN` is digits for the order, `SSS` how many seconds the step is meant for (none: no limit) and `Name` what the game shows. The whole name fits in 31 characters.

A recording made for the original's Import names Zelda and Sheik as each other in its header, as Import opens them the wrong way round. A Routine opens the right one from the same file.

A step that waits for its player has HMN Mode Off, and CPU Mode Playback with Auto Restore on for the opponent. HMN slot 1 is what D-Pad Down plays back. If HMN slot 2 is in use, it and the last CPU slot in use are the second line, played back by D-Pad Up; that CPU slot is left out of the random pick.

### A drill as a step: the file ZKROUTINE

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
| 0x0A | u8 | frames late that still count as right, where the drill counts a timing |
| 0x10 | char[32] | the event, by its name in the menu |
| 0x30 | char[32] | the step's name on screen |
| 0x50 | 8 x char[40], char[24] | options: where, and the value |

An option is named as the event's own menu names it, folders joined by ` > `: `CPU Options > Shield` = `On`. A value is one of the option's words, or a number for one that counts. One that is not there is passed over. The on-screen displays are named `OSDs > ` and their name in the display menu: `OSDs > Act OoLag` = `On`.

## 3. More about the moment: ZKX1

A save state holds the fighters and nothing else of the game. A recording can carry the rest behind its settings, from the next multiple of 4 on. A file without it plays as before, and the original never reads it.

Every offset counts from the first byte of this part, and 0 is none.

Head, 24 bytes:

| At | Type | |
|---|---|---|
| 0x00 | char[4] | `ZKX1` |
| 0x04 | u16 | length of this part |
| 0x06 | u8 | tracks, 1 or 2: the recording, then its second line |
| 0x07 | u8 | items |
| 0x08 | s32 | the replay's frame the save state is on |
| 0x0C | u16 | where the items are |
| 0x0E | u16 | 1: the player's port came after the opponent's in the replay; 2: the player turned around since the state he is in began (a roll forward does); 4: the opponent did |
| 0x10 | u8[6] | how often the CPU plays each of its slots when CPU Record Slot is Random; all 0 is as often each |
| 0x16 | u16 | lead: HMN slot 1 plays this many frames before the controller is the player's, or until a press |

Tracks, 28 bytes each, right after the head. Frame 1 is the first after the save state:

| At | Type | |
|---|---|---|
| 0x00 | u16 | frames |
| 0x02 | u16 | seeds: `u32` a frame, the random seed as the frame starts |
| 0x04 | u16 | draws: `u8` a frame, random numbers drawn from there until the fighters' input is read, 255 is not known |
| 0x06 | u16 | raw sticks: `s8[4]` a frame, the player's X and Y, the opponent's X and Y |
| 0x08 | u16 | platform moves |
| 0x0A | u16 | how many moves |
| 0x0C | u32 | step: if not 0, there is one seed only and each frame's is this much more than the one before |
| 0x10 | float[2] | heights of Fountain of Dreams' side platforms before frame 0, left and right |
| 0x18 | u8[2] | 1: that platform is under the floor |
| 0x1A | u8 | 1 put Randall back, 2 put Fountain of Dreams' platforms back, 4 the game was played without the controller fix that makes a stick at an axis' end 1.0 |
| 0x1B | u8 | 0 |

Randall's place follows from the replay's frame alone.

A platform move, 12 bytes, in order of frame:

| At | Type | |
|---|---|---|
| 0x00 | u16 | frame, from 0, the save state's |
| 0x02 | u8 | 0 left, 1 right |
| 0x03 | u8 | 1: under the floor |
| 0x04 | float | height |
| 0x08 | float | how much it changes each frame from the next one on |

An item, 36 bytes, in a fighter's hand or in the air on the save state's frame:

| At | Type | |
|---|---|---|
| 0x00 | u8 | whose: 0 the player's, 1 the opponent's |
| 0x01 | u8 | 0 |
| 0x02 | u16 | item ID |
| 0x04 | u8 | a turnip's face |
| 0x05 | u8 | state |
| 0x06 | u16 | 1 in the air, 0 in the hand |
| 0x08 | float | frames it has left |
| 0x0C | float[2] | X, Y |
| 0x14 | float | facing |
| 0x18 | float[2] | speed X, Y |
| 0x20 | u16 | the attack instance it hits with |
| 0x22 | u8 | the attack |
| 0x23 | u8 | 0 |

`patch/events/lab/source/extra.c` reads it.

## 4. The box in RAM

While a step plays, 360 bytes in the game's RAM say where the Routine is. To find them, search RAM for `MLROUBOX` and take the match whose word at 0x08 is its own address; any other is a stale copy.

| At | Type | |
|---|---|---|
| 0x00 | char[8] | `MLROUBOX` |
| 0x08 | u32 | the box's own address |
| 0x0C | u32 | one more on every frame of a step, paused or not |
| 0x10 | u8 | version, 2 |
| 0x11 | u8 | steps |
| 0x12 | u8 | the step, from 0 |
| 0x13 | u8 | 0 loading, 1 waiting for the first move, 2 playing, 3 playing back a line, 4 pause menu |
| 0x14 | u32 | times the step changed |
| 0x18 | u32 | ask |
| 0x1C | u32 | the step asked for |
| 0x20 | u32 | the ask being carried out |
| 0x24 | u32 | the ask carried out |
| 0x28 | u32[40] | frames each step was played, not waiting and not paused |
| 0xC8 | u16[40] | tries in each step: times the player started a recording, or tries a drill counted |
| 0x118 | u16[40] | a drill's tries that were right |

To go to a step, write its number at 0x1C, then a number at 0x18 that differs from the one at 0x20. The game copies it to 0x20 as it begins and to 0x24 once the step plays. Asking for a step that does not exist, or the one that is playing, is answered with no change.

The rest of the box is only for reading. The game writes nothing back to the card.

A disc that opens Routines has `MLROUTINE2` in `TM/TmDt.dat`; the number at the end is the box's version.

The box is `RoutineBox` in `patch/tmdata/source/events.h`; `patch/tmdata/source/routine.c` keeps it.

## 5. Opening a drill: adding an event

1. `patch/events/<name>/source/<name>.c` with `Event_Init`, `Event_Update`, `Event_Think` and `Event_Menu`, as `wavedash.c` has them.
2. One line in `PARTS` of `zekku/build.py`: folder, source, symbol `evFunction`, base .dat, `Ev<Name>.dat`.
3. In `patch/tmdata/source/events.c`, and nowhere else: an `EventDesc` with its `EventMatchData`, and its place in `Drills_Events`, the page for events that are not the original's (`DRILLS_NUM` above it: how many).

It is then in the menu, and in a routine by its name. What the routine gives an event, with nothing for it to do:
- fighter, costume, CPU, stage (`isChooseCPU`, `isSelectStage` and `playerKind` -1 in its EventDesc say what it takes);
- its options, set by name after `Event_Init`, `onOptionChange` called as the menu does;
- D-Pad Up and Down held, the step's name and time, pausing. **An event does not use D-Pad Up or Down for itself**, nor end the match when it is done: it goes on until the player does. (A match that ends by itself starts again, on the same step.)

What an event does for the routine: when a try is over, `event_vars->Drill_Count(is_good)`, 1 or 0, once. Tries, right ones and time played go into the box. It may be called outside a routine too: nothing happens. The events from before the C ones cannot call it; `Routine_OldThink` in `patch/tmdata/source/routine.c` tells their tries by the fighters.
