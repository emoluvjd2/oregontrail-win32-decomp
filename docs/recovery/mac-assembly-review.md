# Can C replace the Macintosh assembly?

**No complete C replacement passed the byte check.** The [application build](mac-build.md)
uses 697 C game procedures and 12 assembly procedures. The latter account
for 7,418 of the 191,944 program bytes. A shared macro emits 4,600 of
those bytes from two pixel operations. All six external lookup tables
are compiled from [C declarations](../../src/otmac/pixel_tables.c).

A replacement has to reproduce an entire procedure at its original
address, including incoming arguments, registers saved for the caller,
branch destinations, and references to other code and data. Reusing
a substring of compiler output or injecting machine code into a C
declaration would defeat that comparison. The reference program is
available to the verifier only after code generation.

## A fresh compilation of the C alternatives

After the complete fork matched, I recompiled the maintained
[callbacks](../../src/otmac/experimental/callbacks.c),
[string and image helpers](../../src/otmac/experimental/main_helpers.c)
and [graphics routines](../../src/otmac/experimental/animator_transfers.c)
with MPW C 3.2.4. Each run used the same include files and `-mbg off`.
I tested defaults, `-opt off`, `-opt full`, `-opt on,nopeep`,
`-opt on,nocse`, `-model near -opt on`, `-bigseg`, and `-b` separately.
The 24 object files had 14 distinct hashes. Explicit near and on
matched defaults for all three sources.

The table shows byte lengths of the individual named entry in each
object. Shared C helpers are separate. In particular, the C entry for
ClearBackground delegates most work to PaintBackground, ClearSpan and
FillSpan. The CD keeps both operations and their local loops together.
The CD column excludes the six separately linked C tables.

| Entry | CD | Default | Off | Full | No peephole | No CSE | Big segment | `-b` |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| ConfigCompletion | 22 | 42 | 42 | 42 | 42 | 42 | 46 | 42 |
| PacketRetrace | 28 | 42 | 42 | 42 | 42 | 42 | 46 | 42 |
| ModelRetrace | 28 | 42 | 42 | 42 | 42 | 42 | 46 | 42 |
| CopyString | 30 | 46 | 46 | 42 | 46 | 46 | 44 | 46 |
| EditString | 142 | 258 | 290 | 212 | 288 | 256 | 254 | 258 |
| UnpackFields | 152 | 216 | 232 | 196 | 232 | 216 | 212 | 216 |
| UnpackRuns | 134 | 136 | 138 | 124 | 138 | 136 | 132 | 136 |
| ExpandPaletteIndices | 104 | 96 | 96 | 90 | 96 | 96 | 92 | 96 |
| MaskRows | 3782 | 86 | 86 | 86 | 86 | 86 | 82 | 86 |
| CopyRows | 1022 | 80 | 80 | 80 | 80 | 80 | 76 | 80 |
| TransferBits | 1280 | 764 | 774 | 754 | 774 | 764 | 760 | 764 |
| ClearBackground | 694 | 22 | 22 | 22 | 22 | 22 | 24 | 22 |

All 96 named entries differ in length. Each also differs within the
first nine bytes, before its first relocatable instruction. The
application linker cannot repair either difference. These tests rule
out these particular combinations of source and options. They do not
identify a unique compiler for any of the twelve original procedures.

## Which differences matter?

### Three system callbacks

