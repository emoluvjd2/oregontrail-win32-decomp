# Building the Macintosh resource fork

The Mac application on the CD has an empty data fork. The 499,083-byte resource fork contains the program and its assets. A copy made without preserving the named stream can lose the whole application. The [build driver](../../tools/otmatch/build-release-mac.py) accepts a preserved raw fork through `--fork`. The default input is `Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource`.

From the repository root, run GNU Make with the local kit paths set in [the build guide](../../src/README.MD).

```powershell
mingw32-make -f src/MAKEFILE TARGET=mac
mingw32-make -f src/MAKEFILE TARGET=all
mingw32-make -f src/MAKEFILE TARGET=mac MAC_REQUIRE_COMPLETE=1
```

The first two commands verify the available source and report the unresolved ranges. The last command also requires every program resource and an identical full fork. The Mac build runs compilers in an offline guest. It does not run the game.

## Data read from the supplied CD

The build expands four initializers in temporary compiler input. The checked-in C files keep their array declarations and use the following markers.

| Template | Marker | Location in the verified resource fork |
| --- | --- | --- |
| [controls.c](../../src/otmac/controls.c) | `CD_BITMAP(buttonUp)` | CDEF 10, 276 bytes at offset 1,256 |
| controls.c | `CD_BITMAP(buttonDown)` | CDEF 10, 276 bytes at offset 1,532 |
| [application_data.c](../../src/otmac/application_data.c) | `CD_MESSAGE(wrongVersionMessage)` | Decoded CODE 23, 56-byte slot at A5 minus 0x3288 |
| application_data.c | `CD_MESSAGE(dataFilesMissing)` | Decoded CODE 23, 30-byte slot at A5 minus 0x20d4 |

The [control checker](../../tools/otmatch/check_mac_controls.py) reads each 42 by 46 bitmap as 46 rows of three big-endian words. The [A5 checker](../../tools/otmatch/check_mac_a5.py) checks each Pascal string's length, characters and zero padding. Both verify the template, the expanded input and the compiled object against separate SHA-256 values. Relinking an existing object checks the same CD data. The linked byte totals include these data fields. Keep the resulting objects and resource forks local.

## Verified coverage

The 465-function build supplies 105,216 bytes of game modules. The loader, libraries, A5 initializer and controls bring the linked total to **123,046 of 191,944 program bytes**. The 17 complete resources contribute 59,226 of those bytes. Fragments account for another 63,820 bytes. REA compared 79 full resources and contiguous fragments with the matching CD ranges. Both sets were identical. The inspection fork is 366,113 bytes with SHA-256 `357a6084e2f4697c84fe420a7eb8aaae1f6c4c05b30677beb54e03601bf8e269`.

| Remaining resource | Bytes open |
| --- | ---: |
| Main, CODE 1 | 11,364 |
| Init, CODE 3 | 4,940 |
| Main2, CODE 4 | 10,750 |
| [Animator, CODE 6](mac-animator-transfers.md) | 8,682 |
| Main3, CODE 7 | 5,724 |
| Config, CODE 9 | 4,616 |
| Display, CODE 10 | 5,462 |
| Hunt, CODE 14 | 10,940 |
| Management, CODE 16 | 6,386 |
| Model, CODE 17 | 28 |
| List control, LDEF 1 | 6 |
| Total | 68,898 |

## Compiler evidence

The [game](mac-mpw-2026-12-14.md) and [A5 declarations](mac-runtime.md) use MPW C 3.2.4 with `-mbg off`. The [control definitions](../../src/otmac/controls.c) use MPW C 3.1 with `-mbg on`. The two toolchains came from different SDK releases. Both use ToolServer. The game uses the [extended rounding change](../../tools/otmatch/prepare_mps.py) to the mps emulator. The A5 declaration unit and control definitions retain the unmodified runner. Header versions matter. For example, the MPW 3.1 OSUtils.h version of SetCurrentA5 returns the saved A5 on the stack, matching the Index control.

For a controlled comparison I held the 426-function game source, headers and emulator fixed. The reference was the verified 137,306-byte object with SHA-256 `d75ccc5a7c1f88ad5670c039694bbfe1b51cad38669543136feac961ad88749d`. The figures here count functions with identical object code and relocation records. They describe this historical comparison set only.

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

The three 426-function results were also byte-identical as whole objects. That agreement establishes a compatible compiler configuration. It cannot distinguish default options from explicit equivalents or identify the compiler for an unrecovered routine. In separate tests, 192 MPW C variants of the timer entry used a stack argument. The CD receives a pointer in A0 and saves a different set of registers. A positive control using the SDK's VInstall declaration passed an argument in A0 at the call site. This explains why changing a prototype alone does not establish the callback entry convention. The timer wrappers, the system callback and the list control jump remain outside the C build.

