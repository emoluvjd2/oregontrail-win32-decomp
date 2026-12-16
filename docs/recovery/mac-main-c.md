# Main string and unpacking comparison

The [experimental C routines](../../src/otmac/experimental/main_helpers.c) model five Pascal-callable helpers in the Macintosh Main segment. MPW C 3.2.4 produces different instructions from the disc for all five. This optional behavioral check contributes **zero bytes** to application matching.

The application uses [strings.a](../../src/otmac/strings.a) and
[unpack.a](../../src/otmac/unpack.a). MPW Asm generates all 562
executable bytes. MPW C supplies the separate 160 bytes of tables.
The [assembly review](mac-assembly-review.md) describes the compiler
constraints and why the C versions remain available for comparison.

### Evidence from a second MECC program

The On-line User’s Guide on the same HFS volume contains the same two
Pascal string operations. Its 1993 version has a 30-byte copy at Main
offset `199a` followed at `19b8` by the 142-byte edit. The copy is
identical to the game. Exactly two bits change in the edit. They add A4
to the saved and restored registers. The older routine uses A4 without
preserving it. The guide's calling append routine restores A4 immediately
after its call. Its other bytes agree with the game's append operation
apart from the call displacement. This supports reuse and maintenance
of the pair without identifying a specific source language.

## Run the checker

The [checker](../../tools/otmatch/check_mac_main_c.py) needs Python with Capstone and Unicorn, the original Macintosh resource fork and either the [offline MPW kit](mac-build.md) or a previously built experimental object. The comparison object contains all five procedures and both local lookup tables. It needs no runtime libraries.

Run the Make target from the repository root with the same kit and resource fork as the [Mac build](mac-build.md).

```powershell
mingw32-make -f src/MAKEFILE mac-main-c MPW_KIT=a/mpw-kit
```

For a direct invocation, pass `--fork` to select the resource fork or `--output-dir` to choose the parent directory for the results.

```powershell
python -B tools/otmatch/check_mac_main_c.py --kit a/mpw-kit --self-test
```

Each invocation prints a fresh directory under `a/release/mac-main-c` by default. To repeat the check using a previous object, set `$run` to the printed path.

```powershell
python -B tools/otmatch/check_mac_main_c.py --object "$run/main_helpers.o" --self-test
```

The checker validates the resource fork, the five reference spans, the original call sites or jump slots, the experimental source and the compiled object. It checks the two trailing tables against values computed from bit widths one through seven. The isolated compiler warns about the unused final parameter in UnpackRuns. The original entry removes it from the stack and never reads it.

Pass `--linked-code "$run/code/CODE-01.bin"` to run all 12,062 cases
against the complete rebuilt Main segment as well. The application
build runs this automatically with `MAC_CHECK_68K=1` and the full kit.
Each of the three machines has its own memory and result fingerprints.

The optional `--matching-object` argument adds an independent object alongside the experimental C and the disc. It requires five self-contained MPW modules in the Main segment, each with its original uppercase name and complete local tables. The checker rejects unresolved references, missing bodies and mismatched bytes. All five extra modules must pass the same synthetic calls. This mode checks an independently supplied unit and never adds it to a product.

## Where the tables live

[The table definitions](../../src/otmac/unpack_tables.h) are shared by
the production lookup-table unit and the separate test program. Each is
compiled independently. The comparison object contains exactly the same
160 data bytes as the production unit. Neither check takes the values
from the disc. The comparison also computes the expected values from
each sample width.

UnpackFields reads five members in order. They give the field mask, bytes
and fields in a group, then the input offset and shift for each field.
MPW C emits one address reference per member at offsets 0, 8, 24, 40 and
96 within the table. ExpandPaletteIndices uses a separate continuation
table. The comparison linker resolves the six address references relative
to the program counter, with each table immediately after its procedure.
The original uses A1 and A2 for the last two table addresses. This C
build uses A0 for all six.

