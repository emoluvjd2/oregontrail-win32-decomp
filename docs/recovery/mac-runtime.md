# Macintosh MPW runtime, control libraries and global data

[check_mac_runtime.py](../../tools/otmatch/check_mac_runtime.py) links Apple library modules at the recovered offsets and compares the results with the Mac CD. [check_mac_a5.py](../../tools/otmatch/check_mac_a5.py) adds the two MPW C objects that supply the game's initialized globals. With both objects the complete 3,360-byte `CODE 23` matches the CD. These checks are static. They do not exercise game startup or prove the original source files, compiler version or project settings.

## Reproduce the build

Follow the [MPW C setup](mac-mpw-2026-12-14.md) for the isolated compiler kit and the game object. The [guest worker](../../tools/otmatch/mac_mpw_guest.py) lists the current inputs and hashes for each translation unit. Place the following Apple library **data forks** together outside source control. The loader checks each input's SHA-256 before parsing it. The first two files are required.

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

The build with 696 game functions in `helpers.o` links 603 game globals from the two C objects. The initialized column includes the full size of each definition with an explicit initializer, including any zero bytes.

| Origin | Definitions | Bytes with declarations | Bytes in initialized definitions |
|---|---:|---:|---:|
| [helpers.c](../../src/otmac/helpers.c) | 602 | 13,200 | 2,829 |
| [application_data.c](../../src/otmac/application_data.c) | 1 | 256 | 256 |
| Game total | 603 | 13,456 | 3,085 |

For example, `PrepareDisplay` passes four empty Pascal strings to `ParamText`. Their separate A5 addresses are `-3158`, `-3156`, `-3154` and `-3152`. The compiler emits two zero bytes for each definition. These eight bytes have explicit owners even though leaving the memory cleared would produce the same image.

Three inferred declarations account for 232 bytes that were previously unassigned. Neither the initializer nor the compiled game instructions changed.

* `talkPrompt` starts at A5 minus 0d72. The next global, `speaker`, is at minus 0c72. The 256-byte interval fits a Str255. TalkOptions copies a Pascal string from a Str255 local. The first prompt in STR# 3015 is only 28 characters, so the resource alone cannot establish the buffer capacity. The two adjacent name strings remain Str31.
* `mapSteps` and `legMiles` start at minus 2c0e and minus 2bc6. Each occupies a 72-byte interval up to the next table. The following table, `trailSceneFrames` at minus 2b7e, also has 18 entries. There are 18 stops and 17 legs. The first 17 pairs have explicit values and the unused last pair defaults to zero. All eight map paths agree with the step counts. The [Win16](../../src/otwin16/landmark.h) and [Win32](../../src/otwin32/trail/landmark.h) landmark records distinguish normal and alternate distances as well. They provide no independent evidence for the Mac array lengths.

Main uses the two bytes at A5 minus `1850` as a signed index, now
declared as `short effectIndex` in [helpers.c](../../src/otmac/helpers.c).
At `2d76`, `2d82`, `2d9e`, `2db6` and `2e16` the code loads the word,
sign-extends it and multiplies it by four to index records. The read
at `2e7c` and increment at `2e80` both address the same word.
The queue count at minus `1852` and the flag at minus `184e` have their
own accesses. The name is inferred. The index starts at zero, so its
declaration changes neither CODE 23 nor the total program bytes matched.

The linker orders the declarations by recovered address. Starting just
below the 600 runtime bytes, it allocates each compiled definition downwards
in whole words. This reproduces all 603 recorded displacements and ends at
A5 minus `372e`. The 70 odd-sized declarations each leave a single zero
above them. The compiled storage and these 70 alignment bytes account for
all **13,526 application bytes**. The JSON report keeps those bytes in
`unowned` and `possible_word_padding` and reports zero `unexplained_bytes`.
It cannot distinguish the original author's padding from unused storage
solely by inspecting zero bytes.

ReflectRows owns the 256 bytes at A5 minus 220e. MPW reserves this table without initial contents. The first reflected monochrome image fills it with reversed bit patterns.

