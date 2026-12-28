# The Oregon Trail Deluxe for DOS

**All three DOS editions build an `OREGON.EXE` that matches the original byte for byte.** The build uses the [graphics libraries](../genus/README.md) in this project and a separate sound kit. You can read and compile all the game modules without these libraries.

## Follow a journey in the source

* Start in [main](main.c), then see how [startup](startup.c) chooses a screen mode and sound drivers. The [configuration screen](config.c) saves these choices. The [disk error handler](critical.c) stays in memory so the game can report a problem even if it cannot read the disk.
* Follow the [splash screen](splash.c) into the [animated title](title.c) and the [options menu](options.c).
* [Choose the travelers](party.c) and see how each occupation determines the starting cash. [Buy supplies](store.c) and [check the party’s health](status.c). The [game record](game.h) gives the units for money, food, time and distance.
* [PlayGame](play.c) handles the journey from the welcome screen to the end of the trail. Look for the loop that reloads the scenery after a hunt or a shopping trip. Inside it, the game handles the toolbar, then the open panel, then the next day of travel.
* [Advance a day](day.c) and see how [weather, food and health](events.c) change even when the wagon stops. The [pace](pace.c), [rations](rations.c) and [rest](rest.c) dialogs change the next day's calculations.
* [Trade with another traveler](trade.c) or [go hunting](hunt.c). In the hunting code, `MoveBullet` traces the path of a shot and `CheckHit` checks the animal's picture at the aiming point. The retail CD has [separate drawing routines](sprite.asm) with [C versions](sprite.c) for comparison. The [result panel](warning.c) explains how much meat the party can carry.
* Watch the wagon approach a landmark on [the map](map.c). The [route drawing code](route.c) shows why the same number of miles can put two parties at different places.
* [Choose how to cross a river](river.c), then see how the game [decides the outcome](cross.c) before drawing the crossing. The retail games also let the player [steer a raft](raft.c) at The Dalles.
* [Talk at a landmark](talk.c), [read the trail guide](guide.c) or see how the game [illustrates a breakdown](broken.c). The retail games [score the party and supplies](score.c) and [show the ending](valley.c).
* [Choose a filename](picker.c), [save the journey](savegame.c), inspect the [journal](journal.c) and compare the two [high score formats](legends.c). The demo can read high scores. It skips writing scores and journeys.

For the interface, start with [the introduction](intro.c) and [exit prompt](exitdlg.c). The [dialog reader](dialog.c) builds controls from the game files. Separate modules handle [buttons](button.c), [labels](label.c), [scrolling lists](list.c) and [typing](field.c). The [video](video.c), [image](image.c), [animation](anim.c), [sound](sound.c), [memory](memory.c) and [registration](product.c) routines show how DOS Deluxe uses the hardware and installed files.

## Choose the original

Use the installed `OREGON.EXE`. The retail installers store it inside `OREGON.RED`. The demo runs from a separate folder on the 1995 hybrid CD.

| Target | Original | EXE bytes |
| --- | --- | ---: |
| `dos30` | Deluxe 3.0, three 720 KiB diskettes | 273,648 |
| `dos301` | Deluxe 3.0.1 CD | 278,480 |
| `dosdemo` | Deluxe 3.0.1 demo, with `DEMO.GXL`, in `DOSDEMO/OTDOSD` on the CD | 256,224 |

The date on a disc can be later than the program it contains. The retail 3.0.1 executable records April 15, 1993. The CD was mastered on December 16, 1997. The demo records August 3, 1993. Sharing a version number does not make the demo interchangeable with the retail game.

## Compile and link

