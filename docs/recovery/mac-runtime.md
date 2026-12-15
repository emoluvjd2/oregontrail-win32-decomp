# Macintosh MPW runtime, control libraries and global data

[check_mac_runtime.py](../../tools/otmatch/check_mac_runtime.py) links Apple library modules at the recovered offsets and compares the results with the Mac CD. [check_mac_a5.py](../../tools/otmatch/check_mac_a5.py) adds the two MPW C objects that supply the game's initialized globals. With both objects the complete 3,360-byte `CODE 23` matches the CD. These checks are static. They do not exercise game startup or prove the original source files, compiler version or project settings.

## Reproduce the build

Follow the [MPW C setup](mac-mpw-2026-12-14.md) for the isolated compiler kit and the game object. Place the following Apple library **data forks** together outside source control. The loader checks each input's SHA-256 before parsing it. The first two files are required.

| Local filename | Apple distribution | Path below the selected MPW folder |
|---|---|---|
| `Runtime323.o` | [E.T.O. 13, MPW 3.2.3](mac-static-spans-2026-12-14.md#mpw-runtime-identification) | Libraries/Libraries/Runtime.o |
| `Interface323.o` | E.T.O. 13, MPW 3.2.3 | Libraries/Libraries/Interface.o |
| `CInterface310.o` | [MPW CD-ROM, MPW 3.1](https://archive.org/details/apple-mac-mpw-3.0-3.1) | Libraries/CLibraries/CInterface.o |
| `Runtime310.o` | MPW CD-ROM, MPW 3.1 | Libraries/Libraries/Runtime.o |
| `Interface310.o` | MPW CD-ROM, MPW 3.1 | Libraries/Libraries/Interface.o |

The 3.1 volume also includes 3.0. Use the `MPW 3.1` folder. The archive used for comparison has ZIP SHA-1 `dae7f323a612a4f8b0adb0f100f85aeb195e4539`. The individual data fork hashes are in `CONTROL_OBJECTS` and [OBJECTS](../../tools/otmatch/check_mac_mpw.py).

From the repository root, set `$libraries` to this directory, `$kit` to the compiler kit and `$object` to the path of the verified `helpers.o`. Choose a new output directory for each run.

```powershell
python -B tools/otmatch/check_mac_runtime.py $libraries --game-object $object `
    --kit $kit --output-dir a/mac-runtime --self-test
```

* For a second run without invoking the compiler, replace `--kit $kit` with `--data-object a/mac-runtime/application_data.o` and change the output directory. Both modes verify the checked-in data source and the resulting object.
* With `--game-object` alone the report identifies the remaining application data. Without either game input the runtime check still tests the encoder by round-tripping the CD's decoded A5 image. This diagnostic supplies no application bytes to the build.
* Use `--fork` to compare with a separately preserved copy of the Mac application resource fork. The default reads the resource stream on the sample executable.
* The [CODE linker](mac-code-link.md) uses the same `load(directory)` API. Its inputs are the selected library files and the recovered link layout. It does not need the game resource fork to construct these sections.

## Library link

`layout.json` records the file, starting offset, size and digest of each independent section. `modules` gives the ordered CODE modules and `cdef_modules` gives the origin, size and reference count of each control helper. The ranges below are hexadecimal with exclusive ends. The linker treats every CODE and CDEF resource as a separate address space.

| Resource | Range | Bytes | Contents |
|---|---|---:|---|
| CODE 1 Main | `42c6–5a84` | 6,078 | 12 runtime and 69 Toolbox modules |
| CODE 22 SANELIB | `0000–0018` | 24 | Segment header and `_XTOI` from Runtime.o |
| CODE 23 %A5Init | `0000–01b0` | 432 | Segment header and five initializer modules |
| CDEF 8 | `03d0–0492` | 194 | Arithmetic and Memory Manager |
| CDEF 10 | `0710–0820` | 272 | Point test, arithmetic and Memory Manager |
| CDEF 14 | `055e–063a` | 220 | Point test, arithmetic and Memory Manager |
| A5 data | `-0258–0000` | 600 | Ten runtime storage modules before A5 |

The final row measures uncompressed memory. Counting it as another resource would duplicate part of CODE 23. The short `CODE-23.bin` contains only the linked executable prefix. The complete resource replaces that prefix when combining outputs.

The 87 CODE modules have 113 relocations. A local call addresses the target relative to its operand word. Cross-segment calls use the callee's loader slot through A5. The startup call to `main` targets `17b4`. The `_RTInit` call to `_DataInit` uses slot `0d7a`. The library export map verifies 67 slots in CODE 0. Interior labels and differences between symbols are preserved. An ambiguous sequence can sometimes be identified by a caller's named relocation, as with `HOPEN` and `PBHOPEN`.

Four single-byte holes in the Apple object records are zero-initialized. One is in `_DATAINIT` and the others are in `SYSENVIRONS`, `NATPASCALLS` and the AppleTalk module containing `LISTEL1`. That last module occupies 239 bytes, so the next module starts after a one-byte alignment pad.

### The three control resources

The controls use an older combination of library code. With all three MPW 3.1 libraries the linker places 24 modules, resolves 17 references and reproduces **686 bytes**. Each resource ends exactly at the last linked module. The control procedures, debug names and the bitmap data before the libraries are outside these ranges.

* In CDEF 10 and 14, `ptinrect` occupies 26 bytes. The C interface in 3.1 and the combined interface in 3.2.3 supply identical code.
* Each copy of `LDIVTS`, `LMODTS` and `ULMODTS` occupies 16, 46 and 88 bytes respectively. The controls call `LDIVT` eight bytes into the first module. The earlier stack entry is part of that same module. Both arithmetic calls resolve to interior labels. MPW 3.2.3 ships different arithmetic for the main program.
* The control code calls `HLOCK` and `HUNLOCK`. Their PC-relative jumps lead to `SAVERETA1` in `COMPACTMEM`, which stores the result in `MemErr` and returns through the saved address. CDEF 10 also uses `DISPOSHANDLE`, `GETHANDLESIZE`, `SETHANDLESIZE` and `HNOPURGE`. The two exits from `GETHANDLESIZE` select `SAVERETA1` on failure and `SAVE0RETA1` on success. These named references explain why `COMPACTMEM` is present even without a direct call to the start of the module.

Without `CInterface310.o` the loader uses the identical point helper in `Interface323.o`. Without `Runtime310.o` it can use the identical three arithmetic modules in `Runtime320.o` from E.T.O. 13's MPW for 68000 folder. Point helpers alone supply 52 bytes. Adding arithmetic brings the total to 502. Adding `Interface310.o` resolves the remaining 184 bytes of Memory Manager glue.

## Reconstructing CODE 23

The 68K A5 register addresses a block of global variables. The linker allocates a cleared 14,126-byte image and populates it from named MPW modules. The last 600 bytes include QuickDraw storage, the standalone environment and `__MyEnv`. Runtime.o specifies 190 bytes of storage for `_SAGlbls` and three references to it from `_IntEnv`.

The verified build used 458 game definitions. The counts below distinguish storage with a source declaration from unclaimed zero-filled ranges.

| Origin | Definitions | Bytes with declarations | Bytes in initialized definitions |
|---|---:|---:|---:|
| [helpers.c](../../src/otmac/helpers.c) | 362 | 8,507 | 1,511 |
| [application_data.c](../../src/otmac/application_data.c) | 96 | 1,554 | 1,554 |
| Game total | 458 | 10,061 | 3,065 |

The remaining **3,465 of 13,526 application bytes** are zero in all 91 gaps. They may include alignment or globals whose owners have yet to be recovered. The link leaves those bytes cleared. `application-data.json` reports every declaration and every unowned span separately. The exact initializer proves all nonzero bytes can be regenerated. It does not resolve the types or boundaries of the gaps.

Each declaration in `application_data.c` has a checked 68K instruction and signed A5 displacement in `FIELDS`. The verifier rejects overlapping declarations, altered accesses and module sizes inconsistent with the layout. It also checks the entire storage of each definition after placement. The names describe the observed use. The precise C spelling and choice between string literals and named arrays remain inferred.

* The Display code at `2010` indexes a table of QuickDraw rectangles in eight-byte steps. At `4650` a separate table maps two color indices to the high and low halves of a packed byte.
* The two accesses at Hunt `28ca` and `28d6` combine a minimum weight with a random variation. Compare the corresponding tables in the [Win16 hunt code](../../src/otwin16/huntgame.cpp). The Mac has eleven entries per table and uses its own ordering. At `1600` the hunt duration is converted from seconds to ticks.
* Main uses the trail scene lookup at `39ce` and `410a`. The two save prompts at Main3 `0814` and `082a` have separate addresses despite their identical text. Most messages use MPW length-prefixed strings. The network alert diagnostic is a C string.

The encoder separates runs at two or more consecutive zero bytes. Repeated gap and length pairs share one descriptor. Short even lengths and gaps use four-bit word counts. Other counts use the variable-length byte encoding read by the initializer. The 141 literal runs occupy 2,892 encoded bytes. A separate delta-coded relocation table identifies three longwords at offsets 13,842, 13,846 and 13,858 within the A5 image. The trailer points to the header at `01b2` and ends with `mpwd`.

## Checks and limits

The complete `CODE-23-complete.bin` has SHA-256 `7a02c2d0770742b5d2268b9d30d3ade27ef8f6f85a3e7dbc64d3af1d980d73a9`. It is emitted only after a successful comparison with both game objects supplied. The extra object uses the same isolated MPW C guest as the game code.

With all libraries and both game objects, `--self-test` detects 37 altered runtime and control locations and 192 separate changes to application references or data. REA independently compared the seven generated library sections against their corresponding CD ranges, using the decoded A5 image for the runtime globals. A second comparison checked the complete CODE 23 against the original resource. Both comparisons reported identical content.
