# Build with the original compilers and linkers

Start here to see what the development tools of the period produce from the recovered source. GNU Make selects a platform. Windows command files or Git Bash prepare the inputs and start the original tools. **No Python or PowerShell runs in these builds.** A small [simulated PC](dos/native/README.md) and a [simulated Mac](mac/native/README.md) let the old tools run on a modern computer. The build compiles both from source with `gcc`.

This is a reconstructed build procedure. The original MECC build scripts have not been recovered. Check the complete output against your original files [after building](#compare-the-results). Earlier reconstructions that used modern layout tools are excluded from the counts below.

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
| DOS Deluxe installed `OREGON.EXE` | The [DOS tools](../../src/otdos/README.md#identify-compile-and-compare) compile the diskette, retail CD or demo modules. For the retail CD the guide also locates Turbo Assembler 3.1. With the [sound kit](../../src/otdos/README.md#prepare-the-sound-interfaces) configured, the guide builds the [graphics libraries](../../src/genus/README.md), then links and compares the EXE. |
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
| `TARGET=cd11` | [1995 disc layout](../../docs/recovery/mac-diskette.md#cd-11) under `CD11` | `cd11/win16/` and `cd11/mac/` |
| `objects TARGET=dos30`, `dos301` or `dosdemo` | Installed DOS `OREGON.EXE` for the [selected edition](../../src/otdos/README.md#choose-the-original) | The edition’s `objects/` folder |
| `link TARGET=dos30`, `dos301` or `dosdemo` | Same installed EXE, the sound kit and the [graphics libraries](../../src/otdos/README.md#try-the-dos-linker) | Fresh objects, a `link/` folder with the linker report and, if all calls resolve, `OREGON.EXE`. The default DOS target also runs this link. |

Use `TARGET=win16-dll` or `TARGET=win32-dll` for one DLL. Use `all` for the three reference CD platforms. Set `PERIOD_OUT` to change the output folder. The Windows builds reuse their output folders, so choose a new folder for a clean comparison. A successful link does not certify a byte match or a gameplay test.

For [DOS Deluxe](../../src/otdos/README.md), the `objects` target compiles the recovered modules. The retail CD uses Turbo Assembler 3.1 for [two hunting routines](../../src/otdos/sprite.asm). Set `DOS_TASM` to its executable if it is outside the compiler or SDK folder. Use `DOS_C_COMPARE=1` to build the [C versions](../../src/otdos/README.md#compare-the-c-versions) of the sprites and Windows check. With [the optional SDK files](../../src/otdos/README.md#optional-file-library) it also assembles `DOSCALLS.OBJ` using Turbo Assembler 3.1. Use `compare-objects` with the same target to inspect them. With `DOSCALLS_KIT` set, the guide builds the [graphics libraries](../../src/genus/README.md) if they are missing, assembles the [sound interfaces](../../src/otdos/README.md#prepare-the-sound-interfaces), runs TLINK 5.1 and compares the result. With an incomplete set, use `link` to see which calls remain unresolved. The linker keeps partial files in the diagnostic folder.

### Where private files go

Git ignores both `a/` and `local/` at the repository root. To keep extracted inputs and build results under `local/` with the manual commands, put these two lines in your settings file. You can also pass the settings on the Make command line. Use the same `PERIOD_OUT` when verifying.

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

With this setting, the command file places the linker, CVTRES, MSPDB40 and the supplied runtime together in the output folder’s `host` subdirectory. Your system DLLs and installed compiler stay untouched. The measured build used Microsoft version 4.10.6038, SHA-256 `ab55a2de2b6faf3daacd3e69473d385ceaead8033f7c79beb6bbf802f230f030`. See [how the build was verified](../../docs/decompilation-metrics.md#windows-95). Expect [three C4700 warnings](../../docs/recovery/source-hygiene.md#visual-c-40) in `log.cpp`, `title.cpp` and `init_hunt_dialog_callback.cpp`. The same reads occur in the CD executable.

**Windows 3.1** uses [both Borland kits](../../src/README.MD#windows-31). The [command files](win16/build.cmd) compile the DLL with Borland 5 BCC and link it with TLINK 5.1 from Borland 3.1. Borland 5 RLINK binds the resources in both files. The DOS tools run without a window. The [compiler and debugger comparison](../../docs/decompilation-metrics.md#which-compiler-and-operating-system) explains what we know about the original build environment. The direct build needs only the two Win16 media files.

For the exact EXE, put the DOS version of Borland C++ 3.1 `BC.EXE` in `BC31_BIN` or set its path in your settings file.

```make
BC31_IDE := a/toolchains/bc31/BIN/BC.EXE
```

Borland’s stock `IMPORT.LIB` resolves both [selector imports](../../docs/decompilation-metrics.md#how-the-graphics-code-crosses-a-segment-boundary). No separate import library needs to be generated.

The [project writer](win16/ide.c) prepares `OREGON.PRJ` with the names and order of the [33 source files](win16/modules.txt) and the compiler settings. `BC /b` compiles and links them. The build expands private messages, converts source copies to DOS line endings and stages `constant.h` under both spellings recorded by Borland. The source files already have their final layout. The build does not combine fragments or edit compiler output.

Use `TARGET=win16 COMPILER=bc31ide` to require the IDE. Without the IDE the default uses BCC and TLINK. You can also select that route with `COMPILER=bc31`. BCC adds 33 duplicate filenames to the debug information. The IDE saves 371 bytes. Use a new output directory when switching compilers.

### Reproduce the Win95 dates

VC4 uses the current time even if you change the dates of its input files. The build therefore starts CVTRES and LINK through a small [clock launcher](win32/clock.c), which VC4 compiles first. CVTRES gets the modification time of each prepared `.res` copy. LINK and the librarian it starts get the two times in the matching `.utc` file. Only those processes see the supplied date. Your computer's clock and the tools on disk stay unchanged. VC4 CL, CVTRES, LIB and LINK write all game objects, exports and final images.

No setting is needed. The launcher runs on 64-bit Windows 11 and was tested on build 26300. Security software may question it because it starts each tool as a debugger does.

Run the [two preparation and build commands](#prepare-private-inputs-once). To try a different conversion time, change only the prepared `.res` file's date between commands. Repeating preparation restores the recorded dates. Run `mingw32-make -f MAKEFILE report` afterward with the originals available. Check the link, export and resource dates individually. A successful link alone cannot establish that the dates were applied.

## Macintosh

Use the [CD kit list](../../docs/recovery/mac-build.md#prepare-the-tools) and the additional [diskette headers](../../docs/recovery/mac-diskette.md#diskette-compiler-inputs) for the floppy versions. Set `MPW_KIT`, `MPW_LIBS`, `MPW_CONTROLS` and `MPW_LINK_KIT`. Supply [Apple Link 3.2.3 and Lib 3.2.2](../../docs/recovery/mac-build.md#checking-the-objects-with-apple-link) in the last folder. Include Rez in the tool kit. All four builds need `Runtime323.o`, `Interface323.o` and `MacApp.lib` in the runtime folder for the two tools.

### How the Mac build runs

All the Macintosh versions build directly on Windows. **The four CDs and diskette 1.0 match the originals byte for byte.** Diskette 1.2 and the demo match too, but with [some saved memory addresses copied](mac/native/README.md#the-copied-addresses) from the originals.

The first build compiles a [small simulated Mac](mac/native/README.md) with the `gcc` that comes with `mingw32-make`. You also need [Git for Windows](https://gitforwindows.org/) for its Bash and GNU awk. Set `GIT_BASH` or `HOST_CC` if either is installed elsewhere.

| Target | Extra settings for a full match |
| --- | --- |
| `mac` | None. Keep the resource forks from the disc in their original folders. |
| `mac10` | `MAC10_HFS`, the diskette 1.0 image, and `MAC10_COLOR`, the resource fork of *Oregon Color* from diskette 1.2 or the demo |
| `mac12` and `mac13` | `MAC10_HFS`, the diskette 1.0 image. The build takes a trace of Apple's Finder from it. |

Set `MPW_STATE=` to nothing for the ordinary build, which leaves [saved file information](#macintosh-files) different.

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

The Mac saved a copy of the file's properties when it last updated the resources. The icon moved later on the CDs and on diskette 1.2, so a build with a settings file also uses `MAC_ICONS=1`. For 1.2 and the demo this reads the position from the application, where it was saved twice. For the CDs the [layout calculation](mac/icons.sh) works it out from the saved positions of other icons on the same disc. It reproduces the saved position on all four CDs. The [measurements](../../docs/decompilation-metrics.md#where-was-the-cd-icon-before-distribution) explain how we checked each layout.

Use the copy of `Oregon Trail CD` at the top level of the disc. Keep the raw resource forks of `On-line User’s Guide`, `License Information` and `MECC Reader Help` beside it, and `Oregon Sound 5` in the `Oregon Data` folder.

- **1995** needs no other files.
- **1996 and 1997** also use `Oregon Trail II`, `Africa Trail`, `MathMunchers DELUXE` and `MayaQuest` in `MECC Demos`.
- **1999** also uses `Installer` beside the game and five files in `Ereg/Mac`. Keep `Cyber Patrol - FREE Trial!`, `Install AOL`, `Install AOL - FREE Trial!`, `Install Cyber Patrol` and `Register Startup`. You do not need to run them.

### Earlier routes

Until December 2026 the closest results came from emulated Macs running in WSL. The simulated Mac now matches or beats every one of them, so those scripts are gone. The [last version that has them](https://github.com/emoluvjd2/oregontrail-win32-decomp/tree/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se) is still in the history, and the [verification notes](../../docs/decompilation-metrics.md#macintosh) keep the measurements.

## Compare the results

After a clean build, reconnect the original media and use the same target and `PERIOD_OUT` setting with `verify`. For example, to check both Windows 95 files, run

```bat
mingw32-make -f MAKEFILE verify TARGET=win32
```

The [read-only checker](../otmatch/verify_period.py) uses Python 3 with the standard library. It never starts a build. It checks the original file hashes and compares every byte of the outputs, including dates, debug records and resource maps. A missing file, unrecognized original or difference fails the check. It reports the first differing offset and includes any extra or missing bytes in the total.

Use `TARGET=all` for the three platforms on the reference CD. Check the earlier CD with `TARGET=cd11` and the diskettes and demo with `TARGET=mac10`, `mac12` and `mac13` separately. For each Mac application the checker requires the resource fork and a zero-length data fork from the same run. Use a fresh `PERIOD_OUT` for each build. If a target has several `mpw-*` folders, the checker cannot tell which run you intend to measure.

When a Mac resource fork differs, the checker [groups changes by their positions in the recognized original](../../docs/decompilation-metrics.md#where-do-the-mac-files-still-differ). For example, a change in a saved memory handle counts separately from a change in the resource data. Every differing byte still fails the comparison. The breakdown covers offsets present in both files. The length change accounts for any missing or extra tail.

Run comparisons **after** building. For Win95 alone, run `mingw32-make -f MAKEFILE report` with the same `PERIOD_OUT` and `WIN32_MEDIA` settings. It reads both images and their linker maps, then writes [the report](../../build/report.json). A successful report means the comparisons ran. Each file has its own `exact` field.

For both Windows versions together, use the [independent Windows checker](../otmatch/verify_cd_images.py). It returns a nonzero exit code if any file differs. For the default folders, run this as one command.

```bat
python -B tools/otmatch/verify_cd_images.py --win95-exe a/period/win32/OREGON32.EXE --win95-dll a/period/win32/OREGON32.DLL --win31-exe a/period/win16/exe/OREGON.EXE --win31-dll a/period/win16/dll/OREGONSP.DLL
```

| File | Observed result with the period tools |
| --- | --- |
| Windows 3.1 DLL | All 23,676,416 bytes match. |
| Windows 3.1 EXE | [All 4,624,766 bytes match](../../docs/decompilation-metrics.md#windows-31) with the DOS IDE, including 545 functions, 420 resources and 505,214 bytes of debug information. |
| Windows 95 DLL | All 23,601,152 bytes match with the [original dates](#reproduce-the-win95-dates), including all 532 timestamps. |
| Windows 95 EXE | All 3,994,624 bytes match with the same setting, including all 445 timestamps, 788 function ranges and 198 imports. |
| DOS Deluxe | [All three EXEs](../../src/otdos/README.md#what-matches-so-far) match with the [rebuilt graphics libraries](../../src/genus/README.md). |
| Mac CD | All 499,083 bytes match on each of the four CDs. The data fork is empty. |
| Mac diskette 1.0 | All 475,442 bytes match. |
| Mac diskette 1.2 and demo 1.3 | All 482,262 bytes match in each fork. [31 addresses in 1.2 and 21 in the demo](mac/native/README.md#the-copied-addresses) are copied from the originals. |

A control build with the ordinary Windows clock differed in 1,780 EXE bytes and 2,128 DLL bytes. Every difference was inside a timestamp field. The number of differing bytes can vary with the clock.

To look into a Windows 3.1 difference, use the [Borland comparisons](../otmatch/README.md#compare-the-windows-31-debug-records).

### Macintosh files

Keep both `Trail.rsrc` and the empty `Trail.data`. Every edition matches its original program and data resources. The totals include artwork and other data, so a resource count alone cannot tell us how many functions match.

The table counts differing bytes in each complete resource fork. The last column has the best result from emulated Macs, before the simulated one replaced them. The counts marked with an asterisk rely on [addresses copied from the original](mac/native/README.md#the-copied-addresses). Without them 30 and 28 bytes differ.

| Original | Ordinary build | Simulated Mac | Emulated Macs |
| --- | ---: | ---: | ---: |
| CD 1.1 (1995) | 919 | **0** | 0 |
| CD 1.2 (1996, 1997 and 1999, each) | 916 | **0** | 0 |
| Diskette 1.0 | 787 | **0** | 3 |
| Diskette 1.2 | 798 | 0* | 124 |
| Demo 1.3 | 874 | 0* | 166 |

For how the parts fit together, see [how the Mac files are assembled](../../docs/decompilation-metrics.md#how-the-mac-files-are-assembled). To look into a difference, use the [Mac comparator](../otmatch/check_mac_comparison.py) with a raw original resource fork and the corresponding output. Substitute the paths for your edition and run.

```bat
python -B tools/otmatch/check_mac_comparison.py --fork a/input/application.rsrc --compare a/period/mac/mpw-EXAMPLE/Trail.rsrc
```
