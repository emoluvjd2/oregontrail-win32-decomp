# Build with the original compilers and linkers

Start here to see what the development tools of the period produce from the recovered source. GNU Make selects a platform. Windows command files or a shell in WSL prepare the inputs and start the original tools. **No Python or PowerShell runs in these builds.** DOSBox-X and the Macintosh emulator let the old tools run on a modern computer.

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
| Windows 3.1 `OREGON.EXE` | The guide checks `OREGONSP.DLL` and looks for the [Visual C++ and Borland kits](#windows), including the DOS IDE, and DOSBox-X. |
| Either Windows game DLL | Only the selected DLL is built and compared. |
| DOS Deluxe installed `OREGON.EXE` | The [DOS tools](../../src/otdos/README.md#identify-compile-and-compare) compile the diskette, retail CD or demo modules. For the retail CD the guide also locates Turbo Assembler 3.1. With the [sound kit](../../src/otdos/README.md#prepare-the-sound-interfaces) configured, the guide builds the [graphics libraries](../../src/genus/README.md), then links and compares the EXE. |
| Mac application resource fork | Select the application file under `Macintosh/resource` in an extracted copy, or under the first disk’s `resource` folder. This fork contains the program. Its data fork is empty. All [four MPW kit folders](#macintosh) are needed, with the [Windows runners](#build-on-windows-without-wsl) or WSL. |

Identification works with the standard Windows tools. To continue with a build, install GNU Make for Windows. If `mingw32-make.exe` is missing from PATH, the guide asks where you installed it. You can paste the path to the file or its folder.

The guide asks for any missing tools for your edition. It checks for required files in each kit and lets you correct an incomplete path. For a Mac build in WSL it also checks for GNU awk and permission to create the isolated environment. These checks cannot confirm the version of every tool.

Paste paths as they appear in Explorer, including spaces. Use paths without dollar signs. Press Enter at a required prompt to cancel. If a Windows DLL is in a different folder, the guide asks for its location. Use the matching DLL from the same edition.

For the CDs and diskette 1.0 the guide [simulates the Mac](mac/native/README.md) that saved them. For the other Macintosh versions it uses the standard kit, or the Plus kit if configured. For diskette 1.2 it also looks for [Apple’s version tool](#update-the-diskette-12-version) (`SetVersion.rsrc`) in the Plus kit. With that tool, the version changes in place after the dialogs are installed. Without it, Rez writes the final version directly. The demo has its own update sequence. The optional catalog, registration and sound editor steps use the manual commands below.

The guide reads tool paths from `local/otwin.local.mk` if present, otherwise from `a/otwin.local.mk`. You can skip both files. Paths entered at prompts last only for that run. The script creates a fresh folder under `local/builds/` with the extracted inputs, compiler log and output. No previous output is reused. A successful compilation can still leave differences. The guide compares the entire file and reports any mismatch, including the known [Mac metadata differences](#macintosh-files).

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

The short folder name `a/` dates back to experiments that ran into VC4’s command-line length limit. The [current Win95 build](win32/build.cmd) lists the object files in a response file that LINK reads from its working directory. The compiler and linker do not require a folder called `a`.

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
- For DOS Deluxe, run `prepare TARGET=dos30` followed by `objects TARGET=dos30 PREPARED=1`, substituting the desired edition. A [Borland C utility](dos/text.c) reads the private messages, names, initial scores, route and rafting tables and the hunting cursor from the installed EXE. It saves the original link date separately as `linkdate.txt` for the optional DOSBox-X link. The game compiler sees only the prepared header, sources and SDK. Use a new `PERIOD_OUT` each time you repeat a stage.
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

**Windows 3.1** uses [both Borland kits and DOSBox-X](../../src/README.MD#windows-31). The [command files](win16/build.cmd) compile the DLL with Borland 5 BCC and link it with TLINK 5.1 from Borland 3.1. Borland 5 RLINK binds the resources in both files. The DOS tools run without a window. The [compiler and debugger comparison](../../docs/decompilation-metrics.md#which-compiler-and-operating-system) explains what we know about the original build environment. The direct build needs only the two Win16 media files.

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

### Build on Windows without WSL

All four Mac versions build directly on Windows. **The four CDs and diskette 1.0 match the originals byte for byte.** The first build compiles a [small simulated Mac](mac/native/README.md) with the `gcc` that comes with `mingw32-make`. You also need [Git for Windows](https://gitforwindows.org/) for its Bash and GNU awk. Set `GIT_BASH` or `HOST_CC` if either is installed elsewhere.

The CD build turns on `MPW_SOUND` and `MAC_ICONS` by itself, because both belong to the finished game. Diskette 1.0 needs `MAC10_HFS` and `MAC10_COLOR`. Set `MPW_STATE=` to nothing for the ordinary build, which leaves [saved file information](#macintosh-files) different. Diskette 1.2 and the demo always use the ordinary build here. The sections below use Macintosh system software in WSL. Most of their settings select WSL by themselves. Pass `MPW_WSL=1` with `MPW_PLUS` alone, or to run an ordinary build there.

### Build in WSL

The [CD](mac/build.sh) and [diskette](disk/build.sh) drivers use WSL 2 with Bash, GNU awk, coreutils, mount, setpriv and unshare. The WSL user must be able to create a private mount namespace. Each MPW tool runs unprivileged in a temporary filesystem. Use the prepared `mps-runner`, `mps-nearest` and `mps-link` emulator binaries. Python packages listed for the separate reconstruction are unnecessary here.

MPW C compiles the game, MPW Asm assembles the documented routines, and Apple Link resolves the program and controls. The build also compiles two small MPW tools. [Tables](mac/tables.c) reads the C lookup tables and button artwork and writes the data declarations for the assembler. [MakeList](mac/make_list.c) calls MacApp to build the empty list callback. Rez packages the resources. Keep the resulting resource fork when copying to a classic Mac.

Diskette 1.2 and demo 1.3 share the [About, personalization and startup layouts](../../src/otmac12/about.r). Rez combines them with eight private labels from `captions.r` to build `AboutItems.rsrc`. Each dialog has an item list, two color tables and a [dialog extension](../../docs/file-formats.md#dialog-boxes-on-macintosh). Rez includes these 12 resources in the order used by that edition. Only the version label differs between the two sets. The finished game still consists of `Trail.rsrc` and `Trail.data`.

The CD build uses `mps-runner` from `MPW_KIT`. Its `MPW_CONTROLS` folder needs only the 3.1 compiler resource fork and the six control headers. The diskettes and demo use `mps-runner` from `MPW_CONTROLS` and need the extra [diskette interfaces](../../docs/recovery/mac-diskette.md#diskette-compiler-inputs) there. All editions read `mps-nearest` from `MPW_KIT` and `mps-link` from `MPW_LINK_KIT`.

### Reproduce the Mac resource directory order

The standard build uses one Rez pass for the application. The optional `MPW_PLUS` setting lets Rez update the new file in stages. This reproduces the original order of the resources, their directory entries and their names. It also lets the File Manager record the creation date and Finder information. Both builds still differ from the complete original files. See the [comparison by edition](#macintosh-files).

This option requires a private Macintosh Plus revision 3 ROM and one extra emulator executable. The ROM is 131,072 bytes with SHA-256 `dd908e2b65772a6b1f0c859c24e9a0d3dcde17b1c6a24f4abd8955846d7895e7`. Keep it under `a/` with your other private tools.

1. In WSL, start with the same clean [mps source](https://github.com/elliotnunn/mps/tree/e2b8c66e08caaf31e527e3dbecacd0926e11a47c) used for the standard runner. The example assumes that source is in `a/mps` and `GOROOT` points to a Linux x86-64 Go 1.19.13 installation.
2. From the checkout root in WSL, run `bash tools/period/mac/plus/setup.sh a/mps a/plus`. The [setup script](mac/plus/setup.sh) checks the standard emulator and builds `mps-plus`, `mps-desktop`, `mps-system` and `mps-first` using a temporary copy. The original source and tools stay untouched. Go is only needed for setup.
3. Put your ROM in `a/plus/rom.bin`. Add `MPW_PLUS := a/plus` to your settings file, or pass `MPW_PLUS=a/plus` on the Make command line. Pass `MPW_WSL=1` with it. Run `prepare` again if your inputs predate `Finder.dat`.

The current kit uses the [Macintosh ROM to create the resource fork](../../docs/decompilation-metrics.md#how-the-application-fork-is-created). The previous Plus kit still works and uses Rez’s direct writer for the first pass. To upgrade, run setup with a new output folder, copy your private ROM and any optional Apple tools there, and point `MPW_PLUS` at that folder. Both paths leave the unused space in a new file clear. The reserved bytes in the surviving copies still count as differences.

The Mac [preparation step](mac/prepare.sh) creates a private file called `Finder.dat`. Its contents tell the Mac what kind of application to create. Its modification time supplies the guest clock. Keep that date when copying prepared inputs. The default properties come from the original volume catalogs.

If you have the original disk image as well as the raw fork, you can also recover the Finder icon position and extended file information. In your settings file, set the appropriate variable to the corresponding image. The [catalog reader](mac/catalog.sh) accepts uncompressed classic HFS images and the hybrid CD images with 2,048-byte sectors. It uses the catalog alone and checks the type, creator, flags, date and fork length. It uses `dd`, `od`, GNU awk and `cmp` in WSL.

| Target | Optional image setting | Image to use |
| --- | --- | --- |
| `mac` or the Mac part of `cd11` | `MAC_HFS` | Matching CD image |
| `mac10` | `MAC10_HFS` | 1.0 disk image |
| `mac12` | `MAC12_HFS` | Disk 1 of the 1.2 set |
| `mac13` | `MAC13_HFS` | CD containing the demo |

For example, use these commands for diskette 1.2 at a Windows command prompt. Choose an unused output directory. Only the first command needs the optional image. The last command reports the remaining differences and returns a failure code.

```bat
mingw32-make -f MAKEFILE prepare TARGET=mac12
mingw32-make -f MAKEFILE TARGET=mac12 PREPARED=1 MPW_WSL=1 MPW_PLUS=a/plus PERIOD_OUT=a/plus-build
mingw32-make -f MAKEFILE verify TARGET=mac12 PERIOD_OUT=a/plus-build
```

The [emulator extension](mac/plus/rom.go) reads the firmware’s trap table to find the resource routines. It runs them in a 24-bit address space. [Apple Rez](mac/plus/package.sh) starts with an empty file carrying the original name and Finder information. The [emulator](mac/plus/catalog.go) provides storage for catalog entries and disk blocks. The Mac File Manager creates the catalog record and saves information from it as Rez closes the file. Only the prepared inputs enter the build. They contain no saved application header. The [evidence for these steps](../../docs/decompilation-metrics.md#using-the-macintosh-plus-resource-manager) also explains the limits of the reconstruction.

### Register the 1.0 diskette copy

The 1.0 diskette records the name entered on first use. The ordinary Plus build has Rez restore the saved registration. To have the **rebuilt game** enter it through its own dialog, use the current Plus kit and set `MPW_STARTUP` to a private copy of **System Startup.image** from Apple's System 6.0.8 disks on ETO 13. Keep the 84-byte Disk Copy header. The image is 1,474,644 bytes with SHA-256 `464ff9b8a55b0a8fe10d394b411f9c753fcd9d477c0d2f1118ce9927b19bee54`.

With `MAC10_HFS` and `MAC10_FORK` set for the same disk, run

```bat
mingw32-make -f MAKEFILE prepare TARGET=mac10
mingw32-make -f MAKEFILE TARGET=mac10 PREPARED=1 MPW_PLUS=a/plus MPW_STARTUP=a/plus/Startup.image PERIOD_OUT=a/registered
mingw32-make -f MAKEFILE verify TARGET=mac10 PERIOD_OUT=a/registered
```

With `MPW_STARTUP` or `MPW_SE`, each `mpw-*` folder also contains a private `FirstUse` folder. It holds the application with a blank registration just as Rez left it, before the guest enters the name. Keep `Trail.rsrc`, the empty `Trail.data` and `Finder.dat` together. To launch it under System 6, transfer the two forks and the Finder information to a single file called `OREGON TRAIL` on a writable Mac disk. Use the modification time of `Finder.dat` for the creation date. The verifier compares the registered files at the top of the `mpw-*` folder.

The original disk marks the registered application as shared. System 6 opens shared applications read-only. The build clears this flag on the **temporary blank copy** so the game can save the name. The game then sets the flag itself. The build checks that the Finder information matches your prepared copy and stops if it differs. Your prepared files stay unchanged.

[Registration](mac/plus/personalize.sh) starts the blank application from Rez on an isolated, simulated Plus. It reads the name from your prepared copy, types it in the guest and stops after the dialog closes. This keyboard simulation accepts 1 to 31 printable ASCII characters. Keep the inputs and output private. The [guest](mac/plus/first.go) runs selected System and ROM routines with simulated input and drawing. It does not boot the whole disk. The [saved handles](../../docs/decompilation-metrics.md#diskette-and-demo-results) explain why the file still fails the whole-fork check.

The optional [Macintosh SE build](mac/se/) uses `MPW_SE` in place of `MPW_STARTUP`. It boots Finder from a private System 6.0.8 hard disk, opens the blank application from a floppy and types the same name. This requires the complete Finder record from `MAC10_HFS`, MAME and an SE ROM. The [SE measurements](../../docs/decompilation-metrics.md#the-full-se-installation) depend on the installed System software. The guided build skips both registration options.

For the closest 1.0 result, [build the color file first](mac/se/README.md#build-the-color-file-and-register-diskette-10). Set `MPW_SE`, `MPW_SHELL` and `MAC10_COLOR` before preparing the inputs. MPW Shell uses an SE with System 7 to package the game. For registration, use the original SE ROM and a [minimal System 6 installation with AppleShare](mac/se/README.md#prepare-a-minimal-se-startup-disk). You can omit the Plus kit for this combination.

### Update the diskette 1.2 version

Two optional steps let Apple’s tools recreate more of the file’s history. Both work with the [Plus kit](#reproduce-the-mac-resource-directory-order). You can use either one independently.

- `MPW_VERSION=1` asks Apple’s SetVersion to change the version from 1.1 to 1.2 after Rez has installed the dialogs. It updates both labels and the revision number without moving the record. No 1.1 disk is needed. Put the raw resource fork of **SetVersion 3.2.1** from the MPW 3.2.3 Tools folder on ETO 13 in `a/plus/SetVersion.rsrc`. Its SHA-256 is `11a068b842885def590ed1a8cb6e587c754a88c19ebd47426878e2db9e957eb6`.
- `MPW_SYSTEM` points to the raw resource fork of Apple’s **B1-7.0.1 System** file. One compatible copy is in the System Folder on the 1.0 disk image. Its SHA-256 is `eac4b098e279be523570013a84bef621d5e11e4a4386341d2a261a52470bb55e`. Keep the file private. This step requires `mps-system` from the current Plus setup. It loads the part of System 7 that creates catalog entries and puts the application at the disk root. The Mac then reproduces the byte after the filename.

After preparing your 1.2 inputs you can run both steps from a Windows command prompt.

```bat
mingw32-make -f MAKEFILE TARGET=mac12 PREPARED=1 MPW_PLUS=a/plus MPW_VERSION=1 MPW_SYSTEM=a/plus/System.rsrc PERIOD_OUT=a/disk-release
mingw32-make -f MAKEFILE verify TARGET=mac12 PERIOD_OUT=a/disk-release
```

The final check still reports **284 differing bytes**. With SetVersion alone, one more filename byte differs and one more byte of a saved address happens to agree. The [diskette comparison](../../docs/decompilation-metrics.md#how-did-the-diskette-version-change) explains what each step recovers.

### Package diskette 1.2 and demo 1.3 on System 7

The [MPW Shell option](mac/se/README.md#package-diskette-12-and-demo-13) runs Rez on an emulated Macintosh SE. It needs the SE kit, the System 7 startup files and the 68000 edition of Apple's tools. The Plus kit is optional. Set `MPW_SHELL` to your private kit directory and leave `MPW_SYSTEM` and `MPW_VERSION` unset. The guided build also uses this option when configured.

The two applications have the same 162 unused header bytes. On the SE, the File Manager reuses a buffer from Finder when it creates each application. The [comparison](../../docs/decompilation-metrics.md#how-did-finders-bytes-reach-both-applications) explains how we tested the result.

For diskette 1.2, use `MAC_ICONS=1` during [preparation for the SE](mac/se/README.md#package-diskette-12-and-demo-13). The File Manager saved the icon position twice in the game’s file record. Preparation checks both copies and passes the coordinates to MPW through `Finder.dat`. This option takes precedence over the later position in `MAC12_HFS`. It leaves the other catalog settings intact.

For the demo, [supply both kits](mac/se/README.md#finish-the-demo-registration-on-a-plus) to install the registration on a simulated Plus. Use the 1995 image in `MAC13_HFS` when preparing the demo to reproduce its original icon position. The final Rez pass on the Plus recovers the byte after the filename. Only the saved Resource Manager state still differs.

### Reproduce the CD sound change

The diskette game keeps six sound effects inside the application. The CD has them in a separate file. An optional packaging step repeats that change using the CD’s own effects and Apple’s 1991 sound editor. It reproduces all 423 directory entries, including the empty fields where a Mac sometimes saved memory addresses. The [evidence and controls](../../docs/decompilation-metrics.md#opening-the-cd-draft-in-apples-sound-editor) explain why this helps and what we still cannot establish.

1. Use the [Plus kit](#reproduce-the-mac-resource-directory-order) with both runners. Put the unmodified resource fork of Apple DTS sample 24, *PSoundApp* 1.1b3 from ETO 13, in the same directory as `PSoundApp.rsrc`. Its SHA-256 is `a5f5a42bca7f35fcf95442cf4191027078f67e90f6714705fc60ff11c12e002b`.
2. Keep the CD’s resource fork directory structure. Beside `Oregon Trail CD`, the folder `Oregon Data` must contain the raw fork of `Oregon Sound 5`. Preparation copies this sound bank to the private inputs. The later build can run with the disc disconnected.
3. Run the two commands below. For the 1995 CD use `TARGET=cd11` in both. Keep the tools, game files and extracted sounds private.

```bat
mingw32-make -f MAKEFILE prepare TARGET=mac MPW_WSL=1 MPW_PLUS=a/plus MPW_SOUND=1
mingw32-make -f MAKEFILE TARGET=mac MPW_WSL=1 MPW_PLUS=a/plus MPW_SOUND=1 PREPARED=1 PERIOD_OUT=a/cd-sound
```

The [packaging script](mac/plus/sound.sh) tells Rez which six effects to include in the draft. The [headless emulator](mac/plus/desktop.go) then launches the editor with that draft and supplies Delete six times followed by Command-Q. The editor saves each edit through the Macintosh Resource Manager. No keys go to the host desktop. Without `MPW_SOUND=1`, the build needs neither the editor nor the separate sound bank.

### Recover the earlier CD icon position

The Mac saved a copy of the file’s properties when it last updated the resources. The game icon later moved. The [layout calculation](mac/icons.sh) uses the saved positions of other icons on the same disc to estimate where the game was. It reproduces the saved position on all four CDs. The [measurements](../../docs/decompilation-metrics.md#where-was-the-cd-icon-before-distribution) explain how we checked each layout.

Use the copy of `Oregon Trail CD` at the top level of the disc. Keep the raw resource forks of `On-line User’s Guide`, `License Information` and `MECC Reader Help` beside it. The layout calculation reads only the file type, creator and icon position from the companion forks. Keep these additional forks in their original folders.

- **1995** needs only the three documents.
- **1996 and 1997** also use `Oregon Trail II`, `Africa Trail`, `MathMunchers DELUXE` and `MayaQuest` in `MECC Demos`.
- **1999** also uses `Installer` beside the game and five files in `Ereg/Mac`. Keep `Cyber Patrol - FREE Trial!`, `Install AOL`, `Install AOL - FREE Trial!`, `Install Cyber Patrol` and `Register Startup`. You do not need to run them.

Use `MAC_ICONS=1` during preparation. If you also supply `MAC_HFS`, the estimate replaces the current icon position and keeps the rest of the catalog information. The Plus build uses the prepared position with or without the sound editor. To include both steps, follow the sound editor setup above and run these commands in a fresh output directory. For the 1995 disc use `TARGET=cd11` throughout.

```bat
mingw32-make -f MAKEFILE prepare TARGET=mac MPW_WSL=1 MPW_PLUS=a/plus MPW_SOUND=1 MAC_ICONS=1
mingw32-make -f MAKEFILE TARGET=mac MPW_WSL=1 MPW_PLUS=a/plus MPW_SOUND=1 PREPARED=1 PERIOD_OUT=a/cd-layout
mingw32-make -f MAKEFILE verify TARGET=mac PERIOD_OUT=a/cd-layout
```

The final command still reports a mismatch. Each CD has 136 differing bytes in reserved header space and five in the map. To reproduce the reserved bytes, [run the CD project on the SE](mac/se/README.md#build-the-cd-in-mpw-shell) with `MPW_CD_SHELL`. This requires the 68000 editions of several Apple tools. To reproduce the remaining five bytes, [finish the sound edit on a Macintosh IIci](mac/se/README.md#save-the-cd-on-a-macintosh-iici) with `MPW_IICI`.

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
| Mac CD | The [SE and IIci build](mac/se/README.md#save-the-cd-on-a-macintosh-iici) matches all 499,083 bytes on each of the four CDs. The data fork is empty. |
| Mac diskette 1.0 | All 395 payloads match. The fork has the expected length of 475,442 bytes. |
| Mac diskette 1.2 and demo 1.3 | All 415 payloads match in each fork. Both have the expected size of 482,262 bytes. |

A control build with the ordinary Windows clock differed in 1,780 EXE bytes and 2,128 DLL bytes. Every difference was inside a timestamp field. The number of differing bytes can vary with the clock.

For more detail about the Windows 3.1 EXE, run the following [Borland comparison](../otmatch/win16/check_bc31_link.py) after the link. Keep the staged sources beside the EXE. Supply `--original` with the path to the CD’s `OTWIN/OREGON.EXE` if you use a different media directory.

```bat
python -B tools/otmatch/win16/check_bc31_link.py a/period/win16/exe/OREGON.EXE --period
```

The command reports each category and exits with a failure while any byte differs. The type counts show both exact positions within a module and relative order after looking up method targets by name. The method count compares the stored indexes directly. See [how the declarations were recovered](../../docs/decompilation-metrics.md#windows-31).

To locate extra or displaced declarations by module, use the [type comparison](../otmatch/win16/check_bc31_types.py) with the same EXE and original. Include `--period` to check every declaration. The older grouped build uses different rules for shared variables.

```bat
python -B tools/otmatch/win16/check_bc31_types.py a/period/win16/exe/OREGON.EXE --period
```

`SamePos` counts type signatures at their original positions. `LCS` counts the longest sequence still in the same relative order. The check also follows the [references to each declaration](../../docs/decompilation-metrics.md#which-declaration-does-the-debugger-use), including repeated copies of the same type. It fails if a declaration is missing, extra or out of place, or if the references differ.

Add `--self-test` to check that the verifier catches renamed symbols and references swapped between identical types. These tests use copies of decoded records in memory. The command still reports the actual comparison and returns its exit status. Use the whole-file check above for a match claim.

### Macintosh files

The [simulated Mac](mac/native/README.md) reproduces the four CDs and diskette 1.0 in full. The counts below come from the other methods.

Keep both `Trail.rsrc` and the empty `Trail.data`. Every edition matches its original program and data resources. The totals include artwork and other data, so a resource count alone cannot tell us how many functions match.

Every method below matches every byte of resource data. The table counts differing bytes in each complete resource fork. The volume catalog column uses the optional disk image. The last two columns use the CD sound editor with the default Finder information and with the earlier icon position respectively. A dash means the combination was untested or does not apply.

| Original | Standard | [Plus](#reproduce-the-mac-resource-directory-order) from prepared fork | Plus with volume catalog | Plus with [sound editor](#reproduce-the-cd-sound-change) | Plus with editor and [earlier icon](#recover-the-earlier-cd-icon-position) |
| --- | ---: | ---: | ---: | ---: | ---: |
| CD 1.1 (1995) | 926 | 336 | 336 | 147 | 141 |
| CD 1.2 (1996, 1997 and 1999, each) | 923 | 333 | — | 144 | 141 |
| Diskette 1.0 | 792 | 289 | 283 | — | — |
| Diskette 1.2 | 803 | 380 | 380 | — | — |
| Demo 1.3 | 879 | 324 | 322 | — | — |

For all four CDs, [assembling and linking on the SE](mac/se/README.md#build-the-cd-in-mpw-shell) with the sound edit and earlier icon position lowers the count from 141 to **five**. The file's resource map stores a memory address and open file number from the machine that saved it. [Editing the sounds on a Macintosh IIci](mac/se/README.md#save-the-cd-on-a-macintosh-iici) with a calibrated System 7.1 desktop brings all four counts to **zero**.

For diskette 1.0, [registering the application](#register-the-10-diskette-copy) lowers the count from 283 to 229 on the simulated Plus and to 187 on the [SE with Finder](mac/se/). Starting with MPW Shell and *Oregon Color* leaves 68 differences on an SE and 60 on an SE FDHD with a fresh System 6 installation. [Opening Control Panel once before rebooting the SE FDHD](../../docs/decompilation-metrics.md#what-changes-on-an-se-fdhd) brings the count to 58. Starting from a fresh SE FDHD installation with [just the ImageWriter preference](mac/se/README.md#set-the-default-printer-on-the-se-fdhd) leaves seven. The [minimal SE build](mac/se/README.md#prepare-a-minimal-se-startup-disk) with a calibrated startup disk leaves **three**.

For diskette 1.2, the [version update](#update-the-diskette-12-version) lowers the count from 380 to 284. The [System 7 build](#package-diskette-12-and-demo-13-on-system-7) leaves 124 differences for diskette 1.2 with `MAC_ICONS=1` and 128 with the default settings. The demo has 167 differences on the SE. [Finishing the demo registration on the Plus](mac/se/README.md#finish-the-demo-registration-on-a-plus) leaves 166.

The [asset reader](mac/resources.awk) keeps the original groups of pictures, controls and text together. It skips the program resources. [Rez](mac/package.sh) combines these groups with the newly built code. All resource names and flags agree. The comparison also counts any differences in the resource map, reserved header bytes and file length.

The standard CD build uses Link’s `-ra` and `-code0` options to restore segment IDs and preload and lock settings. With `MPW_PLUS`, Link begins with the diskette settings and Rez makes the segments resident. The [application data](../../src/otmac/application_data.c) is grouped by subsystem. Several modules include the [same tentative definitions](../../src/otmac/game_state.h). [Link’s `-f` option](../../docs/recovery/source-hygiene.md#mpw-c-for-macintosh) combines them into one copy of each variable. The [link order](mac/build.sh) places C and assembly routines together in `Main`, `Animator` and `Model`. The assembler includes six lookup tables from the [C definitions](../../src/otmac/pixel_tables.c) at their points of use. All 603 global offsets, the 3,360-byte `%A5Init` initializer, all 23 segment headers and all 428 jump-table entries match.

In the standard build the CD’s map and Rez’s map agree on each resource’s location, name and flags. They list `PICT` in different positions and store the program names in different orders. The [remaining differences](../../docs/decompilation-metrics.md#macintosh) include a copy of the header in the standard map, file recovery information and saved system state. Diskette 1.0 uses `-rn` to omit resource names from linked segments and controls. The other two diskette targets retain the names.

On diskette MPW C 3.1 emits zero-filled definitions for shared storage. The [link command](disk/build.sh) still uses Apple Link’s `-d` option, which chooses the first definition. The modules with the initial values come first. The [journal](../../src/otmac12/message.c) uses its substitution strings where it assembles messages. The early game has a separate [animation data file](../../src/otmac10/animation_data.c). Four C lookup tables accompany the routines that read them in the Main segment. The linker reproduces all 428 jump entries in 1.0 and all 423 entries in each later version.

Use the [Mac comparator](../otmatch/check_mac_comparison.py) with a raw original resource fork and the corresponding output. Substitute the paths for your edition and run.

```bat
python -B tools/otmatch/check_mac_comparison.py --fork a/input/application.rsrc --compare a/period/mac/mpw-EXAMPLE/Trail.rsrc
```

The comparator counts every changed byte. It also pairs saved memory addresses (handles) by resource type and ID. When most handles move by the same amount, it shows the groups and names the exceptions. A positive number means the rebuilt address is higher. The [1.0 diskette results](../../docs/decompilation-metrics.md#the-full-se-installation) show how this helps distinguish a different starting address from a change in the order of allocations.
