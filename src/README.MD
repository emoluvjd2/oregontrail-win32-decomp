# Reference CD inputs and earlier reconstructions

Use the [period build guide](../tools/period/README.md) to reproduce the current results. This page describes the local inputs and the separate `reconstruct` targets for Windows 3.1 and Mac. Those older workflows use modern scripts for layout and symbol conversion. Their output is excluded from the period build totals. The historical Win16 fragment comparisons and [historical Mac comparisons](../docs/recovery/mac-build.md) need revision `3804a4e` in local Git history. A full clone includes it. The period builds use current source files and work without that history. This also applies to `reconstruct-all` and the CD 1.1 reconstruction.

For a [guided build](../tools/period/README.md#guided-build) select the original application in `BUILD.CMD`. Windows 3.1 needs only the two files in `OTWIN`. The table below describes the extra requirements of the **earlier reconstruction** commands.

| Build | Files from the reference CD | Tools to supply |
| --- | --- | --- |
| [Windows 95](#windows-95) | Both files in `OTWIN32` listed below | Visual C++ 4.0 |
| [Windows 3.1](#windows-31) | Both files in `OTWIN` plus `Oregon32.exe` for shared resource sizes | Borland C++ 3.1 with the DOS IDE, Borland C++ 5.0 and `gcc` from MinGW-w64 |
| [Macintosh](#macintosh) | The Mac application's resource fork, or a supported disc image | MinGW-w64 with `gcc`, two MPW compiler kits, MPW Asm, Apple libraries and two Python packages |

Run GNU Make (`mingw32-make` in these examples) from a Windows command prompt in the folder containing the top-level [MAKEFILE](../MAKEFILE). Only the earlier reconstructions and the separate checks need Python 3.10 or later.

```bat
mingw32-make --version
```

## Earlier releases and the demo

For **DOS Deluxe** on diskette or CD, including the DOS demo, use the [DOS guide](otdos/README.md). Its `DOS_KIT` setting selects a Borland C++ 3.1 installation with the DOS headers, startup object and runtime library.

For a **Mac diskette** (1.0 or 1.2), the **Mac 1.3 demo** or **CD 1.1**, start with the [edition guide](../docs/recovery/mac-diskette.md). It lists their media, compiler files and separate targets. The diskette reconstruction commands support `CHECK_INPUTS=1` to find missing files before a build.

## Original inputs

Copy the files for your target into this layout. Keep the original names and
use [the reference hashes](../docs/decompilation-metrics.md#cd-hashes) to
check the edition. The build uses your copy for text, artwork and verification.

```text
Sample/Oregon Trail CD/
    OTWIN32/Oregon32.exe
    OTWIN32/OREGON32.DLL
    OTWIN/OREGON.EXE
    OTWIN/OREGONSP.DLL
    Oregon Trail CD.exe
```

**Mac users** can skip this directory if using `MAC_FORK` or `MAC_CD`.
The last file above is a classic Macintosh application. Its ordinary file
contents are empty. The program and assets live in a second part called the
*resource fork*. A normal Windows copy can lose it.
[Choose a Mac input](../docs/recovery/mac-build.md#choose-one-copy-of-the-application)
before building.

## Tool paths

The current build reads `local/otwin.local.mk` first and falls back to `a/otwin.local.mk`. The older reconstruction commands read only `a/otwin.local.mk`. Create a settings file to point at
your own tools. Copy only the settings you need. The Windows lines below show
the defaults. For a direct Mac build, point all four MPW settings to your private kits and set the [input fork for your edition](../tools/period/README.md#choose-a-game).

```make
VC4 := a/toolchains/vc4
RESOURCES := a/resources
BC31_BIN := a/toolchains/bc31/BIN
BC31_INCLUDE := a/toolchains/bc31/INCLUDE
BC31_LIB := a/toolchains/bc31/LIB
BC31_IDE_KIT := a/toolchains/bc31/BCPP31.ZIP
BC5_BIN := a/toolchains/bc5/BIN
BC5_INCLUDE := a/toolchains/bc5/INCLUDE
MPW_KIT := a/mpw-kit
MPW_LIBS := a/mpw-libs
MPW_CONTROLS := a/mpw31-kit
MPW_LINK_KIT := a/link-kit
```

Paths start at the repository root. Leave spaces unquoted in the local file.
On the command line quote the whole setting if it contains spaces, for example
`"VC4=a/tools/Visual C++ 4"`. Command-line settings take priority over the
local file, which takes priority over environment variables. You can also set
`PYTHON` for the optional comparisons.

Git ignores `a/` and `Sample/`. Keep compilers, original files and generated
outputs there. The Windows builds [read 74 text entries](../tools/period/messages.c)
per version from their respective executables. The Mac build reads
[two button images, a palette and 13 messages](../docs/recovery/mac-build.md#data-read-from-the-supplied-cd)
from the fork. These steps are automatic.

## Windows 95

Use the [VC4 build](../tools/period/README.md#windows) for this game. The command below compiles the resource reader and the game from source. The second command reads both files and the linker maps to update [the progress report](../build/report.json).

```bat
mingw32-make -f MAKEFILE TARGET=win32
mingw32-make -f MAKEFILE report
```

Keep the period `MSVCRT40.DLL` beside `LINK.EXE` in the private VC4 kit, or point `VC4_CRT` to the DLL. Windows can supply a newer compatibility library under the same filename that sorts imports differently. See the [Win95 comparison](../docs/decompilation-metrics.md#windows-95) for measurements and the status of the old correction scripts.

## Windows 3.1

The complete build uses both generations of Borland tools. A small
[simulated PC](../tools/period/dos/native/README.md) runs the DOS tools, including
the original development environment (IDE).
Keep the matching header and library directories from each installation.

| Setting | Required files for the reference build |
| --- | --- |
| `BC31_BIN` | `BC.EXE`, `TLINK.EXE`, `DPMI16BI.OVL`, `DPMILOAD.EXE`, `DPMIMEM.DLL`. The alternate Win16 build also needs `BCC.EXE`. |
| `BC31_INCLUDE` | Borland C++ 3.1 headers |
| `BC31_LIB` | `C0DL.OBJ`, `C0WL.OBJ`, `CWL.LIB`, `IMPORT.LIB` |
| `BC31_IDE` | Path to DOS `BC.EXE` for the exact period build if it is outside `BC31_BIN` |
| `BC31_IDE_KIT` | For the historical reconstruction only, the original ZIP containing `BIN/BC.EXE` and `BIN/TCHELP.TCH` |
| `BC5_BIN` | Borland C++ 5.0 tools including `BCC.EXE`, `TLINK.EXE`, `RLINK.EXE`, `RTM.EXE`, `DPMI16BI.OVL` |
| `BC5_INCLUDE` | Borland C++ 5.0 headers, including `DOS.H` |
| `DOSBOX` | For the historical comparison only, path to the DOSBox-X SDL2 executable |

Use the [period build](../tools/period/README.md#windows) for both exact game files. It only needs `OREGON.EXE` and `OREGONSP.DLL` from the original disc.

```bat
mingw32-make -f MAKEFILE TARGET=win16 COMPILER=bc31ide
mingw32-make -f MAKEFILE verify TARGET=win16
```

### Historical Win16 comparison

```powershell
mingw32-make -f MAKEFILE reconstruct TARGET=win16 COMPILER=bc31ide
```

This command verifies the DLL, builds the EXE with the command-line compiler
and the IDE, and checks the [debug declaration conversion](../docs/decompilation-metrics.md#borland-debug-records).
Use the EXE in the IDE run's **`abi`** folder for the full match.
The default `PRESERVE_SYMBOLS=0` leaves the optional archival copy disabled.

For a shorter check, `TARGET=win16` without the IDE option verifies the DLL
and the EXE through the last byte before its debug directory.
`TARGET=win16-dll` stops after checking the entire DLL. It still uses the
three original files, Borland 3.1 libraries, Borland 5 tools and headers,
and DOSBox-X. Neither command needs the IDE ZIP.

## Macintosh

Follow the [Mac setup checklist](../docs/recovery/mac-build.md#prepare-the-tools)
for Python packages, exact kit versions and folder contents.
Set the three MPW paths in the local file as shown above.
Then run the **complete** comparison.

```powershell
mingw32-make -f MAKEFILE reconstruct TARGET=mac MAC_REQUIRE_COMPLETE=1
```

A successful strict build verifies all 499,083 bytes in the application's
resource fork. Without `MAC_REQUIRE_COMPLETE=1`, the command can also succeed
with an [incomplete inspection file](../docs/recovery/mac-build.md#how-to-read-a-build).
A wrong file or a missing file inside a selected kit can still stop the build.

For optional [68000 behavior tests](../docs/recovery/mac-build.md#optional-checks),
add `MAC_CHECK_68K=1`. The [Apple Link comparison](../docs/recovery/mac-build.md#checking-the-objects-with-apple-link)
and [Rez check](../docs/recovery/mac-build.md#program-resource-declarations)
are independent of the full-file comparison.

## Combined build and outputs

Use `mingw32-make -f MAKEFILE all` for the three direct builds. The following command runs the older Windows 3.1 and Mac CD reconstructions.

```powershell
mingw32-make -f MAKEFILE reconstruct-all MAC_REQUIRE_COMPLETE=1
```

The [source makefile](MAKEFILE) also accepts these reconstruction targets from this folder.
Use the top-level makefile for `resources` and `report`.
The default output directory is `a/release`. Set `OUT=a/test` for a separate
run. Each `*` below stands for a unique run identifier printed during the build.

| Result | Path under `OUT` |
| --- | --- |
| Windows 3.1 EXE with debug records | `win16/ide-*/abi/OREGON.EXE` |
| Windows 3.1 DLL | `win16/ne-*/dll/OREGON.DLL` |
| Complete Mac resource fork | `mac/mac-*/Oregon Trail CD.rsrc` |
| Partial Mac inspection fork | `mac/mac-*/Oregon Trail.partial.rsrc` |
| Mac resource coverage and gaps | `mac/mac-*/resource-map.json` |

These comparisons check the files. They do not run a gameplay session.
See [how the results are measured](../docs/decompilation-metrics.md) or the
[source guide](../docs/recovery/source-hygiene.md) for names, comments and
compiler-specific choices.
