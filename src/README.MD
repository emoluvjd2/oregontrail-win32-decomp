# Building the game

For CD 1.2, choose the platform you want to rebuild. Each has its own source, original files
and compiler. You can build one without setting up the other compilers.

| Build | Files from the reference CD | Tools to supply |
| --- | --- | --- |
| [Windows 95](#windows-95) | Both files in `OTWIN32` listed below | Visual C++ 4.0 and a modern C++20 compiler |
| [Windows 3.1](#windows-31) | Both files in `OTWIN` plus `Oregon32.exe` for shared resource sizes | Borland C++ 3.1 with the DOS IDE, Borland C++ 5.0 and DOSBox-X SDL2 |
| [Macintosh](#macintosh) | The Mac application's resource fork, or a supported disc image | WSL 2, two MPW compiler kits, MPW Asm, Apple libraries and two Python packages |

Run the commands in PowerShell 7 on Windows, from the folder containing the
top-level [MAKEFILE](../MAKEFILE). Use GNU Make (`mingw32-make` in these
examples) and Python 3.10 or later. Check that the commands are available
before setting up the older compilers.

```powershell
mingw32-make --version
python --version
pwsh --version
```

## Earlier releases and the demo

For a **Mac diskette** (1.0 or 1.2), the **Mac 1.3 demo** or **CD 1.1**, start with the [edition guide](../docs/recovery/mac-diskette.md). It lists their media, compiler files and separate targets. The diskette commands support `CHECK_INPUTS=1` to find missing files before a build. The `all` command below covers only the three reference CD platforms.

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

The build reads `a/otwin.local.mk` if present. Create that file to point at
your own tools. Copy only the settings you need. The Windows lines below show
the defaults. For a complete Mac build **set all three MPW paths**. Only
`MPW_KIT` has a default.

```make
VC4 := a/toolchains/vc4
RESOURCES := a/resources
DOSBOX := a/toolchains/dosbox-x/dosbox-x.exe
BC31_BIN := a/toolchains/bc31/BIN
BC31_INCLUDE := a/toolchains/bc31/INCLUDE
BC31_LIB := a/toolchains/bc31/LIB
BC31_IDE_KIT := a/toolchains/bc31/BCPP31.ZIP
BC5_BIN := a/toolchains/bc5/BIN
BC5_INCLUDE := a/toolchains/bc5/INCLUDE
MPW_KIT := a/mpw-kit
MPW_LIBS := a/mpw-libs
MPW_CONTROLS := a/mpw31-kit
```

Paths start at the repository root. Leave spaces unquoted in the local file.
On the command line quote the whole setting if it contains spaces, for example
`"VC4=a/tools/Visual C++ 4"`. Command-line settings take priority over the
local file, which takes priority over environment variables. You can also set
`PYTHON`, `POWERSHELL` and `CXX` to specific executables.

Git ignores `a/` and `Sample/`. Keep compilers, original files and generated
outputs there. The Windows builds [read 74 text entries](../tools/otmatch/cd_messages.py)
per version from their respective executables. The Mac build reads
[two button images, a palette and 13 messages](../docs/recovery/mac-build.md#data-read-from-the-supplied-cd)
from the fork. These steps are automatic.

## Windows 95

Keep the Visual C++ 4.0 `BIN`, `INCLUDE` and `LIB` directories together under
`VC4`. The compiler and linker use additional programs and DLLs in `BIN`.
A separate modern compiler builds the resource extractor. The default is
MinGW `g++`. Other compilers need to accept the same C++20 command-line flags.

```powershell
mingw32-make -f MAKEFILE resources
mingw32-make -f MAKEFILE TARGET=win32
```

The first command extracts the two Windows resource files in CD order.
Run it once for a given disc and `RESOURCES` directory. The second command
builds the review DLLs, links the final executable and DLL, and compares both
files and all 857 tracked functions against the CD.

**Optional report.** After a successful default build, run
`mingw32-make -f MAKEFILE report` to regenerate the Windows 95 progress report.
For a custom `OUT` directory such as `a/test`, use
`python -B tools/otmatch/gen_decomp_dev_report.py --results a/test/win32/cd-pair.csv`.

When calling the [release script](../tools/otmatch/build-release-win32.ps1)
directly, supply `-VcToolsRoot`, `-ResourceRoot` and `-OutputDirectory`.
Standalone PowerShell scripts do not read `a/otwin.local.mk`.
The optional modern compiler comparison accepts `-DevShell` or
`$env:OTWIN_VS_DEVSHELL` for the path to `Launch-VsDevShell.ps1`. It also
recognizes `$env:VSINSTALLDIR`.

## Windows 3.1

The complete build uses both generations of Borland tools. DOSBox-X runs the
DOS tools, including the original development environment (IDE).
Keep the matching header and library directories from each installation.

| Setting | Required files for the reference build |
| --- | --- |
| `BC31_BIN` | `BCC.EXE`, `TLINK.EXE`, `DPMI16BI.OVL`, `DPMILOAD.EXE`, `DPMIMEM.DLL` |
| `BC31_INCLUDE` | Borland C++ 3.1 headers |
| `BC31_LIB` | `C0DL.OBJ`, `C0WL.OBJ`, `CWL.LIB`, `IMPORT.LIB` |
| `BC31_IDE_KIT` | Original ZIP containing `BIN/BC.EXE` and `BIN/TCHELP.TCH` |
| `BC5_BIN` | Borland C++ 5.0 tools including `BCC.EXE`, `TLINK.EXE`, `RLINK.EXE`, `RTM.EXE`, `DPMI16BI.OVL` |
| `BC5_INCLUDE` | Borland C++ 5.0 headers, including `DOS.H` |
| `DOSBOX` | Path to the DOSBox-X SDL2 executable |

```powershell
mingw32-make -f MAKEFILE TARGET=win16 COMPILER=bc31ide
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
for WSL 2, Python packages, exact kit versions and folder contents.
Set the three MPW paths in the local file as shown above.
Then run the **complete** comparison.

```powershell
mingw32-make -f MAKEFILE TARGET=mac MAC_REQUIRE_COMPLETE=1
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

With all three toolchains configured, the following commands build and
verify the three reference CD targets in order.

```powershell
mingw32-make -f MAKEFILE resources
mingw32-make -f MAKEFILE all MAC_REQUIRE_COMPLETE=1
```

The [source makefile](MAKEFILE) also accepts the target flags from this folder.
Use the top-level makefile for `resources` and `report`.
The default output directory is `a/release`. Set `OUT=a/test` for a separate
run. Each `*` below stands for a unique run identifier printed during the build.

| Result | Path under `OUT` |
| --- | --- |
| Windows 95 EXE | `win32/products/cd-order/OREGON.cd.exe` |
| Windows 95 DLL | `win32/products/OREGON32-DLL-repro.dll` |
| Windows 95 function comparison | `win32/cd-pair.csv` |
| Windows 3.1 EXE with debug records | `win16/ide-*/abi/OREGON.EXE` |
| Windows 3.1 DLL | `win16/ne-*/dll/OREGON.DLL` |
| Complete Mac resource fork | `mac/mac-*/Oregon Trail CD.rsrc` |
| Partial Mac inspection fork | `mac/mac-*/Oregon Trail.partial.rsrc` |
| Mac resource coverage and gaps | `mac/mac-*/resource-map.json` |

These comparisons check the files. They do not run a gameplay session.
See [how the results are measured](../docs/decompilation-metrics.md) or the
[source guide](../docs/recovery/source-hygiene.md) for names, comments and
compiler-specific choices.