For a guided build, double-click [BUILD.CMD](../../BUILD.CMD) and select the installed `OREGON.EXE`. The guide identifies the edition and asks for the compiler and, for the retail CD, Turbo Assembler if needed. If the [sound kit](#prepare-the-sound-interfaces) is configured, it also builds the [graphics libraries](#build-the-genus-libraries), links the game and compares the EXE with your copy. Without the sound kit, it stops after compilation.

For the manual commands below, open a Windows command prompt in the repository root. Set your paths in `local/otwin.local.mk`. Make reads the older `a/otwin.local.mk` only if the first file is absent. These are the defaults. Leave spaces unquoted.

```make
DOS30_EXE := a/media/dos30/OREGON.EXE
DOS301_EXE := a/media/dos301/OREGON.EXE
DOSDEMO_EXE = $(CD11)/DOSDEMO/OTDOSD/OREGON.EXE
DOS_KIT := a/toolchains/bc31
```

You need `gcc` from MinGW-w64, for the [program that runs the DOS tools](../../tools/period/dos/native/README.md), and a DOS installation of [Borland C++ 3.1](../../docs/decompilation.md#dos). The [command file](../../tools/period/dos/build.cmd) looks for these files under `DOS_KIT`.

| Folder | Required files |
| --- | --- |
| `BIN` | `BCC.EXE`, `TLINK.EXE`, `DPMI16BI.OVL`, `DPMILOAD.EXE`, `DPMIMEM.DLL` |
| `INCLUDE` | The compiler headers, including `SHARE.H` and `SYS/STAT.H` |
| `LIB` | `C0L.OBJ` and `CL.LIB` for preparing the private data, plus `OVERLAY.LIB` for the optional link |

The retail CD also uses **Turbo Assembler 3.1** for the [hunting sprites](sprite.asm). The build looks for `TASM.EXE` in the [optional file library kit](#optional-file-library) if configured, otherwise in `DOS_KIT/BIN`. Set `DOS_TASM` to the full path of a separate `TASM.EXE` to override that choice for sprites. The SDK uses its own assembler.

Replace `dos30` with `dos301` or `dosdemo` as needed.

```bat
mingw32-make -f MAKEFILE objects TARGET=dos30
```

This prepares the private data and compiles the game modules. A [small utility](../../tools/period/dos/text.c) built with Borland C checks the edition. It writes the text, names, starting scores, map coordinates, travel distances and hunting cursor from your copy as C literals in `a/inputs/dos30/ottext.h`. The retail headers also include the rafting courses. The installed game never runs.

To prepare the data once and build later without the disc, use these two steps in place of the `objects` command above.

```bat
mingw32-make -f MAKEFILE prepare TARGET=dos30
mingw32-make -f MAKEFILE objects TARGET=dos30 PREPARED=1
```

Choose a fresh `PERIOD_OUT` each time you repeat a stage. For example, add `PERIOD_OUT=a/second` to the next build. Keep `ASSET_DIR` unchanged to reuse the prepared header. Run preparation again if your header predates the hunting cursor or travel messages.

### Compare the C versions

The CD and demo check whether Windows is running. The CD also has two separate routines for drawing animals. The default build reproduces these routines in [assembly](../../docs/decompilation.md#where-assembly-is-used). To see how Borland compiles the same behavior in C, use a separate output folder.

```bat
mingw32-make -f MAKEFILE objects TARGET=dos301 DOS_C_COMPARE=1 PERIOD_OUT=local/c-test
```

This selects the C branch of [WindowsActive](startup.c) and, for the CD, [sprite.c](sprite.c). Substitute `dosdemo` to test the demo. With `DOSCALLS_KIT` empty, neither C comparison needs a separate assembler. The diskette game uses neither of these paths.

### Optional file library

The game uses two file loaders from the audio developer kit. One loads an instrument bank. The other lines up a driver in memory so that DOS can run it. To include these routines, put the following three files together in a private folder and set `DOSCALLS_KIT` to that folder in the same settings file. Leave the setting empty to compile just the game modules.

| File | Version used |
| --- | --- |
| `TASM.EXE` | Borland Turbo Assembler 3.1 for DOS |
| `DOSCALLS.ASM` | July 13, 1992 source in `DIGPUB33.ZIP` |
| `PROLOGUE.MAC` | 8086 macros from `THEAUDIO/REAL` in `DIGIMIDI.ZIP` |

The assembler reads the two SDK files unchanged. Using the macros packaged with `DIGPUB33.ZIP` produces different instructions.

### Prepare the sound interfaces

DigPak plays recorded sound. MIDPAK plays music. The game also needs the routines that call these drivers. Put the three [file library inputs](#optional-file-library) in `local/audio-original` and add two more files.

* Use [DIGPLAY.ASM](https://github.com/jratcliff63367/digpak/blob/b6e96f3e1f7e7b184d0a2bff12aede5a22dd565b/DIGPLAY.ASM) from the published DigPak sources.
* Use `MIDPAK.ASM` from `THEAUDIO/REAL` in the [1994 kit](https://archive.org/details/digimidi34).

Keep both folders private. Run this once from the project root in Git Bash or WSL. Choose a new output directory for each preparation.

```sh
bash tools/period/dos/audio.sh local/audio-original local/audio-early
```

The [preparation script](../../tools/period/dos/audio.sh) checks the four source files, selects the earlier calls and adapts the digital loader for both drivers. It leaves your originals alone. The [music startup call](midstart.inc) is part of this project. Set `DOSCALLS_KIT = local/audio-early` in `local/otwin.local.mk`. The DOS build runs Turbo Assembler and TLINK directly. The Bash step is separate and needs no game files.

### Build the Genus libraries

The game draws with five graphics libraries by Genus Microprogramming. The [genus folder](../genus/README.md) has assembly source for the parts the game uses. We reconstructed it from compiled code and it has no license, so read the note there first.

BUILD.CMD builds the libraries the first time you link a DOS game. To build them alone, set `DOS_MASM` to `ML.EXE` from Microsoft Macro Assembler 6.11c and run the following.

```bat
mingw32-make -f MAKEFILE genus
```

The step also uses Turbo Assembler 3.1 and Borland's `TLIB.EXE`. Set `DOS_TASM` and `DOS_TLIB` if they are outside `DOS_KIT/BIN`. The libraries go to `local/genus/`, where the link looks for them.

### Link the game

For an EXE, prepare the [sound interfaces](#prepare-the-sound-interfaces) and [build the Genus libraries](#build-the-genus-libraries). To use libraries from another folder, set `DOS_GX_KIT`. [BUILD.CMD](../../BUILD.CMD) handles the libraries and links the game if it finds the sound files. To run the same link from the command line, choose a fresh output folder.

```bat
mingw32-make -f MAKEFILE link TARGET=dos30 PERIOD_OUT=local/link-test
```

A successful link writes `local/link-test/dos30/OREGON.EXE`. [Compare it](../../tools/period/README.md#compare-the-results) with your original. A failed link leaves the missing names in `local/link-test/dos30/link/LINK.TXT`. That folder also holds the response file, map and any `PARTIAL.BIN` left by the linker.

Preparation saves the date from the original's overlay directory in `linkdate.txt`. The [command file](../../tools/period/dos/build.cmd) gives that date to the linker only. Your computer's clock stays unchanged. To use `PREPARED=1`, first repeat preparation if your private inputs lack the date file.

To investigate a missing library, run `link` with just the files you have. The two settings control which files the linker can use.

* With the [file library](#optional-file-library) configured, the [link script](../../tools/period/dos/link.bat) also assembles any `DIGPLAY.ASM` and `MIDPAK.ASM` supplied in `DOSCALLS_KIT`. The [reconstructed interfaces](#prepare-the-sound-interfaces) resolve all 19 sound and music calls. The two unmodified source files together leave three music calls unresolved.
* Set `DOS_GX_KIT` to a private folder containing other copies of the five Genus libraries. The build lists missing files and passes the ones it finds to TLINK. Leave the setting empty if you have none.

If you find original Genus libraries, the versions these games used are GX Kernel (`GX_CL.LIB`) 2.02, GX Effects (`FX_CL.LIB`) 2.03, GX Text (`TX_CL.LIB`) 2.03, GX Graphics (`GR_CL.LIB`) 2.01 and the PCX Toolkit (`PCX_CL.LIB`) 5.01. An older set can link without errors and still give a different program.

## Reading the code

DOS loads part of the game into memory at startup. Borland divides the rest into sections called **overlays** that the game loads as needed. Each has a table giving the starting position of each public function, in the order the functions were first declared. This is why some prototypes in the headers are in a different order from the code.

* In the [scroll bar](list.c), `TrackThumb` counts the visible rows but never uses the result. That leftover line is needed for the last two bytes.
* The CD and demo [check for Windows](startup.c) before loading the sound drivers.
* `pcxLibDisplay` reads a picture from the archive and draws it on the screen. `pcxLibVirtual` reads one into memory for later drawing. [genus.h](genus.h) describes the other graphics calls.
* Pace, rations, party status, trading and warnings call the library's string routines. The event code uses inline string operations. The [compiler options](../../tools/period/dos/compile.bat) that cause this are inferred.
* Some original mistakes are still here, such as a save dialog that can write one byte past its buffer. Comments mark the ones we found.
