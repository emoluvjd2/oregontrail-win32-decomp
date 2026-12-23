# Building the Mac diskettes, Mac demo and 1995 CD

The commands here use the modern reconstruction tools. To run the Apple and Borland tools directly, see the [period build guide](../../tools/period/README.md).

The historical comparison uses 21 C files per edition and four shared assembly files from [revision 3804a4e](https://github.com/emoluvjd2/oregontrail-win32-decomp/tree/3804a4ed4a62166add902931974264e8255628c7/src). It reads them from local Git history. For a shallow clone or source archive, put those original source directories under `a/historical/otmac10/` and `a/historical/otmac12/`. The comparison also needs the [historical shared Mac routines](mac-build.md). The current period builds read the working source trees and need no Git history.

Choose **one** game below. You need only the original files and development tools for that target. For the two full games on CD 1.1, skip to [CD 1.1](#cd-11). For Windows 95 or the later CD, see the [reference CD guide](../../src/README.MD).

## Find the Mac application

Classic Mac files have two parts, called forks. In these games the **resource fork** contains the entire application. The ordinary **data fork** is empty. If you copied a file to Windows and got zero bytes, go back to the Mac volume and export its resource fork with a tool that understands HFS. Keep the raw fork, without a MacBinary or AppleDouble wrapper.

Save each raw resource fork under the default name below, or point its variable at the original file in `a/otwin.local.mk`. The examples assume you have exported the resource forks already. Do not rename a zero-byte file or a whole disk image to `.rsrc`.

| Target | File on your media | Default file here | Override |
| --- | --- | --- | --- |
| `mac10` | `OREGON TRAIL/OREGON TRAIL` on the 1.0 diskette | `a/media/mac10.rsrc` | `MAC10_FORK` |
| `mac10` also needs | `Oregon Color` on HMC206 Disk 2 or alongside the CD demo | `a/media/oregon-color.rsrc` | `MAC10_COLOR` |
| `mac12` | `Oregon Trail` on HMC206 Disk 1 | `a/media/mac12.rsrc` | `MAC12_FORK` |
| `mac13` | `MECC Demos/MECC Products/Trails/Oregon Trail` on the Mac side of CD 1.1 | `a/media/mac13.rsrc` | `MAC13_FORK` |

For extra picture tests on the two later targets, set `MAC12_COLOR` or `MAC13_COLOR` to the appropriate raw `Oregon Color` fork.

*Oregon Color* is an extra set of graphics. Its version number, 1.1, identifies the pictures. The 1.0 game can run in monochrome, but reproducing the last 162 unused header bytes of this copy requires two picture fragments. Both known copies of *Oregon Color* work. For `mac12` and `mac13` the pictures are optional, used only for the additional decoder tests.

## Check the files and build

Use PowerShell 7 on Windows with GNU Make, Python 3.10 or newer, Capstone and Unicorn with M68K support. Install the two Python packages in the Python environment used for building. The compiler runs in WSL 2 with Linux Python 3, `mount` and `unshare`. The [WSL setup notes](mac-mpw-2026-12-14.md#rebuild) describe the required permissions. Keep your game files and kits in ignored folders.

Set up the [compiler files](#diskette-compiler-inputs) once. From the repository root, check paths and file hashes before starting a build. Substitute `mac10` or `mac13` to check another edition.

```powershell
mingw32-make -f MAKEFILE reconstruct TARGET=mac12 CHECK_INPUTS=1
mingw32-make -f MAKEFILE reconstruct TARGET=mac12
```

The first command checks the local files. The second runs the compilers and verifies every byte. An input error usually means a missing resource fork, a file from the wrong SDK, or a text editor that changed Mac line endings. The file check does not run WSL or test its permissions.

Find the new `mpw31-*` folder under `a/release/mac12/`, or the corresponding folder for your target. It contains `Oregon Trail.rsrc`, an empty `Oregon Trail.data` and `comparison.json`. The report lists each routine’s offset, size and hash. A successful build prints the number of bytes in the complete resource fork. Keep the output private with your copy of the game.

| Target | Game routines | Program bytes | Full application | SHA-256 of the resource fork |
| --- | ---: | ---: | ---: | --- |
| [mac10](../../src/otmac10/) | 675 | 176,204 | 475,442 | `8c116a888d3ad6d4b8ab3c3f06a6157be4ae9dff8221ef1b2945df9c3d4183f5` |
| [mac12](../../src/otmac12/) | 679 | 179,186 | 482,262 | `2a6d5d1091ba3f469b3d0cc7e3b5791de149340349059ced492a763705b1b216` |
| [mac13](../../src/otmac12/) | 679 | 179,186 | 482,262 | `583a3c137cdfd183d7d3375a7a414ebb06d5ee883e0f7ad624ee34c7c98f3b41` |

## Diskette compiler inputs

Use the [tool path settings](../../src/README.MD) in `a/otwin.local.mk`. The following example shows the default kit folders. Keep the two MPW compiler versions separate. Copy the original SDK files locally without converting their line endings.

```makefile
MPW_CONTROLS := a/mpw31-kit
MPW_KIT := a/mpw-kit
MPW_LIBS := a/mpw-libs
```

1. **MPW_CONTROLS** holds the [MPW C 3.1 control kit](mac-build.md#the-three-control-manager-resources). Add the 3.1 CIncludes data forks for Dialogs, DiskInit, Errors, Events, Files, Fonts, Lists, Menus, OSEvents, Palettes, QDOffscreen, Retrace, Scrap, SegLoad, Sound, TextEdit, ToolUtils and Windows. Keep the `.h` extensions.
2. In that same folder put these 3.2.3 CIncludes copies with `323` before the extension, as in `Files323.h`. Use Aliases, AppleEvents, AppleTalk, Desk, EPPC, Files, GestaltEqu, Lists, Memory, Notification, OSUtils, PPCToolBox, Processes, StandardFile, Traps and Types. Add the Pascal interfaces `Memory323.p` and `Retrace323.p`. **For mac12 and mac13**, also add `Power323.h`, `QDOffscreen323.h` and [mps-nearest](mac-mpw-2026-12-14.md#build-inputs). This runner reproduces the rounding of the rafting constants.
3. **MPW_KIT** supplies [MPW C 3.2.4 and its headers](mac-mpw-2026-12-14.md#build-inputs) for shared pixel tables, plus MPW Asm 3.2.2 for the assembly routines. Include `Asm.data` and `Asm.rsrc`. The diskette targets do not use Rez or Apple Link.
4. **MPW_LIBS** holds the [five runtime and interface objects](mac-runtime.md) and [MacApp.lib](mac-build.md#building-the-list-definition). Add the MPW 3.1 data fork `Libraries/CLibraries/CRuntime.o` under the name `CRuntime310.o`. Use both `CRuntime310.o` and `Runtime310.o`. Unicorn runs the SDK routine that creates the six-byte list definition, even when the extra decoder tests are off.

The [compiler manifest](../../tools/otmatch/mac_mpw_guest.py) specifies each input and its SHA-256. The original project files and headers are unknown. The build combines declarations from verified SDKs in temporary copies to reproduce the System 7 file dialogs, Apple Events, AppleTalk and memory calls. The later tree adds Power Manager calls and offscreen graphics. A byte match establishes a working combination of tools.

## CD 1.1

The 1995 hybrid CD contains the Windows 3.1 game and the full Macintosh **CD 1.2** game. It also carries the separate Mac 1.3 demo. Build the demo with `mac13`. The 1995 disc contains no Windows 95 release.

Use the [Windows 3.1 tools](../../src/README.MD#windows-31) including the Borland DOS IDE and the [full Mac CD tools](../../src/README.MD#macintosh). The 1995 target needs **only CD 1.1 as game media**. Extract the following files from the Windows and Mac volumes. The empty data file is intentional.

```text
a/media/cd11/
    OTWIN/OREGON.EXE
    OTWIN/OREGONSP.DLL
    Macintosh/data/Oregon Trail CD
    Macintosh/resource/Oregon Trail CD
```

Run `mingw32-make -f MAKEFILE reconstruct TARGET=cd11`. Set `CD11` to a different root folder if needed. Look under `a/release/cd11/cd11-*/game/` for the verified copies and `comparison.json`.

The Windows resource builder derives 190 preload lengths from this disc’s own bitmap data and fixed-size records. The Mac verifier generates a temporary copy with the later Finder position so it can use the same checks as CD 1.2. It then writes the 1995 position into the new archive header and checks the result against the original 1995 fork.

| Game file | Bytes | SHA-256 |
| --- | ---: | --- |
| `OTWIN/OREGON.EXE` | 4,624,766 | `23adb17ea40a7590593b188d789ddc54d4af9dead4546b310b92bf9edc81a724` |
| `OTWIN/OREGONSP.DLL` | 23,676,416 | `54de3d5145545683510b84cc42396ec7ac675724536cbfc601458c58bfa6143b` |
| `Macintosh/resource/Oregon Trail CD` | 499,083 | `6e1753f7f4360a44a45fbdfdb10d4be1ba79e7e9fe20fc4b3dc80fd89bb93564` |

The [CD build](../../tools/otmatch/build_cd11.py) compares all three files including the Windows debugging records. The two Windows files agree across all four CDs. The Mac CD application has 28 program resources and 395 other resources with identical contents across the discs. Six bytes outside the resources differ between 1995 and 1997. Both saved copies of the Finder icon location changed from unplaced (−1, −1) to (6, 106). The [four CD comparisons](../decompilation-metrics.md#where-was-the-cd-icon-before-distribution) include these bytes.

## Why the demo and diskette share source

The 1.2 diskette and 1.3 demo have 415 resources each. All 22 CODE resources, three controls and the list definition agree. The [registration code](../../src/otmac12/about.c) and [configuration code](../../src/otmac12/config.c) already contain branches for a demonstration. Only six resource payloads differ. They are `vers` 1, `ORGN` 0, `MECC` 4 and the dialog item lists `DITL` 2001, 2006 and 2101. The two files also have distinct Finder records and saved handles. Comparing just the instructions would miss these differences.

A separate application copy reports version 1.1 in both `vers` 1 and `ORGN` 0. Its 406 resources include the same 22 `CODE` resources as 1.2. Of the 397 identical payloads, all retain their relative order. The nine changed entries cover three dialogs, their item lists, registration and version information. Version 1.2 adds nine dialog appearance resources.

This is evidence for a 1.1 **game**, separate from the 1.1 *Oregon Color* graphics. The catalog dates the surviving file to 1998 and a date in the reserved header points to 2010. Every resource has a saved handle. The copy does not establish a release date or the contents of a factory diskette. It is outside the build totals.

The 1.0 diskette has a separate [source tree](../../src/otmac10/). For example, the later game adds a two-byte sender route to each message, reducing the maximum fragment payload from 572 to 570 bytes. The temporary display record used to wrap a journal entry grows from 238 to 272 bytes. Those sizes describe a screen buffer. Saved journals use variable-length entries.

## Accounting for every program byte

The [builder](../../tools/otmatch/build_mac10.py) compiles 21 C files per tree. It uses a separate [1.0 symbol map](../../tools/otmatch/mac10_layout.py) and [later symbol map](../../tools/otmatch/mac12_layout.py). The linker resolves references from the objects, supplies the libraries and requires contiguous ranges with no overlaps or holes. The comparison checks each named range and then each entire resource.

| Part of the program | Diskette 1.0 | Diskette 1.2 and demo 1.3 |
| --- | ---: | ---: |
| C game procedures | 156,748 (665 routines) | 159,580 (669 routines) |
| Ten assembly procedures | 2,614 | 2,614 |
| Four pixel tables compiled from C | 228 | 228 |
| Twenty segment headers | 80 | 80 |
| MPW startup and libraries | 4,756 | 4,756 |
| `CODE 0` jump table | 3,440 (428 entries) | 3,400 (423 entries) |
| `CODE 21` initializer and data | 3,488 | 3,678 |
| Three controls and a list definition | 4,850 | 4,850 |
| **All 26 program resources** | **176,204** | **179,186** |

The [A5 linker](../../tools/otmatch/mac10_data.py) collects global data from the compiled objects. Repeated declarations must have the same size and bytes. The 1.0 build has 554 game declarations and the later one has 566. The linker trims leading and trailing zeros per declaration. The initializer restores 208 or 214 nonzero ranges respectively and adjusts three pointers when the program starts.

The [source reader](../../tools/otmatch/disk_source.py) supplies missing prompts and palette values from the selected application before compilation. The controls also get two button pictures from that copy. The game procedures come from the reconstructed source. The fork writers add 369 other resources in 1.0 or 389 in the later editions.

The [1.0 writer](../../tools/otmatch/mac10_fork.py) rebuilds a 5,066-byte resource map. Its reserved header includes 162 bytes from `Imag` 19163 and 19164 in *Oregon Color*. The [later writer](../../tools/otmatch/mac12_fork.py) rebuilds a 7,415-byte map and preserves 162 unused bytes from the supplied application header. The latter bytes also occur in Finder CODE 112 from the 1.0 system disk. They lie outside every game resource. Neither a separate Finder copy nor the 1.0 disk is required for the later targets.

### Grow-zone callback

[ReleaseReserve](../../src/otmac10/main.c) frees an emergency handle and
asks the Memory Manager if the original allocation can now succeed.
Its 192-byte procedure saves the caller's A5, installs the game's A5 and
restores the caller's A5 before a successful return. At the last step
the diskette combines a C call with the stack operation of the older
Pascal `SetA5`. Stock 3.1 generates 194 bytes and stock 3.2.3 generates
188. The temporary header uses the C declaration and the entire 3.1
implementation. No inspected stock header has that combination.

The [68000 test](../../tools/otmatch/check_mac10_reserve.py) runs the
linked callback with and without a protected handle. It simulates
memory services, the string lookup and the alert. Both trials return 1
and restore A5. The inline call stores the application's A5 over the
saved D6, so D6 returns with the application address. The reconstruction
preserves this behavior. Its effect in a running game remains unknown.

### Why ten procedures still use assembly

The [CD comparison sources](../../src/otmac/experimental/) also served
as trials under MPW C 3.1. The diskette link uses the following routines.

| Entry | Diskette bytes | Evidence from the C trial |
| --- | ---: | --- |
| [CopyString and EditString](../../src/otmac10/strings.a) | 30 and 142 | C produced 38 and 260. The diskette EditString uses A4 without saving it. The CD saves A4. |
| [Three field and run decoders](../../src/otmac10/fields.a) | 152, 134 and 104 | C produced 222, 158 and 110. The game saves the whole integer register set, including the stack pointer. |
| [TransferBits](../../src/otmac10/transfer.a) and [ClearBackground](../../src/otmac10/background.a) | 1,280 and 694 | C split the common frame and local fill loops into separate calls. Its switch layout also differs. |
| [System callbacks](../../src/otmac/callbacks.a) | 22, 28 and 28 | C produced 48 each. These entries receive an address in A0 and install the game's A5. |

Both diskette trees lack the CD's two separate row procedures. On five
Pascal returns, `OPT NONE` keeps the written `ADDA.W` stack adjustment
and `OPT ALL` immediately restores normal optimization. Otherwise this
assembler substitutes the CD game's `LEA`. These directives reproduce
the instruction choice. They do not establish the original assembler
version or spelling. See also the [CD assembly review](mac-assembly-review.md).

### Decoder tests

Add `MAC_CHECK_68K=1` to test the linked memory callback and decoder in Unicorn. The [decoder check](../../tools/otmatch/check_mac10_unpack.py) exercises 1,730 generated inputs. With *Oregon Color* it also decodes 218 frames. All 2,071,364 output bytes including row padding hash to `40deef7bde80a940c19952948ca3bd9f567b8d5e4a6db5c10c9b922c176582ad`. These checks exercise isolated routines. They do not run a full session on a classic Mac.
