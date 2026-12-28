# The Oregon Trail for Windows, Macintosh and DOS

This project reconstructs the source code for several releases of *The Oregon Trail* and builds them again with the development tools of the time. You can [read how a river crossing works](src/otmac12/river.c), [follow a day on the trail](src/otmac12/model.c) or [explore the Windows hunting game](src/otwin32/hunt/) right here on GitHub, without installing anything.

**The goal is to reproduce every byte of the original program files.** The Windows, DOS and Macintosh CD versions match in full. So does Macintosh diskette 1.0 with one extra step. Macintosh diskette 1.2 and the Mac demo have the right code and resources, but some saved memory addresses still differ.

## What it builds

| Version | Source | Target | Result |
| --- | --- | --- | --- |
| Windows 95, CD 1.2 (1996, 1997 and 1999) | [otwin32](src/otwin32/) | `win32` | EXE and DLL match |
| Windows 3.1, CD 1.1 (1995) and CD 1.2 | [otwin16](src/otwin16/) | `win16` | EXE and DLL match |
| DOS Deluxe 3.0, three diskettes | [otdos](src/otdos/) | `dos30` | EXE matches |
| DOS Deluxe 3.0.1, CD | [otdos](src/otdos/) | `dos301` | EXE matches |
| DOS demo on the 1995 CD | [otdos](src/otdos/) | `dosdemo` | EXE matches |
| Macintosh CD (1995, 1996, 1997 and 1999) | [otmac](src/otmac/) | `mac` | Application matches with the [full Mac setup](#macintosh) |
| Macintosh diskette 1.0 | [otmac10](src/otmac10/) | `mac10` | Application matches with an [extra memory step](tools/period/mac/se/README.md#optional-prepare-the-memory-state-for-diskette-10). Three bytes differ without it. |
| Macintosh diskette 1.2, two disks | [otmac12](src/otmac12/) | `mac12` | 124 bytes differ |
| Mac demo 1.3 on the 1995 CD | [otmac12](src/otmac12/) | `mac13` | 166 bytes differ |

Version numbers on the disc and inside the game can disagree. For example, the full Mac game on CD 1.1 calls itself CD 1.2. [BUILD.CMD](BUILD.CMD) identifies your copy by its contents.

## How to build

You need Windows, **your own copy of the game**, GNU Make for Windows (`mingw32-make.exe`) and the original development tools listed below. The tools and game files are not included.

1. Run `BUILD.CMD --identify` from a command prompt and give it your game file. It names the edition and lists the tools, and builds nothing.
2. Double-click [BUILD.CMD](BUILD.CMD), or drag the game file onto it. It asks for any tool it cannot find.
3. Look in the new folder under `local/builds/`. The script compares the finished file with your original and tells you if every byte matches.

| Version | File to choose | Tools |
| --- | --- | --- |
| Windows 95 | `Oregon32.exe`, with `OREGON32.DLL` beside it | Visual C++ 4.0 and its original runtime. [Setup](tools/period/README.md#windows) |
| Windows 3.1 | `OREGON.EXE`, with `OREGONSP.DLL` beside it | Visual C++ 4.0, Borland C++ 3.1 and 5, DOSBox-X. [Setup](tools/period/README.md#windows) |
| DOS, all three | The installed `OREGON.EXE` | Borland C++ 3.1 for DOS, Turbo Assembler 3.1, Microsoft Macro Assembler 6.11c, DOSBox-X and the [sound files](src/otdos/README.md#prepare-the-sound-interfaces). [Setup](src/otdos/README.md) |
| Macintosh, all four | The application's [resource fork](tools/period/README.md#guided-build) | Apple's MPW tools, with [Git for Windows](tools/period/README.md#build-on-windows-without-wsl) or WSL. [Setup](tools/period/README.md#macintosh) |

For DOS, set the sound files up first. Without them the script compiles the game but cannot link an EXE. It builds the [graphics libraries](src/genus/) from source the first time.

You can also [build from the command line](tools/period/README.md#choose-a-game) with Make. Save your [tool paths](src/README.MD#tool-paths) in `local/otwin.local.mk` so you only enter them once.

### Macintosh

BUILD.CMD compiles any of the four Mac versions, but its result still differs from the original. A classic Mac application also records details of the computer that saved it, such as memory addresses. To reproduce those, the build has to run on emulated Macs with your own ROMs and system disks.

| Version | Steps for the closest result |
| --- | --- |
| CD | [Build it on an emulated Mac SE](tools/period/mac/se/README.md#build-the-cd-in-mpw-shell), then [save it on a IIci](tools/period/mac/se/README.md#save-the-cd-on-a-macintosh-iici) |
| Diskette 1.0 | [Prepare a minimal SE disk](tools/period/mac/se/README.md#prepare-a-minimal-se-startup-disk), [build and register the game](tools/period/mac/se/README.md#build-the-color-file-and-register-diskette-10), then [prepare the memory](tools/period/mac/se/README.md#optional-prepare-the-memory-state-for-diskette-10) |
| Diskette 1.2 | [Package it with MPW Shell](tools/period/mac/se/README.md#package-diskette-12-and-demo-13) |
| Demo 1.3 | [Package it with MPW Shell](tools/period/mac/se/README.md#package-diskette-12-and-demo-13), then [finish on a Plus](tools/period/mac/se/README.md#finish-the-demo-registration-on-a-plus) |

For a CD, choose `Oregon Trail CD` at the top level of the disc. The copy in `Macintosh HD Install` has different Finder information. All remaining differences in diskette 1.2 and the demo are [addresses and a file number](docs/decompilation-metrics.md#where-do-the-mac-files-still-differ) saved in the resource map.

## Learn more

- **Read the DOS game** by [following a journey](src/otdos/play.c), [going hunting](src/otdos/hunt.c) or [crossing a river](src/otdos/cross.c).
- **Open the game's files** with the [file formats guide](docs/file-formats.md). It covers saved journeys, text, maps and pictures.
- **See how the source was recovered** in the [source guide](docs/recovery/source-hygiene.md) and [verification notes](docs/decompilation-metrics.md). The [Windows 95 report](build/report.json) lists individual functions.
- **Check a build yourself** with the [file comparison guide](tools/period/README.md#compare-the-results) and the [tool guide](tools/otmatch/README.md).

This is an unofficial preservation project. Original game media, extracted artwork, SDKs and build products stay local. The reconstruction includes game-derived identifiers, constants, short labels and tables. The DOS game also needs [graphics libraries](src/genus/) by another company. We reconstructed those from compiled code, without a license. See [license scope and third-party notices](LICENSE_SCOPE.md).
