# Building the three versions

Use GNU Make on Windows. Run the commands here from the repository root with PowerShell 7 and Python 3.10 or later. Each release owns its own project headers and implementation. Compare behavior and symbols between ports, then verify any change with the compiler and CD for that port.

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

The last file is the classic Mac application. Its data fork is empty. On Windows the build reads the 499,083-byte `AFP_Resource` stream. If only a separate raw resource fork is available, use the [Mac build driver](../tools/otmatch/build-release-mac.py) with `--fork`.

## Tool paths

Make looks for the Windows tools under `a/toolchains/`. Git ignores the entire `a/` directory. To use existing installations, set the variables below in the environment, in `a/otwin.local.mk` or on the Make command line. The local file overrides environment variables and command-line values take precedence over both. Relative paths start at the repository root. Leave spaces unquoted in the local file. The recipes quote the paths.

This example uses the default Windows paths and supplies both optional Mac kits.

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

Both Windows builds resolve the 74 `OT_TEXT_` names for their version from the matching executable with [cd_messages.py](../tools/otmatch/cd_messages.py). The Mac compiler gets its two button bitmaps and two application alerts from the original resource fork. The release drivers do this automatically. These inputs stay in the local build directory.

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

Install Python Capstone. The [MPW C build notes](../docs/recovery/mac-mpw-2026-12-14.md#build-inputs) give the exact offline compiler, WSL and emulator inputs. Use both mps runners. The main game's extended constants require the patched runner. Put the [Apple object files](../docs/recovery/mac-runtime.md) in `MPW_LIBS` and the [MPW 3.1 control kit](../docs/recovery/mac-build.md#the-three-control-manager-resources) in `MPW_CONTROLS`.

```powershell
mingw32-make -f MAKEFILE TARGET=mac
```

Use `MAC_REQUIRE_COMPLETE=1` to require a full resource fork. Leaving either optional kit path blank produces a comparison of only the available components. Supplying an incomplete or different kit can fail the input checks.

## Combined build and outputs

After extracting the Windows 95 resources, use `mingw32-make -f MAKEFILE all` or `mingw32-make -f MAKEFILE TARGET=all`. The [source makefile](MAKEFILE) also works from this directory with the same target flags. Use a fresh `OUT` directory under `a/` to keep runs separate. The default is `a/release`.

| Target | Output relative to OUT |
| --- | --- |
| Win95 EXE | `win32/products/cd-order/OREGON.cd.exe` |
| Win95 DLL | `win32/products/OREGON32-DLL-repro.dll` |
| Win95 function comparison | `win32/cd-pair.csv` |
| Win16 EXE with complete debug records | `win16/ide-*/abi/OREGON.EXE` |
| Win16 DLL | `win16/ne-*/dll/OREGON.DLL` |
| Mac inspection fork | `mac/mac-*/Oregon Trail.partial.rsrc` |
| Mac linked and missing ranges | `mac/mac-*/resource-map.json` |

The drivers test static output. DOSBox-X runs the Borland build tools. The MPW emulator runs the Mac compiler. Neither comparison includes a gameplay session.
