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

Use the installed `OREGON.EXE`. The retail installers store it inside `OREGON.RED`. CorpusTool users can point directly at the executable in the extracted build folder. The demo runs from a separate folder on the 1995 hybrid CD.

| Target | Original | CorpusTool build | EXE bytes |
| --- | --- | --- | ---: |
| `dos30` | Deluxe 3.0, three 720 KiB diskettes | `oregon-trail-deluxe-dos-3-0` | 273,648 |
| `dos301` | Deluxe 3.0.1 CD | `oregon-trail-deluxe-dos-3-0-1` | 278,480 |
| `dosdemo` | Deluxe 3.0.1 demo, with `DEMO.GXL` | `oregon-trail-cd-1-1` under `DOSDEMO/OTDOSD` | 256,224 |

The date on a disc can be later than the program it contains. The retail 3.0.1 executable records April 15, 1993. The catalog dates this CD to its mastering on December 16, 1997. The demo records August 3, 1993. Sharing a version number does not make the demo interchangeable with the retail game.

## Identify, compile and compare

For a guided build, double-click [BUILD.CMD](../../BUILD.CMD) and select the installed `OREGON.EXE`. The guide identifies the edition and asks for the compiler, DOSBox-X and, for the retail CD, Turbo Assembler if needed. If the [sound kit](#prepare-the-sound-interfaces) is configured, it also builds the [graphics libraries](#build-the-genus-libraries), links the game and compares the EXE with your copy. Without the sound kit, it stops after compilation.

For the manual commands below, open a Windows command prompt in the repository root. Set your paths in `local/otwin.local.mk`. Make reads the older `a/otwin.local.mk` only if the first file is absent. These are the defaults. Leave spaces unquoted.

```make
DOS30_EXE := a/media/dos30/OREGON.EXE
DOS301_EXE := a/media/dos301/OREGON.EXE
DOSDEMO_EXE = $(CD11)/DOSDEMO/OTDOSD/OREGON.EXE
DOS_KIT := a/toolchains/bc31
DOSBOX := a/toolchains/dosbox-x/dosbox-x.exe
```

Use the SDL2 build of DOSBox-X and a DOS installation of [Borland C++ 3.1](../../docs/decompilation-metrics.md#which-borland-compiler-fits-dos-deluxe). The [command file](../../tools/period/dos/build.cmd) looks for these files under `DOS_KIT`.

| Folder | Required files |
| --- | --- |
| `BIN` | `BCC.EXE`, `TLINK.EXE`, `DPMI16BI.OVL`, `DPMILOAD.EXE`, `DPMIMEM.DLL` |
| `INCLUDE` | The compiler headers, including `SHARE.H` and `SYS/STAT.H` |
| `LIB` | `C0L.OBJ` and `CL.LIB` for preparing the private data, plus `OVERLAY.LIB` for the optional link |

The retail CD also uses **Turbo Assembler 3.1** for the [hunting sprites](sprite.asm). The build looks for `TASM.EXE` in the [optional file library kit](#optional-file-library) if configured, otherwise in `DOS_KIT/BIN`. Set `DOS_TASM` to the full path of a separate `TASM.EXE` to override that choice for sprites. The SDK uses its own assembler.

Start with the edition you have. Replace `dos30` with `dos301` or `dosdemo` on each line as needed.

```bat
mingw32-make -f MAKEFILE identify TARGET=dos30
mingw32-make -f MAKEFILE objects TARGET=dos30
mingw32-make -f MAKEFILE compare-objects TARGET=dos30
```

1. **Identify** checks the installed EXE against the [known SHA-256](../../tools/otmatch/dos/verify_dos.py). It reports the name and date recorded by the original linker. This optional check and the comparison use Python 3.10 or later.
2. **Objects** prepares the private data and compiles the game modules in separate DOSBox-X sessions. A [small utility](../../tools/period/dos/text.c) built with Borland C and TLINK checks the edition by size and CRC-32. It writes private text, names, the ten starting scores, map coordinates, travel distances and the hunting cursor as C literals in `a/inputs/dos30/ottext.h`. The retail headers also include the rafting courses. These are game data. The compiler gets the header, SDK and sources. The installed game never runs. No Python or PowerShell is involved in building.
3. **Compare-objects** reads the unlinked code under `a/period/dos30/objects` and the original EXE. It leaves both unchanged.

To prepare the data once and build later without the disc, use these two steps in place of the `objects` command above.

```bat
mingw32-make -f MAKEFILE prepare TARGET=dos30
mingw32-make -f MAKEFILE objects TARGET=dos30 PREPARED=1
```

Choose a fresh `PERIOD_OUT` each time you repeat a stage. For example, add `PERIOD_OUT=a/second` to both the next build and its comparison. Keep `ASSET_DIR` unchanged to reuse the prepared header. Run preparation again if your header predates the hunting cursor or travel messages.

### Compare the C versions

The CD and demo check whether Windows is running. The CD also has two separate routines for drawing animals. The default build reproduces these routines in [assembly](../../docs/decompilation-metrics.md#dos-assembly-and-c-comparisons). To see how Borland compiles the same behavior in C, use a separate output folder.

```bat
mingw32-make -f MAKEFILE objects TARGET=dos301 DOS_C_COMPARE=1 PERIOD_OUT=local/c-test
mingw32-make -f MAKEFILE compare-objects TARGET=dos301 PERIOD_OUT=local/c-test
```

This selects the C branch of [WindowsActive](startup.c) and, for the CD, [sprite.c](sprite.c). Substitute `dosdemo` to test the demo. With `DOSCALLS_KIT` empty, neither C comparison needs a separate assembler. The diskette game uses neither of these paths.

### Optional file library

The game uses two file loaders from the audio developer kit. One loads an instrument bank. The other lines up a driver in memory so that DOS can run it. To include these routines, put the following three files together in a private folder and set `DOSCALLS_KIT` to that folder in the same settings file. Leave the setting empty to compile just the game modules.

| File | Version used |
| --- | --- |
| `TASM.EXE` | Borland Turbo Assembler 3.1 for DOS |
| `DOSCALLS.ASM` | July 13, 1992 source in `DIGPUB33.ZIP` |
| `PROLOGUE.MAC` | 8086 macros from `THEAUDIO/REAL` in `DIGIMIDI.ZIP` |

Run the same `objects` and `compare-objects` commands. The assembler reads the two SDK files unchanged. Using the macros packaged with `DIGPUB33.ZIP` produces different instructions. The [library comparison](../../docs/decompilation-metrics.md#dos-file-library) explains how to identify the tested files and what the six remaining byte differences mean.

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

### Check a Genus library

This is only for people who find an original Genus library. The build does not need one.

You can check even one extracted library without running an installer or building the game. Put the files in a private folder and keep their original names. The game needs `GX_CL.LIB` 2.02, `GR_CL.LIB` 2.01, `PCX_CL.LIB` 5.01, `FX_CL.LIB` 2.03 and `TX_CL.LIB` 2.03.

If you have the original kit disks, start with `DISK.ID` on disk 1. The [Genus disk guide](../../docs/decompilation-metrics.md#which-genus-disks-are-worth-checking) lists the updates for each starting version. An installed library may be newer than the label on the disk.

Run this optional Python check from the repository root. Use the target and installed EXE for your edition.

```bat
python -B tools\otmatch\dos\compare_objects.py dos30 --original a\media\dos30\OREGON.EXE --genus-kit local\genus
```

For example, `GX_CL.LIB original 2.02 kit 2.01` means you have an earlier Kernel. `missing` means the folder lacks that file. `unknown` means the checker could not read the version reliably. It recognizes the [version routines used in these games](../../docs/decompilation-metrics.md#which-parts-of-the-genus-libraries-differ). Even when all five numbers agree, run the whole-file comparison after linking.

The checker also lists the [modules that differ](../../docs/decompilation-metrics.md#how-can-i-check-a-candidate-genus-library-before-linking). For example, `FXCM 529 bytes, need 598` identifies an older version of the mask routines. A module can have the right length and different instructions. The check excludes data and the address values TLINK supplies. It reports missing or ambiguous modules separately. An unrecognized object format gives `unknown`.

The last part checks calls and jumps between library modules. For example, `kit 23+0038, game 23+0055` means both point into row 23 of the program's directory. The routine starts 29 bytes later in the game. The [entry point comparison](../../docs/decompilation-metrics.md#how-can-i-check-a-candidate-genus-library-before-linking) explains which calls can be checked. This result is separate from the module count.

Some Kernel kits can contain both `gxCP` and `gxVC`. The checker looks for the module that defines `gxSetConvertPalette`. If the code agrees, it also checks that both calls in [ShowSplash](splash.c) reach the same entry point as the definition. The [Kernel comparison](../../docs/decompilation-metrics.md#what-changed-in-the-nine-kernel-modules-with-different-lengths) explains how to distinguish the revisions by their behavior.

### Try the DOS linker

For an EXE, prepare the [sound interfaces](#prepare-the-sound-interfaces) and [build the Genus libraries](#build-the-genus-libraries). To use libraries from another folder, set `DOS_GX_KIT`. [BUILD.CMD](../../BUILD.CMD) handles the libraries and links the game if it finds the sound files. To run the same link from the command line, choose a fresh output folder.

```bat
mingw32-make -f MAKEFILE link TARGET=dos30 PERIOD_OUT=local/link-test
mingw32-make -f MAKEFILE verify TARGET=dos30 PERIOD_OUT=local/link-test
```

A successful link writes `local/link-test/dos30/OREGON.EXE`. The comparison should report an exact match. A failed link leaves the missing names in `local/link-test/dos30/link/LINK.TXT`. That folder also holds the response file, map and any `PARTIAL.BIN` left by the linker.

Preparation saves the date from the original's overlay directory in `linkdate.txt`. The [command file](../../tools/period/dos/build.cmd) sets the date inside DOSBox-X for the link only and checks the date that DOS reports. Your computer's clock stays unchanged. To use `PREPARED=1`, first repeat preparation if your private inputs lack the date file.

To investigate a missing library, run `link` with just the files you have. The two settings control which files the linker can use.

* With the [file library](#optional-file-library) configured, the [link script](../../tools/period/dos/link.bat) also assembles any `DIGPLAY.ASM` and `MIDPAK.ASM` supplied in `DOSCALLS_KIT`. The [reconstructed interfaces](#prepare-the-sound-interfaces) resolve all 19 sound and music calls. The two unmodified source files together leave three music calls unresolved.
* Set `DOS_GX_KIT` to a private folder containing any of the [five Genus libraries](../../docs/decompilation-metrics.md#libraries-needed-for-the-link). The build lists missing files and passes the ones it finds to TLINK. Leave the setting empty if you have none.

The rebuilt libraries have the versions in the "Original" column. We first linked with an older set of Genus files. It resolves every call, but [three of its libraries are too old](../../docs/decompilation-metrics.md#linking-with-all-five-libraries) for a match.

| DOS toolkit | Large-model C file | Original | Older set |
| --- | --- | ---: | ---: |
| GX Kernel | `GX_CL.LIB` | **2.02** | 2.01 |
| GX Effects | `FX_CL.LIB` | **2.03** | 2.02 |
| GX Text | `TX_CL.LIB` | **2.03** | 2.02 |
| GX Graphics | `GR_CL.LIB` | 2.01 | 2.01 |
| PCX Programmer's Toolkit | `PCX_CL.LIB` | 5.01 | 5.01 |

The linker can use the compiled files alone. If you have [Genus installation disks](../../docs/decompilation-metrics.md#where-are-the-original-libraries-archived), check `DISK.ID` on disk 1 for the product and version. Look for a separate Kernel disk even if the box names only another toolkit. Without Effects and Text, the linker reports six missing effects functions and twelve missing text functions.

**Check the version of Graphics even if the link succeeds.** GX Graphics 2.00 resolves every call but leaves out two modules that the games include. The [hunting bullet example](../../docs/decompilation-metrics.md#why-does-the-hunting-bullet-bring-in-two-drawing-modules) shows how to tell the difference.

To check a full or partial link, run the following command after linking.

```bat
mingw32-make -f MAKEFILE compare-objects TARGET=dos30 PERIOD_OUT=local/link-test
```

With the TLINK map in the link folder, the comparison shows the [five library versions](../../docs/decompilation-metrics.md#which-parts-of-the-genus-libraries-differ) side by side. For example, `GX_CL.LIB original 2.02 linked 2.01` means the build used an older Kernel. An unknown version means the comparison could not identify the routine or read its version safely. Use `verify` to check every byte of the EXE.

The same command checks the audio and file interfaces. With the five libraries, all six calls to the game’s [memory routines](memory.c) reach the right functions. The different segment addresses leave two differing bytes per interface on diskette and in the demo, and four per interface on CD.

## What matches so far

**All three EXEs match, byte for byte.** That covers diskette 3.0, CD 3.0.1 and the demo. The graphics libraries come from the [assembly source](../genus/README.md) in this project.

The table below shows the result with the older Genus files instead. These are [whole-file comparisons](../../docs/decompilation-metrics.md#linking-with-all-five-libraries) of the unmodified linker output. In [DOSBox-X startup tests](../../docs/decompilation-metrics.md#dos-startup-tests), all three builds read the same title and high-score assets as the originals. We have not tested a full journey.

| Edition | Original bytes | Rebuilt bytes | Extra bytes |
| --- | ---: | ---: | ---: |
| Diskette 3.0 | 273,648 | 276,400 | 2,752 |
| CD 3.0.1 | 278,480 | 280,736 | 2,256 |
| Demo | 256,224 | 258,976 | 2,752 |

Counting the overlays and two resident modules, all 46 diskette modules, 47 CD modules and 42 demo modules have their original code size. These counts exclude the runtime and third-party libraries.

* In the [scroll bar](list.c), `TrackThumb` counts the visible rows but never uses the result. That leftover line accounts for the [last two missing bytes](../../docs/decompilation-metrics.md#how-we-found-the-missing-instruction).
* The CD and demo [check for Windows](startup.c) before loading the sound drivers. All 71 bytes of `WindowsActive` match in each edition.
* Both CD [sprite routines](sprite.asm) match, including their starting positions. `CopyHunt256` takes 280 bytes and `CopyHunt16` takes 532. The [instruction and behavior tests](../../docs/decompilation-metrics.md#dos-assembly-and-c-comparisons) explain why we kept both versions.

DOS loads part of the game into memory at startup. Borland divides the rest into sections called **overlays** that the game loads as needed. Each overlay has a table giving the starting position of each public function. The [order of the functions](../../docs/decompilation-metrics.md#why-declaration-order-matters) now agrees in all three games. A two-byte difference can move every later function and cause thousands of byte differences. The [comparison](../../tools/otmatch/dos/compare_objects.py) counts them all.

| Edition | Overlays compiled | Entry positions that agree / compiled | Unlinked code bytes | Differing bytes | In linker operands | Local call opcodes | Other |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 3.0 diskettes | 44 | 241 / 241 | 115,918 | 12,575 | 12,282 | 293 | 0 |
| 3.0.1 CD | 45 | 244 / 244 | 116,339 | 12,755 | 12,462 | 293 | 0 |
| 3.0.1 demo | 40 | 224 / 224 | 98,965 | 10,398 | 10,129 | 269 | 0 |

Two **resident game modules** are measured separately. They have no overlay entry table. Both match their original lengths in each game. All differing positions in these two modules fall in fields marked for the linker. The optional file library has its own comparison.

| Edition | Main program | Disk error handler | Differing bytes |
| --- | ---: | ---: | ---: |
| 3.0 diskettes | 999 | 593 | 329 |
| 3.0.1 CD | 1,395 | 593 | 388 |
| 3.0.1 demo | 697 | 593 | 271 |

Borland marks addresses for the linker with records called `FIXUPP`. A difference in one of those fields still counts. For a call within a module, the linker can also change the instruction that makes the call. The comparison checks that both forms reach the same entry before counting that change separately.

The [address checks](../../docs/decompilation-metrics.md#dos-deluxe) cover calls, callbacks and shared variables in modules whose layouts agree. All of them now do. No conflicts remain among the addresses checked.

The [Genus interface notes](../../docs/decompilation-metrics.md#identifying-genus-calls) help explain the calls in the game. For example, `pcxLibDisplay` reads a picture from the archive and draws it on the screen. `pcxLibVirtual` reads one into memory for later drawing. The [picture and text notes](../../docs/decompilation-metrics.md#how-the-game-stores-pictures-and-text) explain why images and sprites have different types and when they share pixels. The [audio tests](../../docs/decompilation-metrics.md#linking-without-the-sound-and-graphics-kits) show why a later sound kit changes the EXE even when it supplies most of the same functions.

The comparison also checks the private data against the original. All 751 checked data pointers across the three editions lead to the expected positions.

The [compiler options](../../tools/period/dos/compile.bat) are inferred. Pace, rations, party status, trading and warnings call the library string routines. The event code uses inline string operations. The [source notes](../../docs/recovery/source-hygiene.md#borland-c-for-dos-deluxe) explain warnings about unused values, interrupt parameters, the title menu and two unreachable returns.

**Only the whole-file check counts as a match.** `mingw32-make -f MAKEFILE verify TARGET=dos30` expects a separately linked `a/period/dos30/OREGON.EXE` and compares the header, resident code, relocations and overlays. Use the same `PERIOD_OUT` as the build if you chose a different output folder.
