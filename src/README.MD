# Building the three versions

Use GNU Make on Windows. Run the commands here from the repository root with PowerShell 7 and Python 3.10 or later. Each release owns its own project headers and implementation. Compare behavior and symbols between ports, then verify any change with the compiler and CD for that port.

The [source guide](../docs/recovery/source-hygiene.md) explains which names survive on the CD, how to read the hunting scene IDs and where compiler matching still affects the code.

## Original inputs

Preserve the CD layout below. Only the targets you build need their original files. Windows 3.1 also uses the Windows 95 EXE to check sizes of shared resources.

```text
Sample/Oregon Trail CD/
    OTWIN32/Oregon32.exe
    OTWIN32/OREGON32.DLL
    OTWIN/OREGON.EXE
    OTWIN/OREGONSP.DLL
    Oregon Trail CD.exe
```

The last file is the classic Mac application. Its data fork is empty. On Windows the build reads the 499,083-byte `AFP_Resource` stream. Alternatively, set `MAC_FORK` to a separately preserved raw application fork or `MAC_CD` to your [hybrid disc image](../docs/recovery/mac-build.md#reading-the-macintosh-partition) in the supported CHD format. Only the image includes the extra HFS graphics files used in the optional decoder tests.

## Tool paths

Make looks for the Windows tools under `a/toolchains/`. Git ignores the entire `a/` directory. To use existing installations, set the variables below in the environment, in `a/otwin.local.mk` or on the Make command line. The local file overrides environment variables and command-line values take precedence over both. Relative paths start at the repository root. Leave spaces unquoted in the local file. The recipes quote the paths.

This example uses the default Windows paths and sets all three Mac kit paths.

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

### Text and artwork

Both Windows builds resolve the 74 `OT_TEXT_` names for their version from the matching executable with [cd_messages.py](../tools/otmatch/cd_messages.py). The Mac build takes [two button images, a palette table and 13 messages](../docs/recovery/mac-build.md#data-read-from-the-supplied-cd) from the verified resource fork. The release drivers do this automatically. These inputs stay in the local build directory.

### Windows 95

Use Visual C++ 4.0 and its original include and library directories. The host resource extractor uses a current C++20 compiler. The default is MinGW g++. Set `CXX` to the compiler executable if needed.

```powershell
mingw32-make -f MAKEFILE resources
mingw32-make -f MAKEFILE TARGET=win32
mingw32-make -f MAKEFILE report
```

The first command writes the two resource files from the original CD in physical order. The second builds the comparison DLLs and the two products. The last command regenerates the Win32 progress report after checking the products. It requires the default output path. For a custom build use `python -B tools/otmatch/gen_decomp_dev_report.py --results PATH/TO/cd-pair.csv`.

When running the PowerShell tools directly, set `$env:VC4` to the directory containing `BIN`, `INCLUDE` and `LIB` or use the default `a/toolchains/vc4`. The standalone scripts do not read Make variables from `a/otwin.local.mk`. The optional modern compiler comparison accepts `-DevShell` or `$env:OTWIN_VS_DEVSHELL` for the path to `Launch-VsDevShell.ps1`. It also recognizes `$env:VSINSTALLDIR`.

### Windows 3.1

Use the Borland C++ 3.1 DOS toolchain, the matching IDE kit ZIP, Borland C++ 5.0 and DOSBox-X SDL2. The 3.1 BIN folder needs BCC, TLINK, DPMI16BI.OVL, DPMILOAD.EXE and DPMIMEM.DLL. Keep the matching headers and libraries. BC5 provides the resource linker, headers and the compiler for the small DLL runtime.

```powershell
mingw32-make -f MAKEFILE TARGET=win16 COMPILER=bc31ide
```

The complete build uses the [debug declaration conversion](../docs/decompilation-metrics.md#borland-debug-records). `TARGET=win16` alone runs the command-line compiler comparison through all bytes before the debug directory. `TARGET=win16-dll` stops after checking the entire DLL. Leave `PRESERVE_SYMBOLS=0` for the full IDE build. The optional archival copy with original symbols is excluded from these results.

### Macintosh

Install Python Capstone and Unicorn with M68K support. Follow the [WSL and MPW setup](../docs/recovery/mac-mpw-2026-12-14.md#build-inputs). The complete build uses the following kits.

| Setting | Contents |
| --- | --- |
| `MPW_KIT` | MPW C 3.2.4, headers, ToolServer and both mps runners. Add both MPW Asm 3.2.2 forks as `Asm.data` and `Asm.rsrc`. |
| `MPW_LIBS` | The [five MPW library files](../docs/recovery/mac-runtime.md#reproduce-the-build) and the [MacApp 3.0.1 library](../docs/recovery/mac-build.md#building-the-list-definition) as `MacApp.lib`. |
| `MPW_CONTROLS` | The separate [MPW C 3.1 control kit](../docs/recovery/mac-build.md#the-three-control-manager-resources). |

```powershell
mingw32-make -f MAKEFILE TARGET=mac MAC_REQUIRE_COMPLETE=1
```

The strict build checks all 499,083 bytes against the original. Omitting the strict flag allows a partial comparison with fewer kits. The build rejects incorrect inputs. A partial fork omits unfinished resources and is for inspection only.

For optional [68000 tests](../docs/recovery/mac-build.md), add `MAC_CHECK_68K=1`. Supplying `MAC_CD` also tests 1,400 color frames and 676 additional monochrome records. To compare the linked resources with Apple tools, put the Rez 3.2.1 resource fork in `MPW_KIT` as `Rez.rsrc` and set `MPW_LINK_KIT` to the separate [Link kit](../docs/recovery/mac-build.md#checking-the-objects-with-apple-link). The project linker reproduces the disc layout.

```powershell
mingw32-make -f MAKEFILE TARGET=mac MAC_CD=a/input/OTCD.chd MAC_CHECK_68K=1 MAC_REQUIRE_COMPLETE=1
mingw32-make -f MAKEFILE mac-main-c
mingw32-make -f MAKEFILE mac-animator-c
```

The last two commands run the [Main](../docs/recovery/mac-main-c.md) and [Animator](../docs/recovery/mac-animator-c.md) C comparisons separately. They read the default application stream or `MAC_FORK`. To test all 12 assembly entries under eight MPW C configurations, follow the [compiler comparison](../docs/recovery/mac-assembly-review.md#repeat-the-compiler-comparison).

## Combined build and outputs

After extracting the Windows 95 resources, use `mingw32-make -f MAKEFILE all` or `mingw32-make -f MAKEFILE TARGET=all`. The [source makefile](MAKEFILE) also works from this directory with the same target flags. Use a fresh `OUT` directory under `a/` to keep runs separate. The default is `a/release`.

| Target | Output relative to OUT |
| --- | --- |
| Win95 EXE | `win32/products/cd-order/OREGON.cd.exe` |
| Win95 DLL | `win32/products/OREGON32-DLL-repro.dll` |
| Win95 function comparison | `win32/cd-pair.csv` |
| Win16 EXE with complete debug records | `win16/ide-*/abi/OREGON.EXE` |
| Win16 DLL | `win16/ne-*/dll/OREGON.DLL` |
| Complete Mac application fork | `mac/mac-*/Oregon Trail CD.rsrc` |
| Partial Mac inspection fork | `mac/mac-*/Oregon Trail.partial.rsrc` |
| Mac linked and missing ranges | `mac/mac-*/resource-map.json` |

The release checks compare files byte for byte. DOSBox-X runs the Borland build tools and the MPW emulator runs the Macintosh toolchain. The optional 68000 tests exercise individual routines. They do not run a full gameplay session.
