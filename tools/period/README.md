# Build with the original compilers and linkers

Start here to see what Visual C++ 4.0, Borland C++ and Apple's MPW produce from the recovered source. GNU Make selects a platform. Windows command files or Git Bash prepare the inputs and start the original tools. **No Python or PowerShell runs in these builds.** A small [simulated PC](dos/native/README.md) and a [simulated Mac](mac/native/README.md) let the old tools run on a modern computer. The build compiles both from source with `gcc`.

This is a reconstructed build procedure. The original MECC build scripts have not been recovered. Check the complete output against your original files [after building](#compare-the-results).

## Guided build

Double-click [BUILD.CMD](../../BUILD.CMD) in the repository root. Paste a file path at the prompt or drag the original file onto the script. From a Windows command prompt, you can also run the commands below. The first identifies a file without starting a build. The second identifies it and continues.

```bat
BUILD.CMD --identify
BUILD.CMD
```

The guide reads the file with Windows CertUtil and compares its SHA-256 with the [known editions](editions.txt). It never starts the original game. Several editions use the name `OREGON.EXE`. The Windows 3.1 files are identical on CDs 1.1 and 1.2, so either disc gives the same result.

| Choose this file | What happens next |
| --- | --- |
| Windows 95 `Oregon32.exe` | The guide checks `OREGON32.DLL`, finds Visual C++ 4.0 and the period runtime, then supplies the [original dates](#reproduce-the-win95-dates). |
| Windows 3.1 `OREGON.EXE` | The guide checks `OREGONSP.DLL` and looks for the [Visual C++ and Borland kits](#windows), including the DOS IDE. |
| Either Windows game DLL | Only the selected DLL is built and compared. |
| DOS Deluxe installed `OREGON.EXE` | The [DOS tools](../../src/otdos/README.md#compile-and-link) compile the diskette, retail CD or demo modules. For the retail CD the guide also locates Turbo Assembler 3.1. With the [sound kit](../../src/otdos/README.md#prepare-the-sound-interfaces) configured, the guide builds the [graphics libraries](../../src/genus/README.md), then links and compares the EXE. |
| Mac application resource fork | Select the application file under `Macintosh/resource` in an extracted copy, or under the first disk’s `resource` folder. This fork contains the program. Its data fork is empty. All [four MPW kit folders](#macintosh) are needed. |

Identification works with the standard Windows tools. To continue with a build, install MinGW-w64, which supplies GNU Make and `gcc`. If `mingw32-make.exe` is missing from PATH, the guide asks where you installed it. You can paste the path to the file or its folder.

The guide asks for any missing tools for your edition. It checks for required files in each kit and lets you correct an incomplete path. These checks cannot confirm the version of every tool.

Paste paths as they appear in Explorer, including spaces. Use paths without dollar signs. Press Enter at a required prompt to cancel. If a Windows DLL is in a different folder, the guide asks for its location. Use the matching DLL from the same edition.

For the Macintosh versions the guide [simulates the Mac](mac/native/README.md) that saved them. Diskettes 1.0 and 1.2 and the demo each need something from another disk for a full match. The guide asks for it, and you can press Enter to build without it.

The guide reads tool paths from `local/otwin.local.mk` if present, otherwise from `a/otwin.local.mk`. You can skip both files. Paths entered at prompts last only for that run. The script creates a fresh folder under `local/builds/` with the extracted inputs, compiler log and output. No previous output is reused. A successful compilation can still leave differences. The guide compares the entire file and reports any mismatch.

## Choose a game

For unattended builds, run GNU Make from the repository root and [set your paths](../../src/README.MD#tool-paths) in `local/otwin.local.mk` or the older `a/otwin.local.mk`. You only need the tools for the target you select.

| Run after `mingw32-make -f MAKEFILE` | Original input | Output under `a/period/` |
| --- | --- | --- |
| `TARGET=win32` (default) | Both files from `OTWIN32` | `win32/OREGON32.EXE` and `win32/OREGON32.DLL` |
| `TARGET=win16` | Both files from `OTWIN` | `win16/exe/OREGON.EXE` and `win16/dll/OREGONSP.DLL` |
| `TARGET=mac` | Raw CD application resource fork in `MAC_FORK` | `mac/mpw-*/` |
| `TARGET=mac10`, `mac12` or `mac13` | Set the corresponding `MAC10_FORK`, `MAC12_FORK` or `MAC13_FORK` | `mac10/mpw-*/`, `mac12/mpw-*/` or `mac13/mpw-*/` |
| `TARGET=cd11` | [1995 disc layout](#the-1995-cd) under `CD11` | `cd11/win16/` and `cd11/mac/` |
| `objects TARGET=dos30`, `dos301` or `dosdemo` | Installed DOS `OREGON.EXE` for the [selected edition](../../src/otdos/README.md#choose-the-original) | The edition’s `objects/` folder |
| `link TARGET=dos30`, `dos301` or `dosdemo` | Same installed EXE, the sound kit and the [graphics libraries](../../src/otdos/README.md#link-the-game) | Fresh objects, a `link/` folder with the linker report and, if all calls resolve, `OREGON.EXE`. The default DOS target also runs this link. |

Use `TARGET=win16-dll` or `TARGET=win32-dll` for one DLL. Use `all` for the three reference CD platforms. Set `PERIOD_OUT` to change the output folder. The Windows builds reuse their output folders, so choose a new folder for a clean comparison. A successful link does not certify a byte match or a gameplay test.

For [DOS Deluxe](../../src/otdos/README.md), the `objects` target compiles the recovered modules. The retail CD uses Turbo Assembler 3.1 for [two hunting routines](../../src/otdos/sprite.asm). Set `DOS_TASM` to its executable if it is outside the compiler or SDK folder. Use `DOS_C_COMPARE=1` to build the [C versions](../../src/otdos/README.md#compare-the-c-versions) of the sprites and Windows check. With [the optional SDK files](../../src/otdos/README.md#optional-file-library) it also assembles `DOSCALLS.OBJ` using Turbo Assembler 3.1. With `DOSCALLS_KIT` set, the guide builds the [graphics libraries](../../src/genus/README.md) if they are missing, assembles the [sound interfaces](../../src/otdos/README.md#prepare-the-sound-interfaces), runs TLINK 5.1 and compares the result. With an incomplete set, use `link` to see which calls remain unresolved. The linker keeps partial files in the diagnostic folder.

### Where private files go

Git ignores both `a/` and `local/` at the repository root. To keep extracted inputs and build results under `local/` with the manual commands, put these two lines in your settings file. You can also pass the settings on the Make command line.

```make
ASSET_DIR := local/inputs
PERIOD_OUT := local/period
```

## Prepare private inputs once

By default Make reads your media every time. To keep the original game files out of the compiler and linker stages, run these commands separately. Use the same target on both lines.

```bat
mingw32-make -f MAKEFILE prepare TARGET=win32
mingw32-make -f MAKEFILE TARGET=win32 PREPARED=1
```

The first command extracts the data into `a/inputs/win32`. The second reads those files and builds from the current source. It works with the disc removed. You can edit the source and repeat the second command without unpacking anything again. You still need the original files for the final comparison. A new `PERIOD_OUT` gives you a clean build without disturbing prepared inputs.

- For Windows, [preparation](prepare.cmd) saves the game and library resources as `game.res` and `library.res`, and each interface string as a separate file in `text`. Some strings contain embedded zeros. The linker never sees the original EXE or DLL.
- For DOS Deluxe, run `prepare TARGET=dos30` followed by `objects TARGET=dos30 PREPARED=1`, substituting the desired edition. A [Borland C utility](dos/text.c) reads the private messages, names, initial scores, route and rafting tables and the hunting cursor from the installed EXE. It saves the original link date separately as `linkdate.txt` for the optional link. The game compiler sees only the prepared header, sources and SDK. Use a new `PERIOD_OUT` each time you repeat a stage.
- For Macintosh, [preparation](mac/prepare.sh) saves artwork and dialogs as Rez source, along with the messages, palette and button graphics used by the C code. MPW compiles fresh code on every build. For `mac12` and `mac13`, run `prepare` again if the build asks you to refresh the About dialog inputs. Older copies of `extras.r` still contain color tables or dialog extensions that Rez now builds from source.
- Each edition has its own directory. CD 1.1 uses `a/inputs/cd11/win16` and `a/inputs/cd11/mac`. To keep multiple pressings side by side, use the same `ASSET_DIR` on both commands, for example `ASSET_DIR=a/inputs/1996`. Keep all extracted data private. If you switch editions or preparation fails, run preparation again before reusing that directory.

Preparation sets each Win95 resource copy’s modification time to the time recorded in the original resource directory. It also saves the link and export dates as seconds since 1970 in `library.utc` and `game.utc`. The DLL has no exports, so its second value is zero. Keep these files together and preserve modification times when copying them. If you prepared the inputs before the date files were added, run preparation once more.

VC4 always reads its clock. The [clock launcher](#reproduce-the-win95-dates) supplies a separate time for each step. The Win16 compiler reads file dates directly. Before compiling, [dates.c](win16/dates.c) restores the recorded times on staged source and header copies. Neither workflow changes repository sources, original media, installed tools or the system clock.

## Windows

Both builds use Visual C++ 4.0 to compile small C utilities for local resource extraction and [message expansion](messages.c). Put `BIN`, `INCLUDE` and `LIB` under `VC4`. The default input directories are `Sample/Oregon Trail CD/OTWIN32` and `Sample/Oregon Trail CD/OTWIN`. You can override them with `WIN32_MEDIA` and `WIN16_MEDIA`.

**Windows 95** uses [CL and LINK](win32/build.cmd) from the VC4 kit. The [source list](win32/sources.txt) sets the compilation groups and object order. CL tells the linker which standard libraries to load. LINK takes the objects in that order, with no `/ORDER` file or list of function addresses. LINK produces `OREGON.EXE` because the CD export directory uses that name. The build makes an identical copy named `OREGON32.EXE`.

VC4 LINK 3.00.5270 uses the sorting function in its own `MSVCRT40.DLL`. The modern Windows compatibility DLL orders the game imports differently. Supply a period copy beside `LINK.EXE` in your private kit, or set this one extra line in your settings file.

```make
VC4_CRT := a/toolchains/runtime/MSVCRT40.DLL
```

With this setting, the command file places the linker, CVTRES, MSPDB40 and the supplied runtime together in the output folder’s `host` subdirectory. Your system DLLs and installed compiler stay untouched. The measured build used Microsoft version 4.10.6038, SHA-256 `ab55a2de2b6faf3daacd3e69473d385ceaead8033f7c79beb6bbf802f230f030`. Expect three C4700 warnings in `log.cpp`, `title.cpp` and `init_hunt_dialog_callback.cpp`. The same reads occur in the CD executable.

**Windows 3.1** uses [both Borland kits](../../src/README.MD#windows-31). The [command files](win16/build.cmd) compile the DLL with Borland 5 BCC and link it with TLINK 5.1 from Borland 3.1. Borland 5 RLINK binds the resources in both files. The DOS tools run without a window. The [decompilation guide](../../docs/decompilation.md#windows-31) explains why both are needed. The direct build needs only the two Win16 media files.

For the exact EXE, put the DOS version of Borland C++ 3.1 `BC.EXE` in `BC31_BIN` or set its path in your settings file.

```make
BC31_IDE := a/toolchains/bc31/BIN/BC.EXE
```

Borland’s stock `IMPORT.LIB` resolves both selector imports. No separate import library needs to be generated.

The [project writer](win16/ide.c) prepares `OREGON.PRJ` with the names and order of the [33 source files](win16/modules.txt) and the compiler settings. `BC /b` compiles and links them. The build expands private messages, converts source copies to DOS line endings and stages `constant.h` under both spellings recorded by Borland. The source files already have their final layout. The build does not combine fragments or edit compiler output.

Use `TARGET=win16 COMPILER=bc31ide` to require the IDE. Without the IDE the default uses BCC and TLINK. You can also select that route with `COMPILER=bc31`. BCC adds 33 duplicate filenames to the debug information. The IDE saves 371 bytes. Use a new output directory when switching compilers.

### Reproduce the Win95 dates

VC4 uses the current time even if you change the dates of its input files. The build therefore starts CVTRES and LINK through a small [clock launcher](win32/clock.c), which VC4 compiles first. CVTRES gets the modification time of each prepared `.res` copy. LINK and the librarian it starts get the two times in the matching `.utc` file. Only those processes see the supplied date. Your computer's clock and the tools on disk stay unchanged. VC4 CL, CVTRES, LIB and LINK write all game objects, exports and final images.

No setting is needed. The launcher runs on 64-bit Windows 11 and was tested on build 26300. Security software may question it because it starts each tool as a debugger does.

Run the [two preparation and build commands](#prepare-private-inputs-once). To try a different conversion time, change only the prepared `.res` file's date between commands. Repeating preparation restores the recorded dates.

## Macintosh

### Find the Mac application

Classic Mac files have two parts, called forks. In these games the **resource fork** contains the whole application, and the ordinary data fork is empty. If you copied a file to Windows and got zero bytes, go back to the Mac disk and export its resource fork with a tool that understands HFS. Keep the raw fork, without a MacBinary or AppleDouble wrapper.

| Setting | File on your media |
| --- | --- |
| `MAC_FORK` | `Oregon Trail CD`, at the top level of the disc |
| `MAC10_FORK` | `OREGON TRAIL/OREGON TRAIL` on diskette 1.0 |
| `MAC12_FORK` | `Oregon Trail` on disk 1 of the 1.2 set |
| `MAC13_FORK` | `MECC Demos/MECC Products/Trails/Oregon Trail` on the 1995 CD |

### Apple's tools

Apple's tools come from two discs: [E.T.O. 13](https://archive.org/details/compiler-e.t.o.-mpw-tools-bundle-1993-mac-68k) from December 1993, which has MPW 3.2.3, and the [MPW 3.0 and 3.1 CD](https://archive.org/details/apple-mac-mpw-3.0-3.1). On the second one, use the `MPW 3.1` folder. Extract the files with a tool that keeps resource forks. Save a resource fork as `.rsrc` and a data fork as `.data`, both without a wrapper. Headers and libraries are data forks under their own names. Keep their Mac line endings.

| Folder | Contents |
| --- | --- |
| `MPW_KIT` | From E.T.O. 13: `C.rsrc` (this is MPW C 3.2.4), `Asm.rsrc`, `Asm.data` and `Rez.rsrc` from the MPW 3.2.3 `Tools` folder, and `ToolServer.rsrc` from ToolServer 1.1.1. From `Interfaces/CIncludes`, the headers in the first list below. |
| `MPW_LINK_KIT` | From the same `Tools` folder, both forks of Link 3.2.3 and Lib 3.2.2: `Link.rsrc`, `Link.data`, `Lib.rsrc` and `Lib.data` |
| `MPW_CONTROLS` | From MPW 3.1: `C.rsrc` and the headers `Types.h`, `Quickdraw.h`, `Controls.h`, `Memory.h`, `OSUtils.h` and `Resources.h`. Add a copy of the same `ToolServer.rsrc`. The diskettes and demo also need the second list below. |
| `MPW_LIBS` | From MPW 3.2.3 `Libraries`: `Runtime.o` and `Interface.o`, renamed `Runtime323.o` and `Interface323.o`. From MPW 3.1: `Runtime.o`, `Interface.o` and `CInterface.o`, renamed `Runtime310.o`, `Interface310.o` and `CInterface310.o`. From MacApp 3.0.1 on E.T.O. 13: `MacApp.lib` in `Libraries/.NoDebug Files`. The diskettes and demo also need MPW 3.1's `CRuntime.o` as `CRuntime310.o`. |

The two compilers are both called `C`, so keep the folders apart.

1. **Headers for `MPW_KIT`:** Aliases, AppleEvents, AppleTalk, Controls, Desk, Dialogs, DiskInit, EPPC, Errors, Events, Files, Fonts, GestaltEqu, Lists, Memory, Menus, Notification, OSEvents, OSUtils, Palettes, Power, PPCToolBox, Processes, QDOffscreen, Quickdraw, Resources, Retrace, Scrap, SegLoad, Sound, StandardFile, TextEdit, ToolUtils, Traps, Types and Windows.
2. **Extra headers in `MPW_CONTROLS` for the diskettes and demo:**
   - From MPW 3.1: AppleTalk, Dialogs, DiskInit, Errors, Events, Files, Fonts, Lists, Menus, OSEvents, Palettes, QDOffscreen, Retrace, Scrap, SegLoad, Sound, TextEdit, ToolUtils and Windows.
   - From MPW 3.2.3, with `323` before the extension as in `Files323.h`: Aliases, AppleEvents, AppleTalk, Desk, EPPC, Files, GestaltEqu, Lists, Memory, Notification, OSUtils, PPCToolBox, Power, Processes, QDOffscreen, StandardFile, Traps and Types. Add the Pascal interfaces `Memory323.p` and `Retrace323.p`.

### How the Mac build runs

All the Macintosh versions build directly on Windows. **The four CDs and diskette 1.0 match the originals byte for byte.** Diskette 1.2 and the demo match too, but with [some saved memory addresses copied](mac/native/README.md#the-copied-addresses) from the originals.

The first build compiles a [small simulated Mac](mac/native/README.md) with the `gcc` that comes with `mingw32-make`. You also need [Git for Windows](https://gitforwindows.org/) for its Bash and GNU awk. Set `GIT_BASH` or `HOST_CC` if either is installed elsewhere.

| Target | Extra settings for a full match |
| --- | --- |
| `mac` | None. Keep the resource forks from the disc in their original folders. |
| `mac10` | `MAC10_HFS`, the diskette 1.0 image, and `MAC10_COLOR`, the resource fork of *Oregon Color* from diskette 1.2 or the demo |
| `mac12` and `mac13` | `MAC10_HFS`, the diskette 1.0 image. The build takes a trace of Apple's Finder from it. |

Set `MPW_STATE=` to nothing for the ordinary build. The game is the same, but some details that the Mac saved in the file differ.

MPW C compiles the game, MPW Asm assembles the documented routines, and Apple Link resolves the program and controls. The build also compiles two small MPW tools. [Tables](mac/tables.c) reads the C lookup tables and button artwork and writes the data declarations for the assembler. [MakeList](mac/make_list.c) calls MacApp to build the empty list callback. Rez packages the resources. Keep the resulting resource fork when copying to a classic Mac.

Diskette 1.2 and demo 1.3 share the [About, personalization and startup layouts](../../src/otmac12/about.r). Rez combines them with eight private labels from `captions.r` to build `AboutItems.rsrc`. Each dialog has an item list, two color tables and a [dialog extension](../../docs/file-formats.md#dialog-boxes-on-macintosh). Rez includes these 12 resources in the order used by that edition. Only the version label differs between the two sets. The finished game still consists of `Trail.rsrc` and `Trail.data`.

### Update the application in stages

The ordinary build uses one Rez pass. With a settings file, [Rez updates the application in stages](mac/stages/passes.sh), which reproduces the original order of the resources, their directory entries and their names. The last stage repeats what each edition went through at the end.

- **CD:** [removes six sound effects](mac/stages/sound.sh) that the diskette game kept in the application and the CD has in a separate file.
- **Diskette 1.0:** [starts the rebuilt game](mac/stages/personalize.sh), which asks for the owner's name and saves it. The name comes from your prepared copy. Keep the inputs and output private.
- **Diskette 1.2 and the demo:** opens and saves the finished application once more, as an editor would.

For diskette 1.0 each `mpw-*` folder also has a private `FirstUse` folder with the application as Rez left it, before the name was entered. To run it under System 6, transfer `Trail.rsrc`, the empty `Trail.data` and the Finder information in `Finder.dat` to a single file called `OREGON TRAIL` on a writable Mac disk.

### Finder information

The [preparation step](mac/prepare.sh) creates a private file called `Finder.dat`. Its contents tell the Mac what kind of application to create. Its modification time supplies the simulated Mac's clock. Keep that date when copying prepared inputs. The default properties come from the original volume catalogs.

If you have the original disk image as well as the raw fork, you can also recover the current Finder icon position and extended file information. The [catalog reader](mac/catalog.sh) accepts uncompressed classic HFS images and the hybrid CD images with 2,048-byte sectors. It uses the catalog alone and checks the type, creator, flags, date and fork length.

| Target | Optional image setting | Image to use |
| --- | --- | --- |
| `mac` or the Mac part of `cd11` | `MAC_HFS` | Matching CD image |
| `mac10` | `MAC10_HFS` | 1.0 disk image |
| `mac12` | `MAC12_HFS` | Disk 1 of the 1.2 set |
| `mac13` | `MAC13_HFS` | CD containing the demo |

The Mac saved a copy of the file's properties when it last updated the resources. The icon moved later on the CDs and on diskette 1.2, so a build with a settings file also uses `MAC_ICONS=1`. For 1.2 and the demo this reads the position from the application, where it was saved twice. For the CDs the [layout calculation](mac/icons.sh) works it out from the saved positions of other icons on the same disc.

Use the copy of `Oregon Trail CD` at the top level of the disc. Keep the raw resource forks of `On-line User’s Guide`, `License Information` and `MECC Reader Help` beside it, and `Oregon Sound 5` in the `Oregon Data` folder.

- **1995** needs no other files.
- **1996 and 1997** also use `Oregon Trail II`, `Africa Trail`, `MathMunchers DELUXE` and `MayaQuest` in `MECC Demos`.
- **1999** also uses `Installer` beside the game and five files in `Ereg/Mac`. Keep `Cyber Patrol - FREE Trial!`, `Install AOL`, `Install AOL - FREE Trial!`, `Install Cyber Patrol` and `Register Startup`. You do not need to run them.

### The 1995 CD

This disc holds the Windows 3.1 game, the full Mac game and the Mac demo. `TARGET=cd11` builds the first two. Build the demo with `mac13`. Put these files under the folder in `CD11`. The empty data file is intentional.

```text
OTWIN/OREGON.EXE
OTWIN/OREGONSP.DLL
Macintosh/data/Oregon Trail CD
Macintosh/resource/Oregon Trail CD
```

## Build with period emulators

The builds above run the Borland and Apple tools in two small simulators that this repository compiles for itself. As a proof of concept, the same tools can also run in established emulators of the period's computers. This route is slower and needs more setup. Use it to confirm the results independently of our simulators.

Set `EMULATED=1` before a guided build, or add it to a Make command.

```bat
set EMULATED=1
BUILD.CMD
```

```bat
mingw32-make -f MAKEFILE TARGET=win16 COMPILER=bc31ide EMULATED=1
```

Windows 95 has no such route, because Visual C++ 4.0 already runs directly on Windows 11.

### DOS and Windows 3.1 in DOSBox-X

[DOSBox-X](https://dosbox-x.com/) runs Borland's DOS tools in place of the simulated PC. Set `DOSBOX` to its program, or let the guide ask for it.

```make
DOSBOX := a/toolchains/dosbox-x/dosbox-x.exe
```

A [short C program](dos/dosbox.c) starts DOSBox-X once for each tool, without a window. It gives the emulator the working folder as drive C and a settings file of its own. Where the link date matters, it sets the date inside the emulator with the DOS `date` command and checks that DOS accepted it. The command files, response files and tools are the same ones as in the ordinary build.

**Every game file matches the original byte for byte:** the three DOS games and both Windows 3.1 files, including the EXE that Borland's editor builds. The graphics libraries build this way too, and DOS 3.0 linked against them still matches. These results are from DOSBox-X 2026.10.01, the 64-bit SDL2 build. Each game takes a few minutes.

### Macintosh on an emulated Mac

With `EMULATED=1` a Macintosh build also writes `Trail.dsk` in its output folder. It is a 20 MB Macintosh disk holding Apple's tools from your kits, the prepared sources and [a script](mac/emulated.sh) of the commands that the build gave those tools. On a Mac, Apple's ToolServer runs the script, so the same compilers, assembler, linker and Rez build the game again on Apple's own system software.

1. Add `Trail.dsk` to an emulated Macintosh as a second hard disk. The Mac needs System 7 and 16 MB of memory. The image is one Macintosh volume without a partition map. An emulator of the disk hardware itself, such as MAME, needs a partitioned disk with a driver in front of the volume.
2. Start the Mac. Select ToolServer on the Trail disk, choose Get Info from the File menu and set its preferred memory size to 8,192 K. With the 1,536 K it comes with, Apple's C runs out of memory on the largest source file.
3. Open ToolServer. It runs the [StartupTS](mac/StartupTS) script beside it, which runs `Build`, and quits when the build ends. Nothing has to be typed. A Macintosh IIci takes about six minutes.
4. Shut the Mac down, so that it finishes writing the disk.
5. On Windows, copy the result from the disk and compare it with your original.

```bat
local\mps.exe --read-folder local\period\mac\Trail.dsk Results local\period\mac\emulated
local\mps.exe --compare "D:\Macintosh\resource\Oregon Trail CD" local\period\mac\emulated\Trail.rsrc
```

The first command also copies `Build.log`, with everything the tools printed. It ends with `Build status 0` after a complete build. The second compares the two files [one resource at a time](mac/native/compare.c), then counts the bytes that differ in the rest of the file.

**This route does not give a byte-identical file.** The Macintosh setup that saved each original has not been worked out in emulation. What the emulated Mac builds is the same game except for four bytes of code. All four builds below ran to the end on MAME 0.242's Macintosh IIci with System 7.1 and 16 MB of memory. There ToolServer started in place of Finder with its memory already set, so steps 2 and 3 were not done by hand.

| Edition | Resources | Identical to the original | Bytes that differ in the whole file |
| --- | --- | --- | --- |
| CD (1997) | 423 | 422 | 917 |
| Diskette 1.0 | 395 | 394 | 788 |
| Diskette 1.2 | 415 | 414 | 799 |
| Demo 1.3 | 415 | 414 | 876 |

- **Four bytes of code.** In each edition one resource differs: the `Raft` code segment, in the last digit of four decimal constants that position things on the rafting screen. Apple's C leaves the conversion of such constants to the Mac's own arithmetic, and this Mac rounded them one step lower, a change of about one part in 10<sup>19</sup>. We have not found out why. This Mac has a floating-point chip, and one without it may round as the originals do. That is untested.
- **Everything else in every resource matches:** the other code, the artwork, sounds, text and dialogs, with their types, numbers, names and attributes.
- **The other bytes are bookkeeping.** They lie in the file's header and resource map: the order in which the resources are listed, and details that the saving Mac left in the file. The game loads the same resources either way. The [ordinary build](#how-the-mac-build-runs) with `MPW_STATE=` differs from the originals in the same places.

The emulated Mac and the simulated Mac agree closely. Apart from the four constants, the two files differ only in 13 or 14 bytes of the header, and their resource maps are identical. None of these builds has been play-tested.

## Compare the results

[BUILD.CMD](../../BUILD.CMD) compares every file for you. After a command-line build, compare the output with your original yourself. Windows reports each byte that differs:

```bat
fc /b "Sample\Oregon Trail CD\OTWIN32\Oregon32.exe" a\period\win32\OREGON32.EXE
```

You can also check the SHA-256 against the [known editions](editions.txt):

```bat
certutil -hashfile a\period\win32\OREGON32.EXE SHA256
```

For a Mac game, compare `Trail.rsrc` with the original resource fork. `Trail.data` should be empty. A successful build does not mean that the file matches, so always compare the whole file.
