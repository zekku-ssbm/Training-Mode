# Training Mode, zekku's build

A fork of [UnclePunch's Training Mode](https://github.com/UnclePunch/Training-Mode), the training modpack for Super Smash Bros. Melee. [zekku](https://zekku.gg), an app for reviewing Slippi replays, opens moments from your games in it. This is the source of the patch zekku ships, published with UnclePunch's permission.

It starts from the original's commit `fa0b9ef` (v3.0-alpha.7.2). The original's events are all here.

## What changed

- **Routines.** Recordings on memory card A named `ML !01 Name`, `ML !02 Name` and so on open one after another, straight from the start of the game. Hold D-Pad Up for the next, D-Pad Down for the one before. A step waits until you move, on any controller port. Any event can be a step too, with its fighter, stage, CPU and options.
- **Watch first.** Before you move, tap D-Pad Down to see the recorded player's inputs played back, or D-Pad Up to see a second line if the recording has one. zekku stores a run by Phillip, the Melee AI by vladfi1, as that line, so the game calls it "Watch Phillip".
- **Take over.** Move while your own game plays back and it is yours from there. A recording can also play a few frames of your game before it hands you the controller, and play the CPU's slots as often as it says.
- **Four drills** on a page of their own: Tech Chase, Laser Landing, Escape a Throw, Float Cancel ([zekku/DRILLS.md](zekku/DRILLS.md)).
- **More options in the original's events.** The Lab: Fastfall Sound and Act Sound, a sound on the first frame you can; Color Overlays, your fighter red while it can't act, green when it can, yellow once you are late, blue while it can't be hit; Short Hop Indicator, in Wavedash Training too. Ledgedash Training: Swap on Success and the colors.
- **Tech options.** In the Lab and in Tech Chase: chances for each tech and getup, and Tech Invisibility, which hides the opponent once their tech can be read ([zekku/DRILLS.md](zekku/DRILLS.md#tech-options)).
- **Combo Training** has a menu of its own: a goal and a count, random starts, what the CPU does by percent, Smash DI to the ground, a move's knockdown percent ([zekku/DRILLS.md](zekku/DRILLS.md)). With none of it set it plays as it did, frame for frame. DI in Donkey Kong's cargo throws and on back throws goes by the throw.
- **Every try is kept** in a file on the memory card, if a program put one there.
- **Attack on Shield counts.** A try is a hit on their shield, right when their answer does not hit or grab you. A Routine can set the answer.
- **Powershield Training scores.** Its counter waited for a flag that nothing set.
- **Recordings follow the replay they were made from.** Speeds are restored after the action, light trigger presses play as light, a held shield keeps its bone, and a file can carry what a save state leaves out: the random seed, raw stick values, platforms, items and the rest of both fighters.
- **Fixes in the original's events.** The Lab's opponent answers hits that don't knock down, light hits and a grab it broke out of. States and recordings saved in a throw, in a shield or with Ice Climbers load as they were. A full column of readouts and leaving a drill no longer stop the game.
- **Controller fix.** UCF's dash back and tumble read the controller's raw stick, as Slippi's does, and a stick or C-stick pushed all the way along an axis reads 1.0.
- **A program can follow along.** The step, its state and its time are readable in RAM, and a program can ask for another step.
- **Build scripts** in `zekku/`, for a current devkitPPC.

[zekku/FORMAT.md](zekku/FORMAT.md) describes the files and the RAM box. Recordings from the original open here, and these open in the original.

## Build it

On Windows, with:

- Git and Python 3.11 or later
- [devkitPPC](https://devkitpro.org/wiki/Getting_Started) with GCC 16.1.0, in `C:\devkitPro\devkitPPC` or where `DEVKITPPC` says
- your own Melee disc image, NTSC 1.02, MD5 `0e63d4223b01d9aba596259dc155a174`
- 2 GB free

In the folder you cloned, in a Command Prompt:

```
set ZEKKU_MELEE_ISO=C:\path\to\your\Melee.iso
python zekku\build.py . out
python zekku\mkiso.py out . out\tm.iso
python zekku\mkpatch.py out\tm.iso out\tm.xdelta
```

`out\tm.iso` is the game. The last line printed is the patch's SHA-256 and the commit it was built from. The same commit with the same GCC gives the same hash.

The tutorial videos are left out, as they do not fit in the free space the build uses.

## Credits

Training Mode is by [UnclePunch](https://github.com/UnclePunch), with commits by the people named in its history. The `tm_replay` tool that writes recordings from Slippi replays is [AlexanderHarrison/tm_replay](https://github.com/AlexanderHarrison/tm_replay).

## License

The original states no license, and none is claimed for it here; ask UnclePunch about the original's code.

This fork adds none.

---

*The original README:*

<img src="Logos/Uncle-Punch-Training-Mode-banner.png" alt="" width="300"/>

# Training Mode - A Melee Modpack for Practicing Tech

Training Mode is a modpack for Super Smash Bros. Melee that aims to streamline practice by providing pre-made individual training scenarios.
This mod utilizes the event mode present in Super Smash Bros. Melee and reworks them to focus around specific techniques,
complete with automatic savestate functionality to allow for rapid-fire practice. Some events have included video tutorials playable
in-game (ISO version only) to teach the player about the tech and how to perform it. In addition to these events,
Training Mode also includes onscreen text displays which provide you with information otherwise unavailable to you mid-game.

## How To Compile the ISO on Windows

1.) Fizzi36 wrote a program to mass assemble .asm files, it is included in the "Build TM Codeset" folder in this repository.
All you need to do is launch the "Build Training Mode Codeset.bat" file and the codes.gct file will be generated and placed in
the "Additional ISO Files" folder. This folder contains all the files you need to place into the ISO to run Training Mode minus
one file, the Start.dol.

2.) The Start.dol is the game's executable and contains copyrighted code, so for that reason I cannot distribute it.
However, if you manage to extract the Start.dol file out of your own ISO file you can patch the dol file to load
the codeset created prior. Look for the file named "Drag Melee v1.02 Start.dol Here.bat" located in the "Build TM Codeset" folder
and drag your extracted 1.02 NTSC Start.dol file onto the .bat file. The modified Start.dol will also
be place in the "Additional ISO Files" folder.

3.) You can now copy the contents of "Additional ISO Files" to an NTSC 1.02 Melee root folder and rebuild the ISO. I recommend using
GCR.

## How To Compile The ISO on MacOS

Note: I haven't tested this on Linux.

### Things you'll need

1.) Install [brew](https://brew.sh/)

2.) Run `brew install go wine xdelta`. This will install `wine` for running GCR, `go` for building our mass assembler, and `xdelta` for patching the .iso.

3.) Download a copy of [GCRebuilder](http://www.romhacking.net/utilities/619/)

4.) Clone or download the [JLaferri/gecko repo](https://github.com/JLaferri/gecko)

### Before your first build

Note: `$PROJECTROOT` prefers to the root of this project

1.) `cd` into wherever you downloaded the JLaferri/gecko repo (e.x `~/Downloads/gecko`)

