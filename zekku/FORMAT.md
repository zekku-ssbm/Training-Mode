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
| 0x6 | u16 | size of a record: 0x50 and 64 for each option it has room for, 24 at most. 0x250 with 8 |
| 0x20 | | the records |

A record:

| At | | |
|---|---|---|
| 0x00 | u8 | step number, in one order with the recordings' |
| 0x01 | u8 | number of options |
| 0x02 | u16 | seconds, 0 is none |
| 0x04 | u8 | fighter, Melee's character select number; 0xFF the event's own |
| 0x05 | u8 | costume |
| 0x06 | u8 | CPU fighter, 0xFF the event's own |
| 0x07 | u8 | CPU costume |
| 0x08 | s16 | stage, Melee's external number; -1 the event's own |
| 0x0A | u8 | frames late that still count as right, where the drill counts a timing |
| 0x10 | char[32] | the event, by its name in the menu |
| 0x30 | char[32] | the step's name on screen |
| 0x50 | char[40], char[24] each | options: where, and the value |

An option is named as the event's own menu names it, folders joined by ` > `: `CPU Options > Shield` = `On`. A folder goes by its row or by the name on its page, and the one before it may be left out: `Range 2 > Tech Option`. One on a page within the page named is found, too. An event from before the C ones has windows, not a menu: the window's title and one of its choices, `OoS Option` = `Up-Smash`. A value is one of the option's words, or a number for one that counts. One that is not there is passed over. The on-screen displays are named `OSDs > ` and their name in the display menu: `OSDs > Act OoLag` = `On`.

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
| 0x0E | u16 | 1: the player's port came after the opponent's in the replay; 2: the player turned around since the state he is in began (a roll forward does); 4: the opponent did; 0x100: the ports are known, the player's from 0 in the two bits over it, the opponent's in the next two |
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
| 0x1A | u8 | 1 put Randall back, 2 put Fountain of Dreams' platforms back, 4 the game was played without the controller fix that makes a stick at an axis' end 1.0, 8 it was played with Slippi's rule for damage off the screen (past the stage's camera bounds, whatever the camera shows), 16 with its rule for the side Whispy blows to (a dying fighter is on neither), 32 with its rule for one who falls against the screen (he stays where he died), 64 with UCF 0.84 (SDI over two frames, on shield too, a shield drop's stick held a second frame, a spot dodge kept back on platforms only, a dash back toward where he faces, and one out of crouch) |
| 0x1B | u8 | who has fewer stocks on frame 0, by which Melee works out how long a grab, a burial or a sleep holds: 1 nobody, 2 the player, 3 the opponent, 0 not known. A change on the way is a platform move with side 2, 3 or 4: from its frame on it is 1, 2 or 3 |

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

### The moment's own save state: ZKS2

A recording with a lead starts from a save state some time before the moment. This part, from the next multiple of 4 behind `ZKX1`, carries the save state of the moment itself. When the lead gets to its frame, the game compares: if the fighters are that state already, it goes on; if not, it loads the state over the game that plays, with the clock, the camera and the sound left alone. A press before then takes over and nothing is loaded. Until the hand-over both fighters are also put where the replay has them, each while he is in the replay's action.

Offsets count from this part's first byte.

| At | Type | |
|---|---|---|
| 0x00 | char[4] | `ZKS2` |
| 0x04 | u16 | length of this part |
| 0x06 | u16 | the frame the state is on, from the first save state's |
| 0x08 | u16 | 2: the player turned around since the state he is in began; 4: the opponent did |
| 0x0A | u8 | items |
| 0x0C | u16 | where the items are, as `ZKX1`'s |
| 0x0E | u16 | where the recording with the state is, compressed as the file's own; only its save state is read. 0: none, the lead starts on the moment's own state |
| 0x10 | u16 | where the places are |
| 0x12 | u16 | frames of places, up to the hand-over |

A place, 12 bytes, two a frame from frame 1 on, the player's and the opponent's: float[2] X and Y, u16 action, u16 0.

### The rest of the game's state: ZKF1

What a save state leaves out, as the game's own bytes: every field of both fighters and of Nana that is a number, their stale moves, the items that are out, the part of the stage that moves, the camera. It is written over the game right after the state loads, and Melee's code goes on from there. One part for the file's own save state and one for `ZKS2`'s, each from the next multiple of 4 behind what is before it. A file may have either, both or none.

Offsets count from this part's first byte. "Compressed" is as the file's own recording is.

| At | Type | |
|---|---|---|
| 0x00 | char[4] | `ZKF1` |
| 0x04 | u16 | length of this part |
| 0x06 | u16 | 0 for the file's own save state, else `ZKS2`'s frame |
| 0x08 | u16 | blocks, right behind this head |
| 0x0A | u16 | the number the game's next attack gets, 0: left as it is |
| 0x0C | u16 | where the items are |
| 0x0E | u16 | how many; 0xFFFF: one that is out can't be made again, so `ZKX1`'s or `ZKS2`'s items count |
| 0x10 | u16 | where the stage's objects are |
| 0x12 | u16 | how many; with any, Whispy or the Shy Guys go on by themselves |

A block, 20 bytes, bytes of one structure of the game:

| At | Type | |
|---|---|---|
| 0x00 | u8 | whose: 0 the player's, 1 the opponent's |
| 0x01 | u8 | what: 0 the fighter, 1 Nana, 2 his stale moves, 3 the camera, 4 the camera's view of him (whose + 0x10: of Nana), 5 the ends of his C-stick, 6 the numbers the game gives the next action (0x804D6480) and the next items (0x804D6D08, 16 bytes), 7 whose special his Kirby has (4 none; before the items), 8 the needles of Sheik asleep behind Zelda, 9 the order Melee has the stage's floors and ceilings in (four s16: still floors, moving floors, still ceilings, moving ceilings; then of each the line it begins with; after all that moves the stage) |
| 0x02 | u16 | spans |
| 0x04 | u16 | where they are: u16 place in the structure, u16 bytes |
| 0x06 | u16 | where their bytes are, one after another, compressed |
| 0x08 | u16 | how many before they were compressed; + 0x8000: they are not compressed |
| 0x0A | u16 | pointers |
| 0x0C | u16 | where they are |
| 0x0E | u16 | where his pose is, 0 for none |
| 0x10 | u16 | sets of bones that swing by themselves and can be hit |
| 0x12 | u16 | where they are |

The C-stick's ends are frames, not bytes: whose + 0x10 times which end (0 right, 1 left, 2 up, 3 down), and spans of u16 first frame after this state and u16 how many. On them the controller fix made the C-stick 1.0 where the replay has 0.9875.

A pointer, 8 bytes: u16 place, u8 kind, u8 index, u32 value. Kinds: 0 the value itself; 1 a fighter's object and 2 his data, index 0 or 1, + 16 for Nana; 3 the joint of the bone index; 4 the structure's own address + value; 5 an item's object and 6 its data; 7 the joint of bone value of the fighter index; 8 the number of the player index, in value bytes (1 or 4); 9 a word of a script of colors: index which table (0 and 1 the fighters', 2 the items'), value the script << 16 | the word; 10 the word `index` of what such a word calls, value the table << 24 | the script << 16 | the word; 11 the word `value` of his action's script, 12 the word `index` of what that word calls.

A pose is for a fighter between two animations: float frame, float speed, float length of the change, float frame and float speed of the second animation, s16 its number, -1 for none, -2 where only the joints go along, or -3 where the action has no animation at all, u16 joints; then each joint: u8 bone, u8 flags, u16 0, and of float[3] turn, float the fourth of a quaternion, float[3] place and float[3] size only what the flags do not say. The flags: 1 its turn is a quaternion (else its fourth is left out); 4 it is in the skeleton Melee mixes the fighter's own with between two actions; 8 a part of an item that is not to be seen, nothing follows; 16 its size is 1, left out; 32 the numbers of the joint before it, nothing follows. All of a fighter's bones go along, of both skeletons.

A set of bones, 16 bytes: u8 which, u8 bones, u16 where they are, float[3]. Each bone, 156 bytes: float[4] turn, then Melee's record of it from 0x04 on.

An item is a block (its data; whose and what: its owner) and 40 bytes more: u16 item ID, u8 state, u8 1 if somebody's, u8 1 in the hand, 2 on a bone or 3 on the hand without being the item he holds, u8 the bone, u8 frames its script went on, u8 how it is held, float its animation's frame, float its speed, float[3] turn, float[3] size.

An object of the stage is a block (its data) and 8 bytes more: u16 its number, s16 animation or -1, float frame.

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

## 6. The file of tries: MLPRACTICE

Where a card file `MLPRACTICE` (game `GTME`, company `01`, not scrambled) is on card A with room for tries, the game keeps every try and every step's time in it, in a routine and in free practice. It makes no such file itself. A write comes a quarter of a second after a try but not within a second of the last one, every ten seconds of play, as the pause menu opens and as a match ends; nothing is written while the menu is up.

It has blocks of 0x2000 bytes: the first, then the tries. In the first:

| At | | |
|---|---|---|
| 0x0 | char[4] | `MLP1` |
| 0x4 | u32 | a number of the writing program's, given back in the results |
| 0x100 | | the results |
| 0x1120 | | the ring |

Results, written by the game:

| At | | |
|---|---|---|
| 0x00 | char[4] | `MLR1` |
| 0x04 | u32 | the number at 0x4 |
| 0x08 | u32 | writes |
| 0x0C | u32 | 1; and 32 once the player left the routine |
| 0x10 | u32 | rows, a step each |
| 0x14 | u32 | scene: major << 8, minor |
| 0x18 | u32 | 7 |
| 0x1C | u8 | the step, from 0 |
| 0x20 | | rows of 64 bytes: char[32] name, u32 tries, u32 right, u32[4] 0, u32 frames, u32 step + 1 |

Ring. The program that makes the file writes the head, all of it, with seq 1 for a new one:

| At | | |
|---|---|---|
| 0x00 | char[4] | `MLRB` |
| 0x04 | u32 | the ring's ID |
| 0x08 | u32 | the next try's seq |
| 0x0C | u32 | the next try's place |
| 0x10 | u32 | places: 256 for every block after the first |
| 0x14 | u16 | times the game was started on it |
| 0x18 | u32 | tries lost before they could be written |

A try, 32 bytes, from 0x2000 on, round and round:

| At | | |
|---|---|---|
| 0x00 | u64 | when, the console's clock (40.5 MHz from 2000-01-01) |
| 0x08 | u32 | seq, 0 is an empty place |
| 0x0C | u32 | the event's frame |
| 0x10 | u8 | kind, below |
| 0x11 | u8 | 1 right |
| 0x12 | u8[3] | fighter, stage, CPU (0xFF nobody), external numbers |
| 0x15 | u8 | 0 |
| 0x16 | u16 | which start of the game |
| 0x18 | s32, s16, s16 | A, B, C by kind |

| Kind | | A | B | C |
|---|---|---|---|---|
| 1 | L-Cancel Training | frames from the landing to the press, negative is before | landing state | 1 no press |
| 2 | Ledgedash Training | GALINT, negative is late; -99 none | 0 | 1 never landed |
| 3 | Wavedash Training | airdodge frame | angle | the perfect frame |
| 5, 7 | Eggs-ercise, Shined Blind | how many | the best before in this step | 0 |
| 8, 9 | Amsah-Tech, Ledge-Tech Training | 0 | 0 | 0 |
| 10 | Reversal Training, Act OoS Frame display | frames late | state | 0 |
| 11 | Combo Training; right is a KO, or its Goal | hits | right in a row, with a Goal | 0 |
| 12, 13, 14 | Act OoLag, Fastfall Timing, Act OoHitstun displays | frame | frames late | 0 |
| 16, 17 | SDI, Powershield Training | right in a row | 0 | 0 |
| 23 | Attack on Shield | how it ended: 1 grabbed, 2 hit, 3 you hit or grabbed them, 4 their attack met nobody | the state they answered with | 0 |
| 18 to 21 | Tech Chase, Laser Landing, Escape a Throw, Float Cancel | the number in what the drill says of the try, or 0 | right in a row | 0 |

4 and 22 are kept for drills that are not in this build. An event of your own: a kind number in `Runs_Kind` (`patch/tmdata/source/routine_runs.c`) and `event_vars->Drill_Try(is_good, A, B, C)` in place of `Drill_Count`.