The second unit compiles ReducePixels alongside its [CD-supplied palette table](mac-build.md#data-read-from-the-supplied-cd). The [code linker](mac-code-link.md) checks its 136-byte extent separately from the 256-byte data record. The palette conversion table in `application_data.c` has a checked 68K instruction and signed A5 displacement in `FIELDS`. The verifier rejects overlapping declarations, altered accesses and module sizes inconsistent with the layout. It also checks the entire storage of each definition after placement. The names describe the observed use. The precise C spelling and choice between string literals and named arrays remain inferred.

* The Display code at `2010` indexes a table of QuickDraw rectangles in eight-byte steps. At `4650` a separate table maps two color indices to the high and low halves of a packed byte.
* Main now owns the dialog and disk diagnostics, the current effect number and the two-byte empty string used by TRIMSPACES. The other recovered data includes the window frame, trail scenery and event loop state.
* The two accesses at Hunt `28ca` and `28d6` combine a minimum weight with a random variation. Compare the corresponding tables in the [Win16 hunt code](../../src/otwin16/huntgame.cpp). The Mac has eleven entries per table and uses its own ordering. At `1600` the hunt duration is converted from seconds to ticks.
* Main2 now owns the guide-page and export messages, the transfer state and all seven trade substitution keys. The eighth word of `basePrices` is zero. SetupTrade reads it while building the price table, then excludes fresh food from payment. The extra two bytes were already zero in the expanded image.
* Management owns both time dialog rectangles, identified by DrawTimeOptions and its event filter. The default scores come from the existing Configuration record. The network mode and hunt time are fields of its settings block.
* The trail scene table and both save prompt declarations live in `helpers.c`. The build fills the prompts from the CD. Main uses `trailSceneFrames` at `39ce` and `410a`. Main3 references `savePrompt` at `0814` and `confirmSavePrompt` at `082a`. The prompts have separate addresses despite their identical text. Most messages use MPW length-prefixed strings. The network alert diagnostic is a C string.

The encoder separates runs at two or more consecutive zero bytes. Repeated gap and length pairs share one descriptor. Short even lengths and gaps use four-bit word counts. Other counts use the variable-length byte encoding read by the initializer. The 141 literal runs occupy 2,892 encoded bytes. A separate delta-coded relocation table identifies three longwords at offsets 13,842, 13,846 and 13,858 within the A5 image. The trailer points to the header at `01b2` and ends with `mpwd`.

### Checking word alignment

The [Apple Link check](mac-build.md#checking-the-objects-with-apple-link)
takes names and sizes from `helpers.o` and `application_data.o`. It compiles
a separate C program with 603 uninitialized arrays in recovered order.
Each function reads the first byte of up to 100 arrays to stay within
MPW C's reference limit. A reference to QuickDraw brings in the same
600 runtime bytes. This program is linked only, never run.

The two diagnostic links use MPW Link 3.2.3 with `-f`. The MPW Command
Reference describes this option under Link as combining common definitions
of the same name, allocating the largest size and allowing one initializer.
Both declarations of each global have the same size in this test. The
option is useful for the experiment. Its use in the original build is
unknown.

| Objects after the diagnostic and before the SDK libraries | Addresses matching | Initialized game definitions | Initializer bytes including header |
| --- | ---: | ---: | ---: |
| None | 603 | 0 | 580 |
| Both game objects | 603 | 220 | 3,360 |

The diagnostic's `main` comes first. In the second link Apple reports a
duplicate `main` in the game object. The checker requires exactly that
warning and checks the object supplying every initialized value. The
order is supplied to both tests, so neither recovers the original file
organization.

The small program puts `%A5Init` in CODE 2 after two jump slots. The
game puts it in CODE 23 after 427. The checker verifies each four-byte
header against its own CODE 0 table. From byte 4 through the trailer,
all 3,356 bytes match, including the runtime, compressed values and
relocations. REA independently compared those bytes with the CD. The
SHA-256 of each body is
`7227909a085a7970a815dd11164d5f36272e959d3e67e698191395fef4feac16`.
The complete 3,360-byte game resource still comes from the project linker.

An earlier alignment test used temporary symbol names, a 22,286-byte
object without initializers and both Apple libraries. REA found the
default link map and resource dump identical to those from `-ad 2`.
Every other tested setting changed both files. These results identify
a compatible alignment for this layout. They do not distinguish the
default from an explicit option or identify an assembler.

| MPW Link setting | Global bytes (hex) | Changed application addresses out of 603 |
| --- | ---: | ---: |
| Default | `372e` | 0 |
| `-ad 1` | `36e8` | 598 |
| `-ad 2` | `372e` | 0 |
| `-ad 4` | `3984` | 603 |
| `-ad 8` | `4100` | 603 |

Seven smaller programs separately tested initialized and uninitialized
definitions. A declaration of three bytes occupied four, while the
compiler object still reported three. The resulting A5 initializer uses
the full word-aligned extent. CODE 0 reserves space rounded up to a
multiple of four. Here are the cases nearest the game's size.

| Additional byte array length | Initializer extent | CODE 0 reservation |
| ---: | ---: | ---: |
| 13,706 | `372c` | `372c` |
| 13,707 | `372e` | `3730` |
| 13,708 | `372e` | `3730` |
| 13,709 | `3730` | `3730` |
| 13,711 | `3732` | `3734` |

The game has the same `372e` and `3730` pair. The two bytes of extra
reservation are separate from the 70 bytes of alignment between globals.

## Checks and limits

The complete `CODE-23-complete.bin` has SHA-256 `7a02c2d0770742b5d2268b9d30d3ade27ef8f6f85a3e7dbc64d3af1d980d73a9`. It is emitted only after a successful comparison with both game objects supplied. The extra object uses the same isolated MPW C guest as the game code.

With all libraries and both game objects, `--self-test` rejected 37 changes to runtime and control locations and five changes to application data or placement. Three of the latter remove the index, shorten it by a byte or shift the base of the runtime. For the remaining table in `application_data.c`, the test changes the instruction's A5 displacement and then tests a separate change to the stored value. The results appear in `comparison.json` under `rejected_changes` and `application.rejected_changes`.

REA independently compared the seven generated library sections against their corresponding CD ranges, using the decoded A5 image for the runtime globals. A second comparison checked the complete CODE 23 against the original resource. Both comparisons reported identical content.