[The wrappers](../../src/otmac/callbacks.a) read a pointer in A0,
load the application's A5 and preserve the interrupted program's
registers. All processing stays in the C workers. The compiler's
[save-list generator](mac-callbacks.md#why-assembly) removes A6 and
A7 from the ordinary integer save mask. Replaying all 65,536 input
patterns produced 16,384 distinct masks and none containing A6 or
A7. All three callbacks save A6. Of the 696 procedures in the final
helpers.o, 450 begin with a multiple-register save, with or without
a preceding frame setup. None saves A5, A6 or A7 in that list.

### Three image unpackers

[The image procedures](../../src/otmac/unpack.a) save all sixteen
integer and address registers. The same compiler limit applies to
them. UnpackRuns comes within two bytes of the target in two settings,
on opposite sides of the required length. Both have a different
stack frame. The [decoder tests](mac-main-c.md) check the C models
against the original streams, including the bytes consumed by each call.

### Two Pascal string operations

[CopyString](../../src/otmac/strings.a) is the most promising candidate
for another compiler study. It saves no general registers and uses one
byte move that advances both pointers, followed by a decrement and
branch. The shortest earlier MPW C loop was 38 bytes. The CD routine
is 30 bytes. The [other MECC program](mac-main-c.md#evidence-from-a-second-mecc-program)
on the disc has the same copy and a slightly different EditString.

After the match, a second set of 432 variable-length Symantec C loops
used different alignments and optimizations. All 17 distinct generated
loops passed the 256 string lengths. None used the required byte loop.
Of 492 fixed-size controls, 300 did generate decrement-and-branch loops.
Every one copied longwords, including with one-byte alignment. Such
a fixed-size transfer would also change bytes beyond the string.

EditString has the same frame and saved register group as the two
indexed row procedures. Its restoration through the stack pointer
differs from the ordinary MPW C frame-relative restore. The comparison
also checks the high byte of each length argument independently of
the unused padding byte.

### Four Animator procedures

* [MaskRows and CopyRows](../../src/otmac/rows.a) calculate a destination
  within the unrolled sequence once and reuse it on every line. MPW C
  [reproduces all 4,600 repeated bytes](mac-animator-c.md#matching-the-straight-line-pixel-operations)
  in standalone functions. Their framing, dispatch and returns differ.
  Extracting only the middle of those functions would lose their
  original calling convention.
* [TransferBits](../../src/otmac/transfer.a) uses four mode offsets
  relative to the start of the table. In a follow-up with MPW C and
  Symantec C, all 72 indexed switches used a base two bytes earlier.
  Adding a fifth case that shares a destination retained five offsets.
  Of 96 mode controls, 84 passed 2,856 synthetic calls. Twelve variants
  were excluded after one failed to preserve the source. These test
  procedures do not enter the application.
* [ClearBackground](../../src/otmac/background.a) has an alternate fill
  entry. Its two local loops receive six values in registers and reuse
  the outer frame. Both modes jump into a run of stores. Sixteen
  additional C probes for chunked row and fill loops also produced
  indexed jumps with the wrong base.

The [Animator evidence](mac-animator-c.md) includes both positive and
negative compiler results. Symantec C can reproduce the exact opening
and return of the indexed rows. Its interior instructions and table
placement still differ.

## Windows follow-up

The [Windows compiler comparison](win95-sprite-loops-2026-12-14.md#cross-check-after-completing-the-macintosh-build)
also tested C++ replacements for the three Windows sprite loops.
The different register saves and the Win16 source lines support
retaining those loops in both Windows versions.

## Repeat the compiler comparison

From the repository root, set `$build` to the completed Mac directory
containing `resource-map.json` and `$kit` to the MPW kit used for
that build. The [comparison script](../../tools/otmatch/check_mac_assembly_c.py)
needs the same Python dependencies as the emulator checks.

```powershell
python -B tools/otmatch/check_mac_assembly_c.py --build "$build" --kit "$kit" --output-dir a/review
```

The script verifies the complete fork against the CD hash, compiles
the three C files under each profile and prints the individual lengths.
Its `results.json` records object and routine hashes, the first differing
byte and the offset of the first instruction the linker could change.
The script flags any candidate that needs a full link. The first
difference alone cannot establish a match. The experiment never
substitutes its objects into the application.

## Recheck the release

With the [local build kit](../../src/README.MD) configured, run

```powershell
mingw32-make -f src/MAKEFILE reconstruct TARGET=mac MAC_REQUIRE_COMPLETE=1 MAC_CHECK_68K=1
```

The [near linker](../../tools/otmatch/link_mac_code.py) verifies the
assembled objects against the same procedure boundaries used for C.
The emulator checks cover 12,062 Main inputs and 10,724 Animator inputs
per implementation, including the linked release segments and the
C models. The separate callback tests exercise the preserved processor
state. These are targeted tests. A full Macintosh gameplay session is
outside their scope.
