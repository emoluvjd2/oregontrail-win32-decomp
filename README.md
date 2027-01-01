# The Oregon Trail for Windows, Macintosh and DOS

This project reconstructs the source code for several releases of *The Oregon Trail* and builds them again with the compilers of the time: Microsoft Visual C++ 4.0, Borland C++ and Apple's MPW. You can [read how a river crossing works](src/otmac12/river.c), [follow a day on the trail](src/otmac12/model.c) or [explore the Windows hunting game](src/otwin32/hunt/) right here on GitHub, without installing anything.

**The goal is to reproduce every byte of the original program files.** The Windows, DOS and Macintosh CD versions match in full. So does Macintosh diskette 1.0. Macintosh diskette 1.2 and the Mac demo match only with [help from the originals](tools/period/mac/native/README.md#the-copied-addresses): everything is rebuilt except some saved memory addresses, which are copied.

## What it builds

| Version | Source | Target | Result |
| --- | --- | --- | --- |
| Windows 95, CD 1.2 (1996, 1997 and 1999) | [otwin32](src/otwin32/) | `win32` | EXE and DLL match |
| Windows 3.1, CD 1.1 (1995) and CD 1.2 | [otwin16](src/otwin16/) | `win16` | EXE and DLL match |
| DOS Deluxe 3.0, three diskettes | [otdos](src/otdos/) | `dos30` | EXE matches |
| DOS Deluxe 3.0.1, CD | [otdos](src/otdos/) | `dos301` | EXE matches |
| DOS demo on the 1995 CD | [otdos](src/otdos/) | `dosdemo` | EXE matches |
| Macintosh CD (1995, 1996, 1997 and 1999) | [otmac](src/otmac/) | `mac` | Application matches |
| Macintosh diskette 1.0 | [otmac10](src/otmac10/) | `mac10` | Application matches |
| Macintosh diskette 1.2, two disks | [otmac12](src/otmac12/) | `mac12` | Application matches, with 31 copied addresses |
| Mac demo 1.3 on the 1995 CD | [otmac12](src/otmac12/) | `mac13` | Application matches, with 21 copied addresses |

Version numbers on the disc and inside the game can disagree. For example, the full Mac game on CD 1.1 calls itself CD 1.2. The build identifies your copy by its contents.

## How to build

### What you need

| You need | What for |
| --- | --- |
| Windows 11, 64-bit | Older versions are untested. |
| [Git for Windows](https://gitforwindows.org/) | Getting this repository. Its Bash and awk also run the Macintosh build and the one-time DOS sound setup. |
| [MinGW-w64](https://www.mingw-w64.org/) | `mingw32-make` runs the build. `gcc`, from the same package, compiles its small helper programs. Every version except Windows 95 uses them. Put its `bin` folder on PATH. |
| Your own copy of the game | Text, artwork and the final comparison |
| The compilers that built the game | Microsoft Visual C++ 4.0 for Windows 95. Borland C++ 3.1 for DOS. Both of those and Borland C++ 5.0 for Windows 3.1. Apple MPW 3.1 and 3.2.3 for Macintosh. You need only the ones for your version. The table under [Steps](#steps) has the full list. |

The game and the compilers are not included. **Nothing else is needed:** no Python, emulator or virtual machine. Visual C++ 4.0 still runs on Windows 11. The Borland and Apple tools run in two small simulators that the build compiles for itself. As a proof of concept, they can also run in [DOSBox-X and on an emulated Macintosh](tools/period/README.md#build-with-period-emulators).

### Steps

Open a command prompt or PowerShell in this folder.

1. Run `mingw32-make identify` and paste the path to your game file. It names the edition and lists the tools, and builds nothing.
2. Run `mingw32-make` and paste the path again. It asks for any tool it cannot find. To skip the first question, use `mingw32-make GAME="D:\OTWIN32\Oregon32.exe"`.
3. Look in the new folder under `local/builds/`. The build compares the finished file with your original and tells you if every byte matches.

| Version | File to choose | Compilers and libraries |
| --- | --- | --- |
| Windows 95 | `Oregon32.exe`, with `OREGON32.DLL` beside it | Visual C++ 4.0 and its original runtime library, `MSVCRT40.DLL`. [Setup](tools/period/README.md#windows) |
| Windows 3.1 | `OREGON.EXE`, with `OREGONSP.DLL` beside it | Visual C++ 4.0, Borland C++ 3.1 and Borland C++ 5.0. [Setup](tools/period/README.md#windows) |
| DOS, all three | The installed `OREGON.EXE` | Borland C++ 3.1 for DOS, Turbo Assembler 3.1, Microsoft Macro Assembler 6.11c and the [sound files](src/otdos/README.md#prepare-the-sound-interfaces). [Setup](src/otdos/README.md) |
| Macintosh, all four | The application's [resource fork](tools/period/README.md#find-the-mac-application) | Apple's MPW 3.1 and 3.2.3 tools and the MacApp 3.0.1 library, from two Apple discs. [Setup](tools/period/README.md#macintosh) |

For DOS, set the sound files up first. Without them the build compiles the game but cannot link an EXE. It builds the [graphics libraries](src/genus/) from source the first time.

To build without any questions, [name a target](tools/period/README.md#choose-a-game), for example `mingw32-make TARGET=dos30`. Save your [tool paths](src/README.MD#tool-paths) in `local/otwin.local.mk` so you only enter them once.

### Macintosh

A classic Mac application also records details of the computer that saved it, such as memory addresses. The build [simulates that Mac](tools/period/mac/native/README.md) directly on Windows. **No Macintosh ROM, system disk or emulated Mac is needed.** Some versions ask for one more file.

| Version | Also needs |
| --- | --- |
| Diskette 1.0 | Its disk image, and the *Oregon Color* file from diskette 1.2 or the demo |
| Diskette 1.2 and the demo | The diskette 1.0 image |

For a CD, choose `Oregon Trail CD` at the top level of the disc. The copy in `Macintosh HD Install` has different Finder information. Without the copied addresses, diskette 1.2 would differ in 30 bytes and the demo in 28.

## Learn more

- **Read the DOS game** by [following a journey](src/otdos/play.c), [going hunting](src/otdos/hunt.c) or [crossing a river](src/otdos/cross.c).
- **Open the game's files** with the [file formats guide](docs/file-formats.md). It covers saved journeys, text, maps and pictures.
- **See how the source was recovered**, which names are original and why some code looks odd in the [decompilation guide](docs/decompilation.md).

This is an unofficial preservation project. Original game media, extracted artwork, SDKs and build products stay local. The reconstruction includes game-derived identifiers, constants, short labels and tables. The DOS game also needs [graphics libraries](src/genus/) by another company. We reconstructed those from compiled code, without a license. See [license scope and third-party notices](LICENSE_SCOPE.md).
