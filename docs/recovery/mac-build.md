# Building the Macintosh resource fork

For a direct build with Apple Link and Rez, start with the [period build guide](../../tools/period/README.md#macintosh). To reproduce every byte on all four CDs, [build on the SE and save on the IIci](../../tools/period/mac/se/README.md#save-the-cd-on-a-macintosh-iici). The [comparison table](../../tools/period/README.md#macintosh-files) shows what changes with simpler setups.

This page documents the **earlier reconstruction of the 1997 CD** (`reconstruct TARGET=mac`). It uses a custom Python linker and resource writer to reproduce the 499,083-byte reference file. That result is excluded from the period build totals. Both paths require your own game and Apple development tools.

The old comparison checks the historical `helpers.c`, `application_data.c`, `callbacks.a`, `strings.a`, `rows.a`, `transfer.a`, `background.a` and `unpack.a`. The corresponding [source directory at revision 3804a4e](https://github.com/emoluvjd2/oregontrail-win32-decomp/tree/3804a4ed4a62166add902931974264e8255628c7/src/otmac) is read from local Git history. For a source archive or a shallow clone, you can place those historical files under `a/historical/otmac/` for that comparison. Their original hash checks still apply. The current period build always uses the files in `src/otmac`.

## Choose one copy of the application

| What you have | What to set |
| --- | --- |
| A Windows copy with its named stream preserved | Leave both options empty. The [driver](../../tools/otmatch/build-release-mac.py) reads `Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource`. |
| The application resource fork extracted as raw bytes | Set `MAC_FORK=a/input/application.rsrc`. Use the root application from the disc. |
| The [supported hybrid CD image](#reading-the-macintosh-partition) | Set `MAC_CD=a/input/OTCD.chd`. This also supplies the extra graphics for optional tests. |

The normal data fork is empty. A zero-byte Windows file without its named
stream has lost the application. The build checks the [resource fork hash](#verified-coverage)
before compiling. If the hash differs, check the edition, the selected
copy and whether the extraction tool added an AppleDouble or MacBinary wrapper.

## Prepare the tools

1. Set up [GNU Make and Python on Windows](../../src/README.MD).
   Install Capstone and Unicorn with 68000 support in the **same Python**
   that Make will use. The commands below use versions tested with this build.
   Unicorn is required for the [list definition](#building-the-list-definition)
   even when the optional behavior checks are off.
2. Prepare a [WSL 2 Linux distribution](mac-mpw-2026-12-14.md#rebuild) with
   `/usr/bin/python3`, `mount` and `unshare`. The guest needs permission to
   create private mount, network and process namespaces, mount a temporary
   filesystem and drop privileges. The build invokes the default WSL
   distribution with `wsl.exe --exec` and runs the compiler offline.
3. Prepare the three folders below. The kit files go directly in their
   respective folders. Use a fork-aware extractor for the Apple tools.
   Preserve the original bytes of every header and library, including line
   endings. The [guest](../../tools/otmatch/mac_mpw_guest.py) checks the
   input hashes before compiling.

```powershell
python -m pip install capstone==5.0.7 unicorn==2.1.4
```

| Make setting | Required for the complete reference fork |
| --- | --- |
| `MPW_KIT` | The [MPW 3.2.3 kit](mac-mpw-2026-12-14.md#build-inputs) including MPW C **3.2.4** as `C.rsrc`, its 36 headers, `ToolServer.rsrc`, `mps-runner` and `mps-nearest`. Include [both forks of Asm 3.2.2](mac-callbacks.md#building-the-entries) as `Asm.data` and `Asm.rsrc`. |
| `MPW_CONTROLS` | A [separate MPW 3.1 kit](#the-three-control-manager-resources) with its own `C.rsrc`, its six control headers, and copies of `mps-runner` and `ToolServer.rsrc`. |
| `MPW_LIBS` | The [five library data forks](mac-runtime.md#reproduce-the-build) named `Runtime323.o`, `Interface323.o`, `CInterface310.o`, `Runtime310.o` and `Interface310.o`, plus [MacApp 3.0.1](#building-the-list-definition) as `MacApp.lib`. |

The two compilers have the same local filename. Keep them in separate
directories. The [runner instructions](mac-mpw-2026-12-14.md#build-inputs)
explain how to build the two versions of the MPW emulator.

## Build and verify

From the repository root, use the folder names from the
[local settings example](../../src/README.MD#tool-paths). If these paths are
already in `a/otwin.local.mk`, run only the first line without its final backtick.

```powershell
mingw32-make -f MAKEFILE reconstruct TARGET=mac MAC_REQUIRE_COMPLETE=1 `
    MPW_KIT=a/mpw-kit MPW_LIBS=a/mpw-libs MPW_CONTROLS=a/mpw31-kit
```

Add your chosen `MAC_FORK` or `MAC_CD` setting to the command or local file.
The build prints a unique directory under `a/release/mac` by default.
Look for **`Oregon Trail CD.rsrc`** and a report of **28/28** complete
program resources. The project linker produces the application layout.
Apple Link and Rez are optional cross-checks.

For an inspection build, omit `MAC_REQUIRE_COMPLETE=1`. You still need
the application input, WSL and the C portion of `MPW_KIT`. You may omit both
Asm forks, leave `MPW_CONTROLS` empty or omit `MacApp.lib`. If you leave
`MPW_LIBS` empty, leave `MPW_CONTROLS` and `MPW_LINK_KIT` empty as well.
The build validates the supplied files in either mode. A partial result
uses a different filename and [lists every gap](#how-to-read-a-build).

## Optional checks

Use `MAC_CHECK_68K=1` (or `--check-68k` with the Python driver) to test
selected routines in a 68000 emulator. This checks their behavior without
starting a game. The tests use [timer and list callbacks](mac-callbacks.md),
[Display routines](mac-mpw-2026-12-14.md#display-images) and, with the
runtime libraries, [palette conversion and 253 monochrome records](mac-mpw-2026-12-14.md#image-records-and-palette-conversion).
A full kit build also checks the [image decoder](mac-main-c.md#testing-the-image-decoder),
the five [Main routines](mac-main-c.md), the [Animator transfers](mac-animator-c.md)
and [clipped row calls](mac-animator-c.md#clipping-before-row-dispatch).
The Main and Animator reports go under `comparisons` in the run directory.

The callback test uses the [assembled entries](mac-callbacks.md#building-the-entries)
when available and the original CD entries otherwise. Adding the
[802 LAP utility object](mac-callbacks.md#c-callback-comparison) enables
the corresponding C comparison. The list check uses the CD definition
and repeats with the rebuilt definition when available. The application
build takes no program bytes from these tests.

To run only the C alternatives, use these targets with the configured
kits. They read `MAC_FORK` or the default application stream. They do not
accept `MAC_CD` directly.

```powershell
mingw32-make -f MAKEFILE mac-main-c
mingw32-make -f MAKEFILE mac-animator-c
```

The [assembly review](mac-assembly-review.md#repeat-the-compiler-comparison)
explains the separate eight-configuration test of all 12 assembly entries.

## Reading the Macintosh partition

The hybrid disc has an HFS volume with files absent from the Windows
directory. To use that volume directly, pass the path of the original
`OTCD.chd`. The Python driver calls the same option `--cd-image`.

```powershell
mingw32-make -f MAKEFILE reconstruct TARGET=mac MAC_CD=a/input/OTCD.chd MAC_CHECK_68K=1 MAC_REQUIRE_COMPLETE=1
```

[The image reader](../../tools/otmatch/mac_cd_hfs.py) expects the CHD v5
CD Deflate encoding with disc SHA-1 `5c4af0970e9b12d9bdfcf4c129e17566b13033a0`.
It checks the header, compressed map, HFS catalog and the SHA-256 of every
requested fork. A recompressed image may have a different map. The raw
`MAC_FORK` option still works independently. If both inputs are supplied,
the driver requires identical application forks.

The build opens the image read-only. It shares one temporary application
fork with the command-line checks and discards it at exit. It reads the
four graphics files in memory for the optional 68000 checks. With the
MPW runtime and application data available, the bitmap check adds 676
monochrome records from Graphics 2. A kit build also runs the
[1,400 color frames](mac-main-c.md#color-frames-from-the-hfs-volume)
on the CD code and the C implementation. It exports no graphics files.

The root application and the copy under Macintosh HD Install have
identical data after byte 255, including all 423 resources and their map.
The only differences are at zero-based offsets 79, 93 and 95 in the
reserved header. Both can be reproduced by varying the Finder icon
location in the [archival record](#rebuilding-the-archive-header).

## Program resource declarations

[program.r](../../src/otmac/program.r) supplies 28 classic Rez `read`
statements. The three control definitions are purgeable. The list
definition has no attributes. All 24 CODE resources are locked and
preloaded. CODE 0 has no name. The remaining names agree with the link
map. The builder reads the same declarations for complete and partial
builds. It never includes an incomplete resource in the inspection fork.

The [catalogue builder](../../tools/otmatch/mac_program_resources.py)
takes the order and metadata of the 395 media entries and inserts the
program entries using the disc's three distinct orderings. The resource
list groups Page, Index and Picture together. The payloads and names
separate Picture from the first two. The CODE payloads are consecutive
in segment order. Main is the first CODE name, followed by segments
23 through 2 in reverse order. These insertion points describe this
edition. They do not establish the original resource editor's workflow.

To run the independent Apple compiler check, place the 94,132-byte
resource fork of Rez 3.2.1 from the MPW 3.2.3 tools directory in
`MPW_KIT` as `Rez.rsrc`. Its SHA-256 is
`1763f2a2123af756bfe9f8418d688dad43632041680903b636f3908f21ea2ee5`.
The same offline guest runs the unmodified mps runner and ToolServer.
Only the statements and files for complete program resources enter the
guest. With all kits present Rez accepts 28 resources and reproduces all
191,944 bytes with the expected IDs, flags, names and order. The guest
dump stays in a temporary directory. The verified application map and
resource counts are the same without Rez.

## Data read from the supplied CD

The three public C templates leave 16 initializers to the build. The
[control checker](../../tools/otmatch/check_mac_controls.py) expands
`CD_BITMAP` from the Picture control. The [game compiler driver](../../tools/otmatch/check_mac_mpw_game.py)
and [A5 checker](../../tools/otmatch/check_mac_a5.py) read `CD_MESSAGE`
and `CD_PALETTE` from the decoded CODE 23 initializer. The A5 offsets
are hexadecimal and lengths include any padding.

| Template | Initializer | Location | Bytes |
| --- | --- | --- | ---: |
| [button_faces.h](../../src/otmac/button_faces.h) | `CD_BITMAP(buttonUp)` | CDEF 10 + 1,256 bytes | 276 |
| button_faces.h | `CD_BITMAP(buttonDown)` | CDEF 10 + 1,532 bytes | 276 |
| [application_data.c](../../src/otmac/application_data.c) | `CD_PALETTE(paletteToNibble)` | A5 − 2312 | 256 |
| [helpers.c](../../src/otmac/helpers.c) | `CD_MESSAGE(pageTotalSuffix)` | A5 − 34aa | 8 |
| helpers.c | `CD_MESSAGE(savedGameName)` | A5 − 32a4 | 12 |
| helpers.c | `CD_MESSAGE(wrongVersionMessage)` | A5 − 3288 | 56 |
| helpers.c | `CD_MESSAGE(savePrompt)` | A5 − 321e | 24 |
| helpers.c | `CD_MESSAGE(confirmSavePrompt)` | A5 − 3206 | 24 |
| helpers.c | `CD_MESSAGE(exportPrompt)` | A5 − 2ee2 | 16 |
| helpers.c | `CD_MESSAGE(logName)` | A5 − 2ed2 | 12 |
| helpers.c | `CD_MESSAGE(dataFilesMissing)` | A5 − 20d4 | 30 |
| helpers.c | `CD_MESSAGE(healthyText)` | A5 − 0c48 | 12 |
| helpers.c | `CD_MESSAGE(setupDialogGetError)` | A5 − 372e | 28 |
| helpers.c | `CD_MESSAGE(setupDialogReleaseError)` | A5 − 3712 | 32 |
| helpers.c | `CD_MESSAGE(editGetError)` | A5 − 20a4 | 24 |
| helpers.c | `CD_MESSAGE(editReleaseError)` | A5 − 208c | 28 |

The drivers verify the templates, expanded compiler inputs and objects
with separate SHA-256 values. The program counts include these data
fields. Keep the expanded sources, objects, resource forks and media
under the ignored `a/` directory.

## Verified coverage

The strict build reproduces all **499,083 bytes** of the application's resource
fork. Its SHA-256 is
`833c67b5b21dad4fa7a466958e3b4067f7ec7402e0ba683dca871a1a7594a72c`.
The original data fork is empty. REA independently compared all 28
program resources and both application copies, including the alternate
Finder position of the installation copy. No differences were found.

| Application source | Game routines | Bytes |
| --- | ---: | ---: |
| [MPW C game](../../src/otmac/helpers.c) | 696 | 164,490 |
| [Display conversion](../../src/otmac/application_data.c) | 1 | 136 |
| [System callbacks](mac-callbacks.md#building-the-entries) | 3 | 78 |
| [Pascal strings](../../src/otmac/strings.a) | 2 | 172 |
| [Image unpackers](../../src/otmac/unpack.a) | 3 | 390 |
| [Indexed rows](../../src/otmac/rows.a) | 2 | 4,804 |
| [TransferBits](../../src/otmac/transfer.a) | 1 | 1,280 |
| [ClearBackground and local fills](../../src/otmac/background.a) | 1 | 694 |
| **Total** | **709** | **172,044** |

The [assembly review](mac-assembly-review.md) explains the 12 entries and
the [near linker](mac-code-link.md) accounts separately for the six
C tables. The background module includes the alternate fill entry and two
local subroutines that use the caller's frame. Its 694 bytes count once.
The extended application total includes the following items.

| Program component | Bytes |
| --- | ---: |
| Game routines | 172,044 |
| Six C tables in Main and Animator | 2,064 |
| Loader jump table and 23 segment headers | 3,532 |
| Runtime and interface code in Main, SANELIB and the initializer | 6,526 |
| Remaining initializer bytes in CODE 23 | 2,928 |
| Page, Picture and Index controls | 4,844 |
| MacApp list definition | 6 |
| **All 28 program resources** | **191,944** |

The [application data layout](mac-runtime.md#reconstructing-code-23) accounts
for all 13,526 bytes before runtime storage. Its 603 definitions consume
13,456 bytes plus 70 single-byte alignment gaps. This memory is already
represented by the compressed initializer in CODE 23.

The Display object includes ReducePixels and the palette table supplied by `CD_PALETTE`.
Its MPW-specific expression relies on the evaluation order observed in
this compiler. The [Display notes](mac-mpw-2026-12-14.md#display-images)
explain the portable branch, the check covering all 65,536 ordered
pairs of palette indices and the 240 calls testing row reflection.

Two optional comparisons cover [Main string and unpacking routines](mac-main-c.md)
and [Animator transfers](mac-animator-c.md). They use isolated 68000
emulators. Their results have no effect on these totals or the strict build.

The kit build compiles `pixel_tables.c` with the same MPW C 3.2.4
compiler and unmodified emulator as the Display unit. The tables occur
inside Main and Animator. All 13 references in the assembled procedures
resolve to those tables. The executable code and the tables occupy
separate intervals in the link map.

## Compiler evidence

The [game](mac-mpw-2026-12-14.md) and [A5 declarations](mac-runtime.md) use MPW C 3.2.4 with `-mbg off`. The [control definitions](../../src/otmac/controls.c) use MPW C 3.1 with `-mbg on`. The two toolchains came from different SDK releases. Both use ToolServer. The game uses the [extended rounding change](../../tools/otmatch/prepare_mps.py) to the mps emulator. The palette conversion unit and control definitions retain the unmodified runner. Header versions matter. For example, the MPW 3.1 OSUtils.h version of SetCurrentA5 returns the saved A5 on the stack, matching the Index control.

### Earlier compiler comparisons

These trials used two earlier snapshots of the source. The counts below describe compiler behavior. For the current build totals, see [verified coverage](#verified-coverage).

The first comparison held the 426-function game source, headers and emulator fixed. The reference was the verified 137,306-byte object with SHA-256 `d75ccc5a7c1f88ad5670c039694bbfe1b51cad38669543136feac961ad88749d`. The figures here count functions with identical object code and relocation records.

| MPW C trial | Same functions out of 426 |
| --- | ---: |
| 3.2 | 389 |
| 3.2.4 default, explicit `-opt on` or explicit `-model near` | 426 |
| 3.2.4 `-opt off` or `-opt on,nopeep` | 167 |
| 3.2.4 `-opt full` | 339 |
| 3.2.4 `-opt on,nocse` | 420 |
| 3.2.4 `-mc68020` | 305 |
| 3.2.4 `-b` | 369 |
| 3.2.4 `-mbg on` | 0 |
| 3.3.2 | 399 |

The three 426-function results were also byte-identical as whole objects. That agreement establishes a compatible compiler configuration. The object alone cannot distinguish defaults from explicit options that produce the same instructions. In separate tests, 192 MPW C variants of the timer entry used a stack argument. The CD receives a pointer in A0 and saves a different set of registers. A positive control using the SDK's VInstall declaration passed an argument in A0 at the call site. This explains why changing a prototype alone does not establish the callback entry convention. The SDK generates the list definition separately.

Repeating the comparison with the earlier 695-function source, headers
and runner gives the following counts. Only `-mbg on` changes the default
`-mbg off` debug-name setting in these trials.

| MPW C trial | Identical functions out of 695 |
| --- | ---: |
| 3.2 | 619 |
| 3.2.4 default, `-model near -opt on` or `-mc68000` | 695 |
| 3.2.4 `-opt full` | 555 |
| 3.2.4 `-opt on,nocse` | 677 |
| 3.2.4 `-opt on,nopeep` | 281 |
| 3.2.4 `-mc68020` | 514 |
| 3.2.4 `-mbg on` | 0 |
| 3.3.2 | 642 |

All 602 data definitions agree in each trial. REA confirmed identical
248,868-byte objects for the standard build and the two explicit
3.2.4 configurations. Both neighboring versions change PktInit and
ModelInit, the timer installers, while retaining the two timer workers.
The evidence establishes effective C settings. Several equivalent
switch combinations work, so it does not identify the historical
command line. A [separate compiler check](mac-callbacks.md#why-assembly)
explains why ordinary C entry generation cannot save the required registers.

The E.T.O. 13 MPW Release Notes identify C 3.2.4 and Asm 3.2.2 with
E.T.O. 9 on pages 100 and 87. Page 91 describes `#pragma parameter`
on an inline function declaration. It controls how a caller passes
arguments. Page 104 recommends setting A5 in a wrapper and touching
globals in a separate function, since an optimizer can load a global
array address early. That recommendation fits all three callbacks
without explaining their entry code or the extra saved registers.

### What the assembler trials establish

The E.T.O. 13 distribution containing MPW C 3.2.4 also contains Asm 3.2.2.
Three unmodified SDK examples (Count, FStubs and TESampleGlue) were
assembled with `-case obj`. REA found identical release objects for each
example from Asm 3.2, 3.2.2 and 3.3.1. With `-sym on`, 3.2 and 3.2.2
still agreed. All three examples changed under 3.3.1. In TESampleGlue
the first auxiliary dictionary ID changed from 8000 to 65534. Linked
game resources lack the debug records needed for that comparison.

For the period CD build we also tried both forks of Asm **3.2.1** from
the MPW 3.2.3 assembler floppy. Switching from 3.2.2 left all 65 build
files identical, including the eight assembler objects. One sector of
3.2.1 [matches the unused parts of the CD header](../decompilation-metrics.md#can-the-assembler-explain-the-cd-header).
That helps identify a tool that could have run on the build machine.
The object code alone cannot distinguish these two releases.

The optional comparison reader in [check_mac_mpw.py](../../tools/otmatch/check_mac_mpw.py)
recognizes the non-debug MPW version 2 objects from these tools.
The C and SDK library reads in the application build retain their own
header check. Reader tests covered 20 SDK objects and rejected 2,172
truncated, damaged or unsupported inputs. A compatible object format
does not prove the original assembly version, options or source language.

I also checked 594 direct branches in the Main strings, unpackers,
callbacks and Animator transfers. All targets land on decoded instruction
boundaries. The 542 byte branches and 24 word branches use the shortest
possible encoding. The remaining 28 are fixed-width decrement loops.
The shortest word displacement is 134 bytes. Shortening the instruction
would still require 132, beyond the signed byte range. The MPW release
notes describe a branch optimization error for floating-point and PMMU
instructions. None occurs in these routines. Apple's Count sample
explicitly requests short branches, so the observed widths cannot tell
us whether an optimizer or a programmer chose them.

## Checking the objects with Apple Link

The [Apple Link comparison](../../tools/otmatch/check_mac_apple_link.py)
runs Apple's MPW Link 3.2.3 in the isolated guest. It checks the actual
MPW objects, without any substitutes for missing functions. The default
comparison cross-checks the full kit build against the verified link
map. In a partial build it checks every unresolved caller and callee.
The comparison contributes no game bytes.

The stock mps runner stops on the Macintosh Memory Manager's MaxBlock
trap. For the Link comparison, give MaxBlock the same allocator limit
as CompactMem. Start with a separate clean copy of the
[pinned mps source](mac-mpw-2026-12-14.md#build-inputs), before the
decimal rounding change. With `GOROOT` pointing to the Go 1.19.13 kit,
run these commands from the parent of the `mps` folder on Linux.
The script duplicates the CompactMem handler entry and assigns the
new entry to the MaxBlock trap. It checks both source hashes before
writing the local change.

```sh
python3 - <<'PY'
from hashlib import sha256
from pathlib import Path

path = Path('mps/main.go')
source = path.read_bytes()
if sha256(source).hexdigest() != '54de162e8b644d3827932dd15b19c8d0d0140c42f4958db68a5d084efa69ce4e':
    raise SystemExit('Expected a clean copy of the pinned main.go')
lines = source.splitlines(keepends=True)
index, = (i for i, line in enumerate(lines) if b'tCompactMem' in line)
entry = lines[index].replace(b'0x4c', b'0x61').replace(b'_CompactMem', b'_MaxBlock')
lines.insert(index + 1, entry)
updated = b''.join(lines)
if sha256(updated).hexdigest() != 'f9d0ac2ee11e419c5b086fecd74c1a68243262a697057e0a0c13ffd2c134aa3f':
    raise SystemExit('Unexpected MaxBlock change')
path.write_bytes(updated)
PY
(cd mps && CGO_ENABLED=0 GOPROXY=off "$GOROOT/bin/go" build -trimpath -buildvcs=false -o ../mps-link .)
sha256sum mps-link
```

Put these four files in the comparison kit. The two Link forks come
from E.T.O. 13, MPW 3.2.3, MPW, Tools, Link. The compiler kit already
contains the ToolServer resource fork.

| File | SHA-256 |
| --- | --- |
| mps-link | `5a2ec42708880e85a8ed274e0ed2df705df92f3934acb0e8a9c9a0233aeca4b1` |
| Link.data | `08b81a717610c1011d4f5206da366aadab4b84deaae411e2fb55d125022abb06` |
| Link.rsrc | `8c727f5c7352c4a5f675e9385054f82ac69f8df3c8e55c37b3077cf52d610cb0` |
| ToolServer.rsrc | `cead3a66ad0528c8770d7087a2b806556455102f08ff42194bf7d7ddbef5b16c` |

For the optional Picture comparison, add both forks of Lib 3.2.2
from the same Tools folder. Without these files the comparison still
checks Page and Index. Supplying only one fork is an error.

| Additional file | SHA-256 |
| --- | --- |
| Lib.data | `deb7009c54157fd0d7a6470ccf97294e5f056133495e292e6cbb7646f2d8fec1` |
| Lib.rsrc | `1851d9edaa91124422c2438940fcedb1a6800d4de983a19a46a9160f0294c315` |

To run the symbol and initialization checks during a fresh kit build,
set `MPW_LINK_KIT` alongside `MPW_KIT` and `MPW_LIBS`. The same option
works with `TARGET=all`. For example, with the compiler already configured,
run this command from the repository root.

```powershell
mingw32-make -f src/MAKEFILE reconstruct TARGET=mac MPW_LINK_KIT=a/link-kit MPW_LIBS=a/mpw-libs
```

To check an existing build, set `$run` to the directory containing `resource-map.json` from
a kit build with the MPW runtime, pixel tables and Asm. The first command
needs only that build, the Link kit and libraries. The second adds a comparison
of the global initializer and checks the experimental C objects. For that
comparison, build with `MAC_CHECK_68K=1`. For a C-only build omit `--callbacks-object` and `--routines-dir`
and supply the [LAP utility](mac-callbacks.md#c-callback-comparison) for the second check.
With all these inputs, the normal kit build runs both links automatically.
The following example takes the Animator object from the build's own
comparisons. A separate [mac-animator-c](mac-animator-c.md) run also works.

```powershell
python -B tools/otmatch/check_mac_apple_link.py --build $run --kit a/link-kit --runtime-dir a/mpw-libs `
    --callbacks-object "$run/entries/callbacks.o" --routines-dir "$run/routines"
$animator = (Get-Item "$run/comparisons/animator-*/animator_transfers.o").FullName
python -B tools/otmatch/check_mac_apple_link.py --build $run --kit a/link-kit --runtime-dir a/mpw-libs `
    --callbacks-object "$run/entries/callbacks.o" --routines-dir "$run/routines" `
    --layout-kit a/mpw-kit --animator-object $animator
```

Apple Link resolves every symbol in both the matching build and the
comparison with the Main and Animator C implementations. Each has 23
named segments and 428 jump slots. The checker also links the nine
string and graphics procedures individually, each with its own C
table where applicable. The nine results match all 9,404 bytes of the
corresponding intervals in the application.

The stock linker chooses a different order for the complete application.
For example, it numbers Animator 5, while the CD uses 6. The standard
allocation of global data also shortens the compressed initializer by
six bytes. The [near linker](mac-code-link.md) supplies the CD order and
the [application data builder](mac-runtime.md) supplies the initializer.
The Apple comparison keeps these two checks separate from the
byte comparison of the delivered fork.

For builds without Asm, the checker compares the unresolved entries and
caller pairs reported by `-msg multiple` against the object references.
The experimental C callbacks use the LAP helper. Apple reports a duplicate
A5Swap in that configuration and resolves it to the earlier Runtime.o
definition. The checker examines the entire diagnostic stream because
mps can return status zero on link failure.

With both Lib forks in the Link kit, the model link uses the original
five compiled Main procedures after Lib removes their two data definitions.
The production table unit supplies those constants. Without Lib the model
link uses the self-contained Main object and omits the separate table
unit to avoid duplicate symbols. Both runs retain the production unit
in the first link, which checks the matching objects alone.

Lib also enables two independent [Main decoder comparisons](mac-main-c.md#where-the-tables-live).
The tests ask Link to build a separate movable resource for each decoder,
using its own data from the production table unit. The checker verifies
the complete test resources against the bodies used by the emulator.

The [initializer check](mac-runtime.md#checking-word-alignment)
links a small C program twice. The second link includes the two unmodified
application objects. The checker compares the allocation and initialized
values, then verifies both segment headers against their own jump tables.
Only the game build's outputs enter the inspection fork. These independent
links add no bytes to the coverage figure.

## The three Control Manager resources

Use the [Apple MPW 3.0 and 3.1 CD](https://archive.org/details/apple-mac-mpw-3.0-3.1). Set `MPW_CONTROLS` to a separate folder containing the files below, without subdirectories. The [guest](../../tools/otmatch/mac_mpw_guest.py) checks each SHA-256 before invoking the compiler.

* Copy the same `mps-runner` and `ToolServer.rsrc` used for the main game.
* Export the **resource fork** of `MPW 3.1:Tools:C` as `C.rsrc`. Its SHA-256 is `555cf3b2979a92829fa93e5d68f5ac856cb6af3c25f7f008935e2379d402f923`.
* Export unmodified data forks of `Types.h`, `Quickdraw.h`, `Controls.h`, `Memory.h`, `OSUtils.h` and `Resources.h` from `MPW 3.1:Interfaces:CIncludes`. Preserve their Mac line endings.
* In `MPW_LIBS` put the [five runtime library data forks](mac-runtime.md) from MPW 3.1 and 3.2.3. The compiler kit and library folder serve separate purposes.

The [control linker](../../tools/otmatch/check_mac_controls.py) compiles five C functions once. The two copies of GetColor have separate callers. Each control carries MacsBug symbols after its return instructions. The upper-case names reflect Pascal linkage. The two 42 by 46 button faces are arrays of bitmap rows supplied by `CD_BITMAP`. The Picture control addresses them within its own movable resource. For those two object references, the linker changes the compiler's A5-relative LEA to a PC-relative LEA and calculates the displacement from the linked position of each array. It checks the instruction, symbol, relocation class and use count before converting. No executable instructions are taken from the CD.

| Resource | C object, names and artwork | Linked SDK bytes | Relocations in the C object | Total bytes |
| --- | ---: | ---: | ---: | ---: |
| Page, CDEF 8 | 976 | 194 | 10 | 1,170 |
| Picture, CDEF 10 | 1,808 | 272 | 16 | 2,080 |
| Index, CDEF 14 | 1,374 | 220 | 15 | 1,594 |
| Total | 4,158 | 686 | 41 | 4,844 |

The compiler object is 4,592 bytes with SHA-256 `6cc53b221a68c3248c5532e753792a2057bd41bc30a19effcdd020eb8c6a935a`. MPW warns about the unused variant argument in Page and Index. This parameter belongs to the Control Manager callback signature. The checker independently finds all six procedure instances, compares the three complete resources and rejects 67 changes across code, operands, names, bitmaps and library tails.

### Direct Apple Link comparison

The callback must start at byte zero of a control resource. MPW Link
keeps the compiler's procedure order even when `-m` selects the entry.
The C file declares the helpers first, then defines all three callbacks
before the helper bodies. Moving the bodies changed only dictionary
indices and object ordering. The five compiled routines, both bitmap
modules and all relocations were unchanged.

With `MPW_CONTROLS`, `MPW_LIBS` and `MPW_LINK_KIT` set, the optional
check links the same compiler object twice using the 3.1 libraries.
The following commands show the inputs as named in the isolated guest.

```text
Link -rt CDEF=8 -m PAGECDEF -d -sg Page -map -o Page controls.o Runtime310.o Interface310.o
Link -rt CDEF=14 -m INDEXCDEF -d -sg Index -map -o Index controls.o CInterface310.o Runtime310.o Interface310.o
```

Apple Link reproduced Page and Index directly. REA compared both
payloads with the CD, 2,764 bytes in total. The checker also requires
the original resource types, IDs, names and purgeable attributes.

For Picture, Link left the two 276-byte arrays in global data and
reported error 57 because the control has no global initializer. The
result was 552 bytes short. The disc instead addresses the images at
offsets `04e8` and `05fc` within the resource. This accounts for both
address loads and the change in distance to twelve SDK call targets.
MPW C 3.1 produced the same object with `-b`, `-b2` or `-b3` in a
separate trial before the source reorder. File and function scope
`static const` variants also kept the images in A5 data. The build
continues to use the control linker's local artwork placement for
Picture.

With the optional Lib forks present, the checker asks Apple Lib to
remove the two global data definitions. It verifies that the five
procedures keep their complete content and relocations. Only dictionary
indices change. The [project's bitmap object writer](../../tools/otmatch/check_mac_controls.py)
takes the compiled C arrays and supplies the same bytes under the same
names in the movable segment. It emits no instructions. The guest runs

```text
Lib -dm buttonUp,buttonDown -o procedures.o controls.o
Link -rt CDEF=10 -m ICONPUSHBUTTON -d -sg Picture -map -o Picture procedures.o images.o CInterface310.o Runtime310.o Interface310.o
```

Apple Link then performs both address conversions and computes all the
displacements. The 2,080 output bytes, name, ID, type and purgeable flag
match the CD. The 3.1 Lib and Link tools also matched in a separate test.
This verifies the relocation method. The two bitmap segment records
remain project-generated and the original authoring method is unknown.

## Placing tables in movable resources

The period build compiles [Tables](../../tools/period/mac/tables.c) with MPW C 3.2.4. Apple Link creates an MPW tool using the regular C startup in `Runtime323.o`. That startup initializes the arrays before `main` reads them. The tool runs separately from the application. It reads no game executable or object file.

The [pixel tables](../../src/otmac/pixel_tables.c) and the [button faces](../../src/otmac/button_faces.h) have different readers. The pixel routines use addresses relative to the current instruction. MPW Asm includes each table beside its reader. The Picture control also needs its images in its own resource. [The two labels](../../tools/period/mac/buttons.a) give Apple Link the image addresses. Both the control compiler and the tool read the same private copies of the images.

The CD uses six pixel tables. The diskette builds and demo use four because they lack the two wide row routines. Each build also needs both faces of the button. Tables writes one assembler word for each pair of bytes, in 68000 memory order. No extra instructions enter the game.

This is a reconstruction choice. The earlier build read MPW object records with AWK. Moving the work into MPW left every game object and both application forks unchanged in four clean comparisons. The tool that built the original tables is unknown.

## Building the list definition

The six-byte `LDEF 1` is a writable dispatch record. The game sets the
procedure address when it creates the legend list. The empty record
therefore needs a null target. Rebuilding it adds one complete program
resource without adding a game function.

To include it, install Python Unicorn with M68K support and put the data
fork of `MacApp.lib` next to `Interface323.o` in `MPW_LIBS`. On Apple
E.T.O. 13 the location is

    :E.T.O.:Tools - Objects:MacApp:MacApp 3.0.1•:MacApp 3.0.1• - HD Ready:Libraries:.NoDebug Files:MacApp.lib

The archive is 723,746 bytes with SHA-256
`60ee8456b60b33f4c4bac1958b2983eb9b03ddad8f1fc176f6f8d8057c060383`.
The driver uses it automatically when present. If this is the only
missing input, the six bytes of LDEF 1 are the sole gap. The resulting
inspection fork contains 27 of the 28 program resources.

The [builder](../../tools/otmatch/build_mac_list.py) links five MacApp
modules and three interface modules into a private 302-byte program.
It runs the SDK's Pascal procedure `PatchJmpInstruction` on a guarded
buffer with a null target. Only two OS trap address lookups are simulated,
using the behavior of a 68000 without an on-chip cache. Generation needs
no CD input. The SDK program stays out of the application. The driver
compares all six output bytes with the CD before including them and
records the input and output hashes under `list_definition` in
`resource-map.json`.

MacApp 3.0.1 declares `JmpInstructionTemplate` and the patch procedure
in `UPatch.h` at lines 94 and 139. See `UPatch.cp` at line 287 for
the implementation and `UMenuView.cp` at line 211 for a similar use
in a menu definition. These show how to construct the record with a
contemporary SDK. The original game's build method remains unknown.

## Rebuilding the archive header

With `Runtime323.o` the [resource writer](../../tools/otmatch/mac_resource_fork.py)
produces `archive-header.bin`, the full 256 bytes preceding the first
resource length. It calculates the layout from the catalog, then checks
every byte against the disc. The SHA-256 is
`08e36af8c87f9c813dfb248cb41a4a9fadf381fff41a40ae2cae03838012e427`.
The header contributes zero program bytes. Its offsets here are decimal,
with the end excluded.

| Range | Source |
| --- | --- |
| 0–16 | Data and map positions and lengths computed from all 423 catalog entries |
| 16–48 | End of MPW read and beginning of write |
| 48–80 | Pascal filename in an HFS catalog key, followed by part of the file record |
| 80–114 | File attributes, Finder information and extended Finder information |
| 114–126 | Creation time, empty data fork length and calculated resource fork length |
| 126–256 | Remainder of the visible MPW write fragment and beginning of ioctl |

The reserved portions line up with a 256-byte window starting 116 bytes
into read in the SDK's INTENV segment. The linker places eight library
modules through `_uerror` and resolves all references in read, write and
ioctl. Of the references still visible in the header, two address
`_uerror` and one addresses `_getIOPort`. Both the 3.2 and 3.2.3 runtimes
give the same result. With the 3.3 runtime the `_uerror` displacements
are four bytes larger, changing bytes 157 and 221. This comparison
identifies a compatible layout for the copied file. It cannot identify
the game's assembler or establish which tool left that data in the header.

The filename is Oregon Trail CD. Its length byte and characters take
16 bytes of the 32-byte name buffer. The rest holds the start of an
HFS file record, including the type and creator APPL and OTCD. The
archived Finder coordinates are vertical 6 and horizontal 106. The later
AFP metadata shows 1 and 169. The time field is February 15, 1995 at
09:24:31 on a Mac clock without a recorded time zone. It describes the
file's history and does not date the compilation.

A comparison with 2,635 files on the two MPW SDK discs confirmed the
filename and catalog record overlap in every case. The date agrees
with the HFS creation field for 2,633 files, including all 530 in which
creation and modification differ. The resource length agrees for all
2,635 files. The media, their relative order and eight bytes of Resource
Manager state in the map still come from the user's disc.

The Macintosh HD Install copy has vertical coordinate 0 and horizontal
coordinate 138. The repeated vertical coordinate at the end of the
32-byte name field accounts for the third differing byte. With
`MAC_CD` and `MPW_LIBS`, the driver also writes `installed-header.bin`
and compares it to the installation copy. REA verified both 256-byte
headers and the full 7,552-byte map. Neither contributes to program
instruction coverage.

The self-test exercises both the complete and partial paths with a
synthetic fork and rejects a full archive without its rebuilt header.
With the runtime present it also rejects changes at 14 header positions.
The inspection fork always uses its own shorter layout and zeroes the
reserved space and map state.

## How to read a build

The driver creates a new `mac-*` folder for each run. Keep its contents together. Begin with `resource-map.json` and check the `complete` field.

* `archive-map.bin` contains the complete target map. A partial inspection fork has a smaller map containing only its actual resources.
* [code/link.json](mac-code-link.md) lists procedures, library ranges, loader slots, gaps and references to missing functions. Complete CODE payloads and individual verified fragments have separate files.
* [runtime/application-data.json](mac-runtime.md) distinguishes named storage from unassigned zero-filled bytes. CODE 23 can match with some zero-filled storage still unnamed.
* `controls/layout.json` lists the control entry, helper and artwork positions. `runtime/layout.json` lists the separately linked library tails.
* `resource-map.json` records the independent header and runtime hashes under `archive_header` when the SDK runtime is present. It reports every program range, excluded interval and resource origin. Its `linked_bytes` includes verified fragments. Its `linked_resource_bytes` counts only full program resources included in the output fork.

The [resource writer](../../tools/otmatch/mac_resource_fork.py) rebuilds the reference ordering and 7,552-byte resource map, checking all 423 entries. The 28 program resources occupy 191,944 bytes, including the jump table, runtime, initialization data and controls. The other 395 resources contain 297,639 bytes of original CD assets. They are excluded from program progress.

**Oregon Trail.partial.rsrc is for inspection only.** It omits each incomplete program resource, even when most of its routines match. It has a rebuilt map and cleared reserved fields. Calls to absent segments can still appear in complete resources. A complete build includes the rebuilt header and original map state, compares every byte, and writes `Oregon Trail CD.rsrc` only if the comparison succeeds.

To repeat the comparisons without running MPW, use objects from a complete build of the current sources. Replace `mac-EXAMPLE` with its folder name. If you supplied a fork or image when compiling, pass the same file again with `--fork` or `--cd-image`.

```powershell
$run = 'a/release/mac/mac-EXAMPLE'
$obj = (Get-ChildItem "$run/mpw-*/helpers.o").FullName
python -B tools/otmatch/build-release-mac.py --object $obj --runtime-dir a/mpw-libs `
    --data-object "$run/runtime/application_data.o" --control-object "$run/controls/controls.o" `
    --table-object "$run/pixel_tables.o" --callbacks-object "$run/entries/callbacks.o" `
    --routines-dir "$run/routines" --output-dir a/relink --self-test --require-complete
```