## The three Control Manager resources

Use the [Apple MPW 3.0 and 3.1 CD](https://archive.org/details/apple-mac-mpw-3.0-3.1). Set `MPW_CONTROLS` to a separate folder containing the files below, without subdirectories. The [guest](../../tools/otmatch/mac_mpw_guest.py) checks each SHA-256 before invoking the compiler.

* Copy the same `mps-runner` and `ToolServer.rsrc` used for the main game.
* Export the **resource fork** of `MPW 3.1:Tools:C` as `C.rsrc`. Its SHA-256 is `555cf3b2979a92829fa93e5d68f5ac856cb6af3c25f7f008935e2379d402f923`.
* Export unmodified data forks of `Types.h`, `Quickdraw.h`, `Controls.h`, `Memory.h`, `OSUtils.h` and `Resources.h` from `MPW 3.1:Interfaces:CIncludes`. Preserve their Mac line endings.
* In `MPW_LIBS` put the [five runtime library data forks](mac-runtime.md) from MPW 3.1 and 3.2.3. The compiler kit and library folder serve separate purposes.

The [control linker](../../tools/otmatch/check_mac_controls.py) compiles five C functions once. The two copies of GetColor have separate callers. Each control carries MacsBug symbols after its return instructions. The upper-case names reflect Pascal linkage. The two 42 by 46 button faces are arrays of bitmap rows. The Picture control addresses them within its own movable resource. For those two object references, the linker changes the compiler's A5-relative LEA to a PC-relative LEA and calculates the displacement from the linked position of each array. It checks the instruction, symbol, relocation class and use count before converting. No executable instructions are taken from the CD.

| Resource | C object, names and artwork | Linked SDK bytes | Relocations in the C object | Total bytes |
| --- | ---: | ---: | ---: | ---: |
| Page, CDEF 8 | 976 | 194 | 10 | 1,170 |
| Picture, CDEF 10 | 1,808 | 272 | 16 | 2,080 |
| Index, CDEF 14 | 1,374 | 220 | 15 | 1,594 |
| Total | 4,158 | 686 | 41 | 4,844 |

The compiler object is 4,586 bytes with SHA-256 `e2d4c7708a58c9270c4659784f00b3a277536f85fd4bda1170aadce4c7cea2b0`. MPW warns about the unused variant argument in Page and Index. This parameter belongs to the Control Manager callback signature. The checker independently finds all six procedure instances, compares the three complete resources and rejects 67 changes across code, operands, names, bitmaps and library tails.

## How to read a build

The output directory contains a fresh `mac-*` folder. Keep the whole folder together.

* [code/link.json](mac-code-link.md) lists procedures, library ranges, loader slots, gaps and references to missing functions. Complete CODE payloads and individual verified fragments have separate files.
* [runtime/application-data.json](mac-runtime.md) distinguishes named storage from unassigned zero-filled bytes. CODE 23 can match with some zero-filled storage still unnamed.
* `controls/layout.json` lists the control entry, helper and artwork positions. `runtime/layout.json` lists the separately linked library tails.
* `resource-map.json` reports every program range, excluded interval and resource origin. Its `linked_bytes` includes verified fragments. Its `linked_resource_bytes` counts only full program resources included in the output fork.

The [resource writer](../../tools/otmatch/mac_resource_fork.py) rebuilds the reference ordering and 7,552-byte resource map, checking all 423 entries. The 28 program resources occupy 191,944 bytes, including the jump table, runtime, initialization data and controls. The other 395 resources contain 297,639 bytes of original CD assets. They are excluded from program progress.

**Oregon Trail.partial.rsrc is for inspection only.** It omits each incomplete program resource, even when most of its routines match. It has a rebuilt map and cleared reserved fields. Calls to absent segments can still appear in complete resources. A complete build will restore the reserved file and map metadata, compare every byte, and write `Oregon Trail CD.rsrc` only if the comparison succeeds.

To repeat the comparisons without running MPW, point the driver at its previous objects and a fresh output folder. Use a set of objects from the current sources.

```powershell
$run = 'a/release/mac/mac-EXAMPLE'
$obj = (Get-ChildItem "$run/mpw-*/helpers.o").FullName
python -B tools/otmatch/build-release-mac.py --object $obj --runtime-dir a/mpw-libs `
    --data-object "$run/runtime/application_data.o" --control-object "$run/controls/controls.o" `
    --output-dir a/relink --self-test
```