2.) Run `go build`. This will generate a an executable called `gecko`. Place that executable in the `$PROJECTROOT/Build TM Codeset/mac` directory of this project

3.) You'll need the `Start.dol` file from your Melee iso, this is where `wine` comes in handy. Run `wine $PATH_TO_GCREBUILDER.exe`, GCRebuilder should open its own window, from there you can extract your `Start.dol`. **Your Melee iso md5 hash should be equal to 0e63d4223b01d9aba596259dc155a174**.

### Building

1.) cd into `$PROJECTROOT/Build TM Codeset/mac`, and run `./gecko build`. This will mass assemble the `.asm` files in the `$PROJECTDIR/ASM` directory, you should end up with a `codes.gct` file in `$PROJECTDIR/Additional ISO files`.

Example output:

```none
Writing to ../../Additional ISO Files//codes.gct...
Successfuly wrote codes to ../../Additional ISO Files//codes.gct
Process time was 25.577666254s
```

2.) Run `./modifyStartDol.sh $PATH_TO_YOUR_START.DOL`, where `$PATH_TO_YOUR_START.DOL` is where the `Start.dol` you extracted is located. This will generate a new `Start.dol` at `$PROJECTROOT/Additional ISO Files/Start.dol`

3.) You can now copy the contents of `$PROJECTROOT/Additional ISO Files` to an NTSC 1.02 Melee root folder and rebuild the ISO, using GCRebuilder as we did in Step 3 in _Before your first build_.

### Common Errors

1.) When running GCRebuilder with wine it crashes with **dyld: Symbol not found: _gliCreateContextWithShared**

A) [this](https://stackoverflow.com/questions/22732381/dyld-symbol-not-found-but-nm-reports-otherwise-os-x-update-issue) solves the issue.

2.) **xdelta3: target window checksum mismatch: XD3_INVALID_INPUT**

A) Your `Start.dol` you extracted from Melee isn't correct. Make sure your .iso has a md5 hash equal to `0e63d4223b01d9aba596259dc155a174`.
