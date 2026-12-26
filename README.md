# The Oregon Trail for Windows, Macintosh and DOS

This project reconstructs the source code for several releases of *The Oregon Trail*. You can [read how a river crossing works](src/otmac12/river.c), [follow a day on the trail](src/otmac12/model.c) or [explore the Windows hunting game](src/otwin32/hunt/) right here on GitHub. You do not need to install anything to read the code.

**The goal is to reproduce every byte with the development tools of the time.** Both Windows games and their DLLs match, including dates, resources and the Windows 3.1 debug information. All four Macintosh CDs match with the [optional Mac desktop setup](tools/period/mac/se/README.md#save-the-cd-on-a-macintosh-iici). The [three DOS editions](src/otdos/) match when linked with private copies of the Genus graphics libraries. The Mac diskettes and Mac demo still differ.

Earlier builds used modern scripts to arrange data and correct differences. Those results are separate from the [current measurements](tools/period/README.md#compare-the-results). The current build keeps the original linkers’ output intact.

## Which version do I have?

| Original media | What’s on it | Target |
| --- | --- | --- |
| Macintosh diskette 1.0 | [The early Mac game](src/otmac10/) | `mac10` |
| Macintosh diskette 1.2, two disks | [The later Mac game](src/otmac12/) and a separate color graphics file | `mac12` |
| DOS Deluxe, three diskettes | [Deluxe 3.0](src/otdos/) | `dos30` (matches with [private libraries](src/otdos/README.md#what-matches-so-far)) |
| DOS Deluxe CD | [Deluxe 3.0.1](src/otdos/) | `dos301` (matches with private libraries) |
| CD 1.1, 1995 | [Windows 3.1](src/otwin16/) and the [full Macintosh CD game](src/otmac/) | `cd11` |
| DOS demo on the 1995 CD | [Deluxe 3.0.1 demonstration](src/otdos/) | `dosdemo` (matches with private libraries) |
| Mac demo on the 1995 CD | [The 1.3 demonstration](src/otmac12/), separate from the full game | `mac13` |
| CD 1.2, 1996, 1997 and 1999 pressings | [Windows 95](src/otwin32/), [Windows 3.1](src/otwin16/) and [Macintosh CD](src/otmac/) | `win32`, `win16`, `mac` |

The numbers on the disc and inside the games can differ. The full Mac game on CD 1.1 identifies itself as CD 1.2. *Oregon Color 1.1* holds pictures. The 1.3 demo has the same 679 game routines as diskette 1.2, so the two builds use the same source. Their dialog boxes, registration information and other resources are verified against each copy separately.

## Where do I start?

**On Windows, double-click [BUILD.CMD](BUILD.CMD)** and paste the path to your original game file. You can also drag the file onto the script. It checks the contents, identifies the edition and asks for any missing tools. Run `BUILD.CMD --identify` from a command prompt to see your edition and the tools it needs before you install anything.

Use the installed EXE for DOS or Windows. For Windows, keep the game's DLL beside it. For Mac, choose the [application resource fork](tools/period/README.md#guided-build). You need **your own copy of the game**, GNU Make for Windows and the original development tools for that edition. The guide puts each run in a new folder under `local/builds/` and checks completed game files against your originals. For DOS, the guide compiles the game modules and links the EXE when the [private libraries](src/otdos/README.md#try-the-dos-linker) are available.

- **Build from a command prompt** using the [Make targets](tools/period/README.md#choose-a-game). To work without the disc on later builds, [prepare a private copy of the resources](tools/period/README.md#prepare-private-inputs-once). Use the [Wine clock setting](tools/period/README.md#reproduce-the-win95-dates) to reproduce the 1996 timestamps.
- **Check a manual build** by running `mingw32-make -f MAKEFILE verify TARGET=win32` after compiling. Replace `win32` with the target you built. The [file comparison guide](tools/period/README.md#compare-the-results) explains how to read any differences.
- **Explore DOS Deluxe** by [following a journey](src/otdos/play.c), [going hunting](src/otdos/hunt.c) or [crossing a river](src/otdos/cross.c). The [DOS guide](src/otdos/README.md) shows how to identify an original and [build your own EXE](src/otdos/README.md#try-the-dos-linker).
- **Read game files** with the [file formats guide](docs/file-formats.md). It covers saved journeys, resource files, text, maps and pictures.
- **Explore the decompilation** through the [source guide](docs/recovery/source-hygiene.md) and [verification notes](docs/decompilation-metrics.md). The [tool guide](tools/otmatch/README.md) identifies which scripts do what.

## How close are the builds?

On Windows we compare the code at each function’s original address. The Mac program is divided into resources. The Mac counts below include pictures and other game data, so they tell you how much of the file has been reproduced at the resource level. Only a comparison of the entire file can confirm a complete match.

| Game | What matches | What still differs |
| --- | --- | --- |
| Windows 95 | The EXE and DLL on the 1996, 1997 and 1999 CDs, including all 977 [timestamps](tools/period/README.md#reproduce-the-win95-dates) | None when built with the original dates |
| Windows 3.1 | The EXE and DLL on the 1995, 1996, 1997 and 1999 CDs | None with the [Borland DOS IDE](tools/period/README.md#windows) |
| DOS Deluxe 3.0, 3.0.1 and demo | All three link with the [private libraries](src/otdos/README.md#try-the-dos-linker). The linker reproduces each game’s original name and date. | All game code matches. The complete EXEs match only with [private rebuilt libraries](src/otdos/README.md#what-matches-so-far), which are not included. With the older Genus kit they [still differ](docs/decompilation-metrics.md#linking-with-all-five-libraries). |
| Macintosh CD | All 499,083 bytes on the 1995, 1996, 1997 and 1999 CDs | None with the SE build and IIci sound edit |
| Macintosh diskette 1.0 | All 395 resources and all 256 header bytes | Three bytes of memory addresses saved during registration. An [optional step](tools/period/mac/se/README.md#optional-prepare-the-memory-state-for-diskette-10) that sets up the emulated Mac's memory first gives a full match. |
| Macintosh diskette 1.2 | All 415 resources and all 256 header bytes | Memory addresses and an open file number in the resource map |
| Macintosh demo 1.3 | All 415 resources and all 256 header bytes | Memory addresses and an open file number in the resource map |

For Mac CDs, choose `Oregon Trail CD` at the top level of the disc. The copy in `Macintosh HD Install` has different Finder information.

Each Mac application stores the whole game in its **resource fork**, a part of classic Mac files that some copying tools discard. Its ordinary data fork is empty. The [optional Macintosh Plus build](tools/period/README.md#reproduce-the-mac-resource-directory-order) reproduces the directory order, filenames and creation dates. With the original disk image it also recreates the complete file recovery record for diskette 1.0 and the demo.

Five bytes in each Mac CD file record a memory address and a file number. They depend on what was open on the Mac that saved the game. We used a [Macintosh SE](tools/period/mac/se/README.md#build-the-cd-in-mpw-shell) to build the application, then a [Macintosh IIci](tools/period/mac/se/README.md#save-the-cd-on-a-macintosh-iici) to finish the sound edit. We [adjusted the desktop settings](docs/decompilation-metrics.md#opening-the-cd-on-a-macintosh-iici) using the 1997 file as a guide. The same settings worked on the other three CDs.

For diskette 1.0, the [Macintosh SE build](tools/period/mac/se/README.md#build-the-color-file-and-register-diskette-10) first builds *Oregon Color* and the game. The game then saves its own registration under System 6. On a [minimal SE installation](tools/period/mac/se/README.md#prepare-a-minimal-se-startup-disk) **three bytes differ** out of 475,442. The Mac used the same three memory slots for the first code segment, menu bar and first menu, but assigned them in a different order. All 395 resources match.

On diskette 1.2 and demo 1.3, the [optional MPW Shell build](tools/period/mac/se/README.md#package-diskette-12-and-demo-13) boots System 7 on an emulated Macintosh SE. For diskette 1.2, prepare the files with `MAC_ICONS=1` to restore the icon position from when the game was saved. All **124 remaining differences** are in the resource map.

For the demo, [finishing registration on a simulated Plus](tools/period/mac/se/README.md#finish-the-demo-registration-on-a-plus) also reproduces the complete file header. All **166 remaining differences** describe files and memory in use when the application was saved. The [comparison table](docs/decompilation-metrics.md#where-do-the-mac-files-still-differ) counts them in full.

The [Mac 1.3 demo and diskette 1.2](docs/decompilation-metrics.md#could-the-13-demo-have-started-as-a-copy-of-diskette-12) contain identical program code. We reproduced the demo’s resource contents and layout by updating a freshly built copy of 1.2. The regular demo build needs only the demo itself.

See the [Windows 95 progress report](build/report.json) for individual functions. The [verification notes](docs/decompilation-metrics.md) explain what earlier reconstruction scripts changed.

This is an unofficial preservation project. Original game media, extracted artwork, SDKs and build products stay local. The reconstruction includes game-derived identifiers, constants, short labels and tables. See [license scope and third-party notices](LICENSE_SCOPE.md).
