# The Oregon Trail for Windows and Macintosh

This project reconstructs the source code for several releases of *The Oregon Trail*. You can [read how a river crossing works](src/otmac12/river.c), [follow a day on the trail](src/otmac12/model.c) or [explore the Windows hunting game](src/otwin32/hunt/) right here on GitHub. You do not need to install anything to read the code.

**Every game listed below rebuilds byte for byte.** We compile the reconstructed code, add the artwork, text and other resources from an original copy, then compare the complete application files with that copy. A match confirms what the compiler produced. The original authors may have used different names, comments or source files.

## Which version do I have?

| Original media | What’s on it | Build target |
| --- | --- | --- |
| Macintosh diskette 1.0 | [The early Mac game](src/otmac10/) | `mac10` |
| Macintosh diskette 1.2, two disks | [The later Mac game](src/otmac12/) and a separate color graphics file | `mac12` |
| CD 1.1, 1995 | [Windows 3.1](src/otwin16/) and the [full Macintosh CD game](src/otmac/) | `cd11` |
| Mac demo on the 1995 CD | [The 1.3 demonstration](src/otmac12/), separate from the full game | `mac13` |
| CD 1.2, 1996 and 1997 pressings | [Windows 95](src/otwin32/), [Windows 3.1](src/otwin16/) and [Macintosh CD](src/otmac/) | `win32`, `win16`, `mac` |

The numbers on the disc and inside the games can differ. The full Mac game on CD 1.1 identifies itself as CD 1.2. *Oregon Color 1.1* holds pictures. The 1.3 demo has the same 679 game routines as diskette 1.2, so the two builds use the same source. Their dialog boxes, registration information and other resources are verified against each copy separately.

## What do I need to build it?

You need **your own copy of the game**, a Windows build computer and the original development tools for the version you choose. This repository contains no playable download or compiler installation. The build checks the game files. It does not recreate an installer or an entire CD.

- For **Windows or the full Mac CD game**, start with the [build guide](src/README.MD). It lists the original files, compilers and commands for each platform.
- For **Mac diskettes, the 1.3 demo or the 1995 CD**, use the [edition guide](docs/recovery/mac-diskette.md). It explains how to preserve the Mac files and check the required inputs.
- To **understand the reconstruction**, see the [source guide](docs/recovery/source-hygiene.md). The technical reports are optional reading.

## How complete is each build?

| Game | Game routines matched | Files checked |
| --- | ---: | --- |
| Windows 95 | 857 / 857 | Executable and resource DLL |
| Windows 3.1 | 545 / 545 | Executable including Borland debug information, and resource DLL |
| Macintosh CD | 709 / 709 | 499,083 bytes |
| Macintosh diskette 1.0 | 675 / 675 | 475,442 bytes |
| Macintosh diskette 1.2 | 679 / 679 | 482,262 bytes |
| Macintosh 1.3 demo | 679 / 679 | 482,262 bytes |

Each Mac application stores the whole game file in its **resource fork**, a part of classic Mac files that some copying tools discard. Its ordinary data fork is empty. The [Windows checks](docs/decompilation-metrics.md), [Mac CD checks](docs/recovery/mac-build.md) and [diskette checks](docs/recovery/mac-diskette.md#accounting-for-every-program-byte) explain the comparisons. The [automated progress report](build/report.json) covers Windows 95 only.

This is an unofficial preservation project. Original game media, extracted artwork, SDKs and build products stay local. The reconstruction includes game-derived identifiers, constants, short labels and tables. See [license scope and third-party notices](LICENSE_SCOPE.md).
