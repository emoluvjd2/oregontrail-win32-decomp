# Reconstruction and verification tools

For a normal build use the [period build guide](../period/README.md). GNU Make runs the Windows command files or the Mac shell drivers under `tools/period`. Win95 reads [the module definition](oregon.def) here. Win16 reads [the recovered source dates](win16/bc31-source-dates.csv) for staged copies. The period builds never invoke the Python or PowerShell drivers in this directory.

## What the separate reconstruction uses

The [source makefile](../../src/MAKEFILE) selects these drivers when you request `reconstruct`. Follow the [reference CD guide](../../src/README.MD) or [earlier edition guide](../../docs/recovery/mac-diskette.md) for commands. The old MPW object checks depend on the earlier versions of several sources. [The Mac guide](../../docs/recovery/mac-build.md) explains how they are kept separate from the current build.

| Target | Driver and work beyond a direct vendor link |
| --- | --- |
| `win16`, `win16-dll` | [Windows 3.1](win16/build-release-win16.py) checks Borland declarations, prepares the [link inputs](win16/build_bc31.py), and uses a [DLL writer](win16/link_dll.py). The IDE path also [converts debug declarations](win16/link_bc31_declarations.py) before linking. |
| `mac` | [Mac CD](build-release-mac.py) drives MPW, [resolves the CODE resources](link_mac_code.py) and [writes the fork](mac_resource_fork.py). The media supplies [two button images, a palette and 13 messages](../../docs/recovery/mac-build.md#data-read-from-the-supplied-cd) as well as the non-program resources. |
| `mac10`, `mac12`, `mac13` | [Diskette and demo](build_mac10.py) use the selected edition’s object layout, [initialized data](mac10_data.py) and resource map. |
| `cd11` | [1995 disc](build_cd11.py) invokes both the Win16 IDE and Mac CD reconstructions and checks the earlier packaging. |

The [period message reader](../period/messages.c) expands 74 original interface strings per Windows edition in temporary source copies. The older Win16 workflow uses [cd_messages.py](cd_messages.py).

Several files called `check_*` supply code for the reconstruction itself. For example, the Mac drivers import the resource reader from [check_mac_comparison.py](check_mac_comparison.py). The Mac tools run on the [simulated Mac](../period/mac/native/README.md) from the period build.

## Independent checks and reports

For [DOS Deluxe](../../src/otdos/README.md), the [DOS verifier](dos/verify_dos.py) identifies three installed versions and compares the complete EXE, including overlays. `make identify TARGET=dos30` checks the input only. `make verify TARGET=dos30` also requires a separately rebuilt executable.

Use [`make compare-objects TARGET=dos30`](dos/compare_objects.py) after compiling the DOS modules. It compares the resident code and overlays separately, checks the overlay entry offsets and counts every difference. It separates bytes in fields marked for the linker, confirmed local call changes and other differences. Where the layouts agree, it checks the destinations of calls and callbacks. It also checks that references to shared data agree with the positions of the variables in their defining objects. If a full or partial link exists, it checks the six calls from the audio and file interfaces into the memory manager. With a complete EXE it also compares linked overlay bodies at their respective starting positions. It reports changes in size, entry order or relocation lists separately. Only `verify` checks the whole file at its original offsets.

- Run [the read-only target check](verify_period.py) with `make verify TARGET=win32` or the target you built. For more detail, [verify_cd_images.py](verify_cd_images.py) reports Windows hashes and [check_mac_comparison.py](check_mac_comparison.py) breaks down Mac resource fork differences.
- Check the [source trees](check_source_trees.py), [comments](check_comments.py), [Win95 declarations](check_vc4_declarations.py), [product sources](audit-vc4-product-sources.ps1) and [historical address masks](audit-function-masks.ps1). The [matcher tests](test-verification-contract.ps1) exercise the verifier with synthetic inputs.
- The [Mac assembly study](../../docs/recovery/mac-assembly-review.md) and [Windows sprite study](../../docs/recovery/win95-sprite-loops-2026-12-14.md) document the optional behavior tests.
- `make report` runs the [Win95 report generator](gen_decomp_dev_report.py) after the direct build. It reads both VC4 outputs and their maps, the original files, the [function manifest](functions.vc40-real-cpp.csv) and the [instruction counts](win32-progress.csv). It ignores the manifest’s old comparison masks. GitHub checks the saved report without game media.

See [file formats](../../docs/file-formats.md) to read the data and [source evidence](../../docs/recovery/source-hygiene.md) to understand the decompilation.

## Reading the Win95 manifest

`expected_status` is the target for each range. The [report](../../build/report.json) gives the measured result. Older notes describe tests that allowed operands such as addresses to change. The `historical_mask` column preserves those ranges for the audit. Neither the report nor the [second range checker](match-functions.ps1) skips these bytes when reading this manifest. The direct build uses each source file’s basename for its object. Both checkers resolve the older directory-qualified names to those objects.

## Compare the Windows 3.1 debug records

For more detail about the Windows 3.1 EXE, run the following [Borland comparison](win16/check_bc31_link.py) after the link. Keep the staged sources beside the EXE. Supply `--original` with the path to the CD’s `OTWIN/OREGON.EXE` if you use a different media directory.

```bat
python -B tools/otmatch/win16/check_bc31_link.py a/period/win16/exe/OREGON.EXE --period
```

The command reports each category and exits with a failure while any byte differs. The type counts show both exact positions within a module and relative order after looking up method targets by name. The method count compares the stored indexes directly. See [how the declarations were recovered](../../docs/decompilation-metrics.md#windows-31).

To locate extra or displaced declarations by module, use the [type comparison](win16/check_bc31_types.py) with the same EXE and original. Include `--period` to check every declaration. The older grouped build uses different rules for shared variables.

```bat
python -B tools/otmatch/win16/check_bc31_types.py a/period/win16/exe/OREGON.EXE --period
```

`SamePos` counts type signatures at their original positions. `LCS` counts the longest sequence still in the same relative order. The check also follows the [references to each declaration](../../docs/decompilation-metrics.md#which-declaration-does-the-debugger-use), including repeated copies of the same type. It fails if a declaration is missing, extra or out of place, or if the references differ.

Add `--self-test` to check that the verifier catches renamed symbols and references swapped between identical types. These tests use copies of decoded records in memory. The command still reports the actual comparison and returns its exit status. Use the whole-file check above for a match claim.
