# The Oregon Trail for Windows and Macintosh

This project reconstructs the Windows 95, Windows 3.1 and classic Macintosh releases of *The Oregon Trail* from the same CD. The public repository started with the Windows 95 version. Each platform now has an independent source tree and a common [GNU Make entry point](MAKEFILE).

| Version | Verified result |
| --- | --- |
| [Windows 95](src/otwin32/) | **Both files match the CD.** All 857 tracked functions match at their original addresses. |
| [Windows 3.1](src/otwin16/) | **Both files match the CD.** The full IDE build verifies 545 functions, 12,185 source-line records and all 10,815 definitions. |
| [Macintosh](src/otmac/) | **In progress.** 465 game functions cover 105,216 bytes. The build links 123,046 of 191,944 program-resource bytes, including 17 of 28 complete resources. |

The Windows builds use the original disc resources. Windows 3.1 also uses a documented [pre-link conversion](docs/decompilation-metrics.md#borland-debug-records) of compiler debug records. The Mac figures include the jump table, system libraries, initialized data and controls. They exclude the 395 non-program resources. **The partial Mac resource fork cannot be played.**

## Build from your own CD

Read the [build guide](src/README.MD) first. It lists the exact disc layout, compiler kits and local configuration. From the repository root on Windows, use PowerShell and GNU Make.

```powershell
mingw32-make -f MAKEFILE resources
mingw32-make -f MAKEFILE TARGET=win32
mingw32-make -f MAKEFILE TARGET=win16 COMPILER=bc31ide
mingw32-make -f MAKEFILE TARGET=mac
```

Use `mingw32-make -f MAKEFILE all` after resource extraction to run all three in order. Set `MAC_REQUIRE_COMPLETE=1` for a strict build that fails while any program bytes are missing.

## What the checks establish

The [Windows verification notes](docs/decompilation-metrics.md) explain how the link, comparison and source audits work. [The Mac build notes](docs/recovery/mac-build.md) cover the two MPW compiler profiles, control resources and unresolved intervals. Matching files establish the output bytes. They cannot prove every recovered identifier, source expression, compiler option or comment.

The [decomp.dev report](build/report.json) tracks **Win32 only** using the original denominator of 64,499 instructions and 207,728 function-body bytes. The [report generator](tools/otmatch/gen_decomp_dev_report.py) checks the two final image hashes, function addresses and raw bytes before assigning credit. The GitHub workflow validates this report. It has no access to the private build inputs.

This is an unofficial research project. It has no affiliation with MECC, The Learning Company, Houghton Mifflin Harcourt, Microsoft or any other rights holder. See [license scope and third-party notices](LICENSE_SCOPE.md). The build reads the disc resources, button images and longer user-facing messages from your local CD. Game executables, disc images, extracted resources, compiler installations and SDK binaries are excluded. The reconstructed code still contains program identifiers, short interface labels, constants and data tables derived from the game.