The [optional Apple Link check](mac-build.md#checking-the-objects-with-apple-link)
uses the production constants and the test program's five procedures.
Apple Lib removes only the two initialized globals from the experimental
object, preserving all instructions and symbolic references. Apple Link
chooses the PC-relative addressing modes for local data. Its two separate
test resources agree with the comparison linker over 368 and 104 bytes
respectively. These sizes include their tables. They verify the test
layout independently of game matching.

## Testing the image decoder

With the game kit, `MPW_LIBS` and `MAC_CHECK_68K=1`, the [Mac build](mac-build.md)
also runs [the caller comparison](../../tools/otmatch/check_mac_unpack_image.py).
It links all of CODE 21, including UnpackImage, ExpandSigned, ApplyDeltas
and UnpackBlocks. The experimental Main object supplies UnpackFields,
UnpackRuns and ExpandPaletteIndices. The SDK supplies three arithmetic
procedures.
The reference emulator independently uses the original CODE 21 and Main.
Both machines intercept six loader slots and execute the corresponding
routines. No original application instructions run in the compiled machine.

The tests encode 1,730 images in memory and independently calculate
the destination pixels. They cover signed changes to the prior palette
index, unsigned continuation fields that start a new index at each pixel,
packed indices, literal and repeated groups, whole-row copies and palette
reuse. For example, a group code of seven selects UnpackBlocks, which
reads the group length from the stream. Codes one through six pass
a fixed width to UnpackRuns.

Each emulator made 9,070 Main calls, including 1,270 to UnpackRuns,
1,180 to UnpackFields and 560 to ExpandPaletteIndices. All cases agreed on the
call sequence, pixels and next even input address. The test checks stack
balance, saved state and guards. Two negative controls change an expected
pixel and the end of the input. The test uses no game artwork. These results add no byte-match credit.

Forty of the images explicitly enable color swapping. UnpackImage copies
literal pixels first and then changes their source bytes. For solid rows
and palette entries it changes the output colors without modifying the
source. When the replacement for index 2 is index 1, the second test
also applies the replacement for index 1. Hunt associates those slots
with ground and sky. Its recovered setup leaves swapping off, so these
tests do not establish that the branch runs during play.

To repeat with existing objects, set `$run` to the completed test build
directory and `$libraries` to the MPW library directory.

```powershell
$obj = (Get-Item "$run/mpw-*/helpers.o").FullName
python -B tools/otmatch/check_mac_unpack_image.py --object $obj --runtime-dir $libraries `
    --main-object "$run/unpack/main_helpers.o" --self-test
```

### Color frames from the HFS volume

With `MAC_CD` and `MAC_CHECK_68K=1`, a kit build with `MPW_LIBS` also
checks the original compressed data in the four graphics files. To
repeat with the objects above, append `--cd-image a/input/OTCD.chd`
to the checker command. The [disc reader](mac-build.md#reading-the-macintosh-partition)
verifies all four resource forks. The checker does not save pixels.

| File | Resource type | Color records |
| --- | --- | ---: |
| Graphics 1 | Imag | 393 |
| Graphics 2 | Imag | 307 |
| Graphics 3 | Ima4 | 637 |
| Graphics 4 | Ima4 | 63 |

The resource starts with a big-endian count. Each record starts with
its own longword length. The next record follows that length exactly,
so 347 color records start at odd offsets. The test retains that
alignment in both machines. Each color record contains a 50-byte PixMap.
A zero pmTable adds a ColorTable immediately after the PixMap. Only
frame zero of Imag 19000 and 19010 in Graphics 2 has that extra table.

UnpackImage reads its own little-endian dimensions from the compressed
stream. In 92 records the encoded row dimensions differ from the PixMap
layout but give the same number of decoded bytes. The return pointer
advances by the number of bytes consumed rounded up to an even length.
An image starting at an odd address therefore returns an odd address.

Both machines use the original 11,000-byte scratch buffer sizes. The
destination starts with different contents on each machine, so leaving
a pixel untouched on both sides fails the check. The 1,400 runs matched
all 36,756,316 decoded bytes, the caller's return position, the saved
state and the helper call sequence. The calls included 113,887 to
UnpackFields, 113,226 to ExpandPaletteIndices and 57,705 to UnpackRuns.
The tests start at UnpackImage and stop before display conversion.
The three Main C routines still differ in their instructions.

## Compiler experiments

A separate CopyString experiment compiled 2,180 C cases and 66 Pascal
cases using five versions of each MPW compiler. The trials included
alternative loop directions, lengths, local pointers and optimization
settings. None reproduced all 30 bytes. MPW C 3.2.4 and 3.3.2 with
`-mbg off -opt full` produced a 38-byte forward loop with a decrement
and branch in D0. Both also tested the length and saved and restored A3.
The 28-byte Pascal string assignment copied fixed storage past the logical
end of a short string. These experiments are independent of the 46-byte
C version used for the behavioral comparison.

With MPW C 3.2.4 and `-opt full`, the compiler's `-trees atdump,stdout`
diagnostic assigned A4, A3 and D7 to the source, destination and count
in the 38-byte version before final optimization. The emitted loop uses
A1, A3 and D0. The range diagnostic `-trees atrangewalk,ranges,stdout`
identified the unsigned initial length as 0 through 255. Both diagnostic
builds produced the ordinary object byte for byte. A C return and the
`-bigseg` Pascal return still kept the same three registers in the loop.

For the two local pointers in the 38-byte version, the first allocation
uses A4 and A3. Inspection of the full optimizer in C 3.2.4 shows that
even with all three address temporaries free, the second pass can move
the A4 variable to A1 but cannot move A3. The next instruction after
the extra length test is also the loop target. In a control that moves
the length copy outside the loop, MPW removes the test, but the new
empty-string guard and separate copy bring the total to 44 bytes.
The 12 control procedures passed all 3,072 synthetic string cases.
This explains why these specific forms differ from the CD.

A further test of 364 CopyString definitions under full optimization
produced the same 164 distinct bodies with `#pragma short_arith on`, off
or omitted. The shortest was still 38 bytes. The directive did affect
UnpackFields. With it enabled, the shift of the second input byte used
byte arithmetic. For the synthetic input 00 01 00, three bits per field
and final index two, the disc and default arithmetic returned 0, 0, 4.
The short arithmetic build returned 0, 0, 0. The option is unsuitable
for this C expression.

A separate trial used Symantec C for MPW 6.0.1 from E.T.O. 13. The
934 compiled CopyString procedures produced 153 distinct bodies. The
114 EditString procedures produced 63. The shortest bodies were 52 and
262 bytes respectively, compared with 30 and 142 on the disc. None used
the disc's decrement-and-branch instruction or matched its procedure.
These are compiler comparisons only. The separate THINK C 6.0.1 IDE
translator requires THINK Project Manager. The supplied ToolServer guest
has no documented way to host that application. The separate IDE controls
for frame creation and optimization remain untested.

A comparison of 40 calls to string and block operations supplied by
the language or library also ruled out those forms. MPW Pascal 3.0,
3.1, 3.2, 3.2.1 and 3.3.1 call the runtime for MoveLeft, MoveRight,
Copy and paired Delete and Insert operations. MPW C 3.0, 3.1, 3.2,
3.2.4 and 3.3.2 call a library routine for PLstrcpy, memcpy and
memmove. The PLstrcpy wrapper is 34 bytes in the first two C releases
and 26 bytes in the other three. Neither original procedure calls
another routine.

A search of 401 nonempty MPW SDK objects found 3,106 contiguous modules
with the size of one of the five Main routines, including its tables.
All differed outside the recorded relocation fields. None of the 2,157
secondary entries had a relevant name. For example, the ten MacApp
libraries implement COPYSTR255 with BlockMove in 38 or 52 bytes. The
six Pascal libraries implement PLSTRCPY in 38 bytes and return a pointer.
This check cannot exclude other SDK releases or unnamed internal routines.

### Pascal string argument layout

The three EditString callers at Main 0bca, 0cd4 and 0d08 push the
position and deletion length with byte moves to the stack. The 68000
adjusts the stack pointer by a word. EditString reads the significant
bytes at 0e(A6) and 0c(A6), leaving the other byte of each word unused.
The comparison varies those two unused bytes across all 256 values in
the 4,735 edit cases. All output fingerprints agree with the previous
zero-padded run.

Tests with MPW Pascal 3.0, 3.1, 3.2, 3.2.1 and 3.3.1 produced 1,200
copy routines and 480 edits with ordinary Byte or CHAR parameters.
The shortest were 44 and 230 bytes, compared with 30 and 142 on disc.
The scalar Pascal forms read a full word. With zero padding, deleting
one character requests 256. A one-byte packed array passed by value
reads the same byte as the CD. The 60 such trials produced 32 distinct
routines. Each passed the 4,735 edit cases, but the shortest took 246
bytes. These tests distinguish calling conventions without identifying
the original implementation language.

### Shared buffers and row boundaries

Separate 68000 probes compared the two implementations with strings
sharing the same buffer. In a self-append the length grows before the
replacement length is read again. Both implementations preserve the
existing bytes following the old string. No ordinary game call has
been identified that uses this pair of arguments.

Memory traces of UnpackFields confirmed that the third argument is
the final output **index**. An argument of N generates N + 1 outputs.
For a row of N fields the final two-byte read starts at byte
`floor(N * bits / 8)`. It reads
one byte beyond a partial packed row or two beyond an exactly aligned
one. The tests provide that additional storage. These probes are
separate from the case counts below.

### Signed input offsets

The CD uses the low 16 bits of the input offset as a signed displacement.
The three decoders differ in when they convert it.

* UnpackFields converts once per group. A five-, six- or seven-bit group
  that crosses byte 32,768 still reads all its fields from the positive
  side. The next group reads from the negative side.
* UnpackRuns converts at the packet marker. If the marker is at 32,767,
  its first literal still comes from 32,768. The next packet starts at
  −32,767 for a one-byte literal.
* ExpandPaletteIndices converts for every byte, including a continuation.

Six long-row cases place different synthetic values on each side of the
input pointer. Both sides belong to the same read-only test buffer.
The previous C code failed all six. The current version agrees on
the complete output and the number of input bytes consumed. These cases
establish the indexing behavior. No corresponding game image is known.

## Results and limits

The experimental object contains 752 code bytes and 160 data bytes in a 1,206-byte file. Its SHA-256 is `ab4b14c3a2f71ab605aabb432df7103d17e523665ba19869c5e6580e40d3fd0a`. The disc ranges cover 562 executable bytes and 160 bytes of lookup tables. The [application linker](mac-code-link.md#pixel-lookup-tables) independently builds the 160 bytes of tables from a separate C unit. The application link verifies the five complete procedures, including all six references to the tables. In the table below, offsets are hexadecimal and include the segment header. Procedure sizes exclude the lookup tables.

| Entry | Offset | Disc bytes | C bytes | Cases | Inputs and observed behavior |
| --- | --- | ---: | ---: | ---: | --- |
| CopyString | 0004 | 30 | 46 | 256 | Pascal strings of length 0 through 255, preserving the destination tail |
| EditString | 0022 | 142 | 258 | 4,735 | Insert, replace, grow, shrink and delete. A null replacement and an empty string take different paths |
| UnpackFields | 158e | 152 | 216 | 500 | Little-endian packed fields. The third argument is the inclusive last output index |
| UnpackRuns | 16be | 134 | 136 | 6,073 | All 256 markers at group widths 1 through 6 and 8, literal-only width 0 and mixed packets. The last packet is always completed |
| ExpandPaletteIndices | 1744 | 104 | 96 | 498 | Continuation chains and byte wraparound. The first pixel is written even for zero count |

Separate M68000 emulators execute the disc and compiled routines on identical synthetic inputs. A Python calculation supplies the expected bytes and consumed-input counts. The checker verifies stack balance, saved registers, return words, unchanged tails and guard regions. The input and palette regions are read-only. All 12,062 cases passed. The twenty negative controls include changes to the executable spans, both tables, the six address addends, source, object, expected output and returned count. The checker also rejects the experimental C object when presented as an exact unit.

Results consist of the experimental object, `results.json` and SHA-256 fingerprints of synthetic outputs for each implementation. No disc code or media is written to the results. The standard suite covers bounded inputs and ample destination space. It does not establish behavior for malformed streams, arbitrary buffer overlaps or a complete game session.
