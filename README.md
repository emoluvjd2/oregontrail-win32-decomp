# The Oregon Trail for Windows and Macintosh

This project reconstructs the Windows 95, Windows 3.1 and classic Macintosh releases of *The Oregon Trail* from the same CD. The public repository started with the Windows 95 version. Each platform now has an independent source tree and a common [GNU Make entry point](MAKEFILE).

| Version | Verified result |
| --- | --- |
| [Windows 95](src/otwin32/) | **Both files match the CD.** All 857 tracked functions match at their original addresses. |
| [Windows 3.1](src/otwin16/) | **Both files match the CD.** The full IDE build verifies 545 functions, 12,185 source-line records and all 10,815 definitions. |
| [Macintosh](src/otmac/) | **The complete resource fork matches the CD.** All 709 game routines and 28 program resources match, covering 191,944 program bytes. |

The Macintosh application stores everything in its 499,083-byte resource fork. The build links the game, runtime and controls, then combines them with the 395 non-program resources from your disc. Both Windows builds also need original resources. The Windows 3.1 build uses a [pre-link conversion](docs/decompilation-metrics.md#borland-debug-records) of compiler debug records.

The [source guide](docs/recovery/source-hygiene.md) explains which names survive on the CD, how to read the hunting scene IDs and where compiler matching still affects the code.

## Build from your own CD

Read the [build guide](src/README.MD) first. It lists the exact disc layout, compiler kits and local configuration. From the repository root on Windows, use PowerShell and GNU Make.

```powershell
mingw32-make -f MAKEFILE resources
mingw32-make -f MAKEFILE TARGET=win32
mingw32-make -f MAKEFILE TARGET=win16 COMPILER=bc31ide
mingw32-make -f MAKEFILE TARGET=mac MAC_REQUIRE_COMPLETE=1
```

After resource extraction, run `mingw32-make -f MAKEFILE all MAC_REQUIRE_COMPLETE=1` to build all three in order. The strict Mac check requires every program byte and an identical resource fork. With incomplete kits, omit `MAC_REQUIRE_COMPLETE=1` to inspect the available components.

## What the checks establish

The [Windows verification notes](docs/decompilation-metrics.md) explain how the link, comparison and source audits work. The [Mac build notes](docs/recovery/mac-build.md) account for each program component. The [assembly review](docs/recovery/mac-assembly-review.md) explains why 12 Mac routines still use 68000 assembly and how to repeat the C comparisons. Matching files establish the output bytes. They cannot prove every recovered identifier, source expression, compiler option or comment.

The [decomp.dev report](build/report.json) tracks **Win32 only** using the original denominator of 64,499 instructions and 207,728 function-body bytes. The [report generator](tools/otmatch/gen_decomp_dev_report.py) checks the two final image hashes, function addresses and raw bytes before assigning credit. The GitHub workflow validates this report. It has no access to the private build inputs.

This is an unofficial research project. It has no affiliation with MECC, The Learning Company, Houghton Mifflin Harcourt, Microsoft or any other rights holder. See [license scope and third-party notices](LICENSE_SCOPE.md). The build reads the disc resources, button images, palette data and user-facing messages from your local CD. Game executables, disc images, extracted resources, compiler installations and SDK binaries are excluded. The reconstructed code still contains program identifiers, short interface labels, constants and data tables derived from the game.
