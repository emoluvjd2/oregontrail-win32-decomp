# How the reference CD builds are verified

A complete match means that every byte of the rebuilt file agrees with the
original. This includes file headers, resources, alignment and, for the
Windows 3.1 executable, the compiler's debug information. Each build uses
[inputs from your own disc](../src/README.MD#original-inputs).

| Reference build | Complete check | Additional measurements |
| --- | --- | --- |
| Windows 95 | EXE and DLL | 788 EXE functions and 69 DLL functions at their original addresses |
| Windows 3.1 with `COMPILER=bc31ide` | EXE and DLL | 545 EXE functions, 12,185 source-line records and 10,815 definition records |
| Macintosh with `MAC_REQUIRE_COMPLETE=1` | Entire 499,083-byte application resource fork | 709 game routines and 28 program resources |

The [other editions](recovery/mac-diskette.md) have separate targets. The two 482,262-byte files use identical code but have different complete-file hashes.

The Windows 95 [release script](../tools/otmatch/build-release-win32.ps1)
checks every byte in each of the 857 function ranges at its original address.
Development builds also produce separate review DLLs. Those comparisons
allow certain addresses to change when the linker moves a function.
The final product checks allow no such differences.

The [Mac coverage table](recovery/mac-build.md#verified-coverage) accounts for
172,044 bytes of game routines and 191,944 bytes of program resources in
total. The latter includes the routines, lookup tables, runtime, controls
and other support data. The full fork also contains 395 resources from the
disc. These count toward the file comparison and are excluded from the
program total.

## CD hashes

These SHA-256 values identify the exact files used by the reference build.
If the hash of an original file differs, check the release and the way the
file was copied. For the Mac, hash the raw resource fork.

| Original | SHA-256 |
| --- | --- |
| Oregon32.exe | `c81585430a7918f64e4f1af13177c4b533a42179b508c43bb2ab5bcced24c35f` |
| OREGON32.DLL | `44982bcff6a5339e99e43ac07d4f41c144f1ab634deb8eba55f59afc0f06000d` |
| OREGON.EXE | `23adb17ea40a7590593b188d789ddc54d4af9dead4546b310b92bf9edc81a724` |
| OREGONSP.DLL | `54de3d5145545683510b84cc42396ec7ac675724536cbfc601458c58bfa6143b` |
| Mac application resource fork | `833c67b5b21dad4fa7a466958e3b4067f7ec7402e0ba683dca871a1a7594a72c` |

To recheck the four Windows products together, use the
[full-file checker](../tools/otmatch/verify_cd_images.py) from the repository
root. Replace `ide-EXAMPLE` and `ne-EXAMPLE` with the two directories printed by
the Windows 3.1 build. The checker needs both originals and rebuilds.
It reports the first differing byte, any change in length and the total
number of differing bytes.

```powershell
python -B tools/otmatch/verify_cd_images.py `
    --win95-exe a/release/win32/products/cd-order/OREGON.cd.exe `
    --win95-dll a/release/win32/products/OREGON32-DLL-repro.dll `
    --win31-exe a/release/win16/ide-EXAMPLE/abi/OREGON.EXE `
    --win31-dll a/release/win16/ne-EXAMPLE/dll/OREGON.DLL
```

## Borland debug records

The Windows 3.1 command-line build checks all **4,119,552 bytes before the
debug directory**. The full build also uses Borland's DOS development
environment (IDE) to reproduce the symbols at the end of the file. Its
unconverted comparison EXE contains 1,099 extra bytes of debug information.

Several differences contribute to those bytes. The reconstruction declares
shared storage through static members, so Borland emits extra class and
member declarations. The IDE also chooses different types and ordering for
some declarations, including an implicit selector helper.

The [pre-link step](../tools/otmatch/win16/link_bc31_declarations.py) works
on private copies of the objects. It checks the shared members against
their imported types, removes the extra class declarations, assigns the two
selector types, and rebuilds declaration ordering and indices. TLINK and
RLINK then produce the entire **4,624,766-byte** file in the `abi` folder.

The [audit](../tools/otmatch/win16/check_bc31_declarations.py) compares the
objects and link inputs with the original IDE run. It checks that the
conversion changed only declaration records. The full match uses the
rebuilt symbols. The optional `PRESERVE_SYMBOLS=1` archival copy uses
original symbols and is excluded from these results.

## Source evidence

Windows 3.1 debug records preserve many names and source locations.
The `OREGON.RC` text embedded in the Windows 95 executable preserves
resource names. Identical output can still come from different names,
compiler options and source expressions. The [source review](recovery/source-hygiene.md)
explains how to read the reconstructed code. The [layout audit](recovery/win95-layout-checks.md)
documents the reduction from 131 size and offset checks to seven.

Both Windows ports use inline assembly for
[three sprite loops](recovery/win95-sprite-loops-2026-12-14.md). C++ handles
clipping and setup. In the Mac CD application, MPW C supplies 697 game
routines and six pixel tables. The [12 assembly procedures](recovery/mac-assembly-review.md)
occupy 7,418 bytes, including the [four Animator transfers](recovery/mac-animator-transfers.md).
The C alternatives remain available for behavior tests.

## Local audits

The source checks run without the CD or vendor compilers. From the
repository root, run the first two commands to check local includes and
the use of `extern`, `register` and `reinterpret_cast` in the project.
The optional comment inventory needs two extra Python packages.

```powershell
python -B tools/otmatch/check_source_trees.py
python -B tools/otmatch/check_readability.py
python -m pip install tree-sitter tree-sitter-cpp
python -B tools/otmatch/check_comments.py --all
```

The default comment inventory covers Windows. The `--all` option adds
Mac C and reports each platform separately. For the three reference
builds, all functions of at least 100 lines contain an internal comment.
That covers 64 Windows 95 functions, 55 Windows 3.1 functions and
29 Mac CD functions. Both additional Mac trees have 24 functions each
at that length, all with internal explanations. The [source review](recovery/source-hygiene.md#how-much-of-the-code-has-an-explanation)
also lists the 50-line counts. These counts measure the presence of comments.
Assessing their clarity still takes a reader.
