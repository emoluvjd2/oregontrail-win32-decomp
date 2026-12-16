# Experimental Animator comparison

The [linked Animator resource](mac-animator-transfers.md) matches all
14,912 bytes of CODE 6. Its transfer region contains four MPW Asm
procedures and four MPW C tables. The [experimental C source](../../src/otmac/experimental/animator_transfers.c)
implements the same operations with ordinary loops. It produces different
machine code and stays outside the application. The comparisons below
measure behavior and add **zero bytes** to the match count.

## Run the comparison

From the repository root, use the [Mac build kit](mac-build.md), the
MPW 3.2.3 runtime and interface libraries, Python with Capstone and
Unicorn, and the original Macintosh resource fork. The first command
builds the Mac sources and includes the linked Animator resource in
the comparison when MPW Asm is present. The second runs just the
experimental C comparison against the disc.

```powershell
mingw32-make -f src/MAKEFILE TARGET=mac MPW_KIT=a/mpw-kit MPW_LIBS=a/mpw-libs MAC_CHECK_68K=1
mingw32-make -f src/MAKEFILE mac-animator-c MPW_KIT=a/mpw-kit MPW_LIBS=a/mpw-libs
```

Both use the game profile of MPW C 3.2.4. The isolated guest verifies
the kit and source digest. The checker requires the expected object
size and digest. Set `MAC_FORK` to override the resource fork location
and `OUT` to change the parent output directory.

To repeat all three comparisons without recompiling, set `$run` to
the Mac build directory containing `code` and `comparisons`. Pass the
linked segment and saved objects to the
[standalone checker](../../tools/otmatch/check_mac_animator_c.py).

```powershell
$model = (Get-Item "$run/comparisons/animator-*/animator_transfers.o").DirectoryName
python -B tools/otmatch/check_mac_animator_c.py `
    --object "$model/animator_transfers.o" --row-object "$model/row_operations.o" `
    --linked-code "$run/code/CODE-06.bin" --runtime-dir a/mpw-libs --self-test
```

Use `--kit a/mpw-kit` in place of both object arguments for a fresh
compile. The standalone checker creates a new directory under
`a/release/mac-animator-c` by default. It saves the compiled objects,
a JSON summary and separate inventories of pixel buffer digests.
The C emulator resolves the compiled object and SDK multiply helper
independently. With `--linked-code`, the checker first requires the
entire rebuilt resource to match the CD. It then loads those linked
bytes into a third emulator and records the resource digest in
`results.json` as `linked_sha256`.

## What was tested

The standalone C compiles into 13 procedures containing 1,778 bytes
of code in a 2,410-byte object. Its SHA-256 is
`0af6cd27c35bb0e92b0354a857ec14d4825dd15e36b9baee96d4d411130ffa55`.
The original, linked and experimental implementations produced identical
output inventories for all 10,724 calls per emulator.

| Entry | Cases | Coverage |
| --- | ---: | --- |
| MaskRows | 655 | Transparent palette index zero, widths 0–459, zero height and signed strides |
| CopyRows | 655 | The same row shapes, copying every index |
| TransferBits | 7,742 | Four transfer modes, 1/2/4/8/16/32-bit pixels, shifts, clipping and overlapping rows |
| ClearBackground | 836 | Mono and color ports, partial edges, narrow and wide rectangles |
| FillBackground | 836 | The alternate entry at +3764 with the same rectangle cases |

The checker compares the complete destination buffer for each call.
It also checks its guard bytes, the source buffer, saved registers
and Pascal argument cleanup. The base row tests include an independent
expected pixel calculation. With both C objects, `--self-test` rejects
24 changes. These include 18 altered disc locations, a truncated source,
a truncated object and four modified pixel operations.

### Sprite comparisons

Both [Win16](../../src/otwin16/rafting.cpp) and
[Win32](../../src/otwin32/river/river_choice_loss_summary_20260605.cpp)
define the same five rafting sheet layouts. The tests create 28 synthetic
frames in those layouts and use a four-byte-aligned, bottom-up Windows
scanline to calculate the expected result. The Mac inputs use top-down
rows. The test exchanges indices 0 and 23 to preserve transparency across
formats. This conversion belongs only to the test. All combinations of
two directions, three crops and two transfer routines agree.

The one-bit path follows DrawSprites. First srcBic clears the destination
under the mask. Then srcXor draws the sprite. Each masked pair uses the
first pass's actual destination for the next pass. The test independently
computes every selected bit. The 1,104 pairs cover unequal word-aligned
strides and clipping on all sides. A 460-pixel case here runs only through
TransferBits. The indexed row routines still stop at width 459.

### Clipping before row dispatch

The [caller comparison](../../tools/otmatch/check_mac_sprite_clipping.py)
tests the recovered MaskPixels and CopyPixels together with the C models.
A kit build with the runtime libraries and `MAC_CHECK_68K=1` runs it
automatically. To repeat it, set `$run` to the Mac build directory and
`$libraries` to the MPW library folder.

```powershell
$game = (Get-Item "$run/mpw-*/helpers.o").FullName
$model = (Get-Item "$run/comparisons/animator-*/animator_transfers.o").FullName
python -B tools/otmatch/check_mac_sprite_clipping.py --object $game `
    --animator-object $model --runtime-dir $libraries
```

At their original addresses the two complete callers match 598 bytes.
For these tests five local calls point to the experimental procedures.
Both emulators use the SDK multiply routine and simulate SectRect. The
test checks the six CopyMask arguments without simulating QuickDraw's
drawing. The 426 paired cases cover clipping on all sides, empty
intersections, source origins, four transfer modes and four-bit fallbacks.

In 18 cases the *clipped* width is 460 and the indexed path accepts it.
For example, clipping one pixel from a 461-pixel rectangle selects that
path. The emulator stops before the call, after checking the arguments.
It never uses a missing dispatch entry. The other 408 cases reach 140
CopyRows calls, 70 MaskRows calls, 187 TransferBits calls and 11 CopyMask
calls. Both machines agree on the calls and output buffers. An independent
pixel calculation covers the positive-width eight-bit draws.

A nonzero source origin selects TransferBits for CopyPixels. On the
indexed path CopyPixels copies pixels regardless of transfer mode.
MaskPixels uses the clipping offset relative to the image base even
with a nonzero source rectangle origin. These synthetic combinations
do not establish which inputs the game supplies.

### Edge cases in the original renderer

The two indexed row routines stop when the 16-bit height reaches zero.
The previous C loops used a signed comparison and skipped heights with
the high bit set. The tests use a single source pixel with a zero stride
and a destination stride of one byte. For heights 32,767, 32,768 and
65,535 both routines write exactly that many destination bytes. The C
code now counts down an unsigned word. These synthetic sizes test the
loop condition. The same three heights are tested with a 16-pixel
monochrome background starting at y = −32,768. Clear and fill also
use the full word after clipping to signed coordinates. The earlier
signed loops skipped the two largest cases. Neither set of extreme
heights has a known use in gameplay.

Rounding the width to groups of 32 bits can also wrap. At eight bits
per pixel, a width of 8,188 pixels gives 2,047 groups. One extra pixel
makes the count zero. After the first masked write, the disc jumps
directly to the row countdown. Two rows change eight consecutive bytes
even when their starting addresses are 8,192 bytes apart. The previous
C model changed four bytes at each row start. Sixteen checks cover
both sides of the boundary for clear and fill at 4, 8, 16 and 32 bits
per pixel. They independently check the full destination and padding.

On a wide PixMap, the CD shifts the source bit position right logically
at `33d0` and the destination position arithmetically at `33e4`.
The background code uses the same signed calculation at `385a`.
At 32 bits per pixel, x = 1,024 places the first source word 4,096
bytes into its row. The same bit position on the destination selects
a word 4,096 bytes *before* its row. The tests start on the second
of two 4,608-byte rows so both addresses remain inside the test image.
The span calculation also rounds up in an unsigned 16-bit word before
dividing by 32. Of 174 tests near this boundary at 8, 16 and 32 bits
per pixel, the previous C version failed 72. The revised C passes all 174.

A second difference appears when a sprite disappears at the left edge.
A separate test ran the CD's DrawSprites with two synthetic sprites, a
simulated SetPort and a stop before the final screen copy. The dirty
rectangle for a departing sprite spanning x = −16 to 0 was clamped to
zero width. ClearBackground left the pixels alone. A second sprite
straddling that edge still reached TransferBits. The CD rejects separated
rectangles before clipping and checks only height afterward. If a
zero-width clip lies strictly inside the destination on a word boundary,
the first 32 bits are still transferred. Mere edge contact does nothing.

In the short aligned copy case each subsequent row uses the normal
stride. The general loop advances both pointers by four extra bytes per
row because it consumed one group while budgeting for zero. The checker
compares 168 transfers with a bit-by-bit calculation, including narrow
positive widths and simple contact. There is no evidence of a particular
gameplay scene producing this result.

The 56 additional background checks cover empty spans and one through
25 groups of pixels. With `--self-test`, the checker records executed
addresses on the disc side. They agree with all 3,102 instructions and
966 jump destinations predicted by the [static transfer graphs](mac-static-spans-2026-12-14.md#pixel-transfers-and-embedded-tables).
This includes a direct test of the alternate fill entry. Instruction
coverage alone does not show that every branch outcome is possible.

## Matching the straight-line pixel operations

The [row experiment](../../src/otmac/experimental/row_operations.c)
uses the same MPW C 3.2.4 compiler. A kit run automatically compiles it.
To repeat the comparison with existing objects supply `--row-object`
as above. Omitting that input on an object-only run leaves the ordinary
transfer tests available.

These two C procedures perform 460 operations each and return the final
destination pointer. The return keeps the last advance observable even
when the last masked pixel is transparent. With `#pragma opt full`,
MPW C can allocate temporary registers for the cursors and the pixel.
The compiler chooses A3 for the read cursor, A1 for the write cursor
and D0 for the masked index. This setting reproduces those operations.
It does not identify the flags used to build the surrounding procedure.

| Code in Animator | CD range, end excluded | Operations | Identical bytes |
| --- | --- | ---: | ---: |
| Masked pixels | `189e–26fe` | 460 | 3,680 |
| Copied pixels | `2afa–2e92` | 460 | 920 |

Both experimental functions have a 14-byte setup and a 16-byte return.
The checker compares every operation between them and every suffix
for the 459 valid widths in each CD dispatch table. It also runs each
complete C function on three synthetic inputs and checks the output,
guard regions, preserved state and returned cursor. The CD dispatcher
never receives width 460 in these tests. With both objects, the self-test
also changes the first and last pixel operations in each compiled function.
The four altered objects must fail the instruction comparison independently
of the file digest. This checks the first pixel even though the CD has no
valid table entry for it.

The 4,758-byte object has SHA-256
`76c4af5ad86c7f2bf55a0797b0016af0ca4709704994e62e75d8b045b194b781`.
It stays out of the application. The two CD routines each have 80 bytes
of setup and 22 bytes of row advancement and return that differ from
the separate C procedures. The application uses [rows.a](../../src/otmac/rows.a) for all 4,804
bytes of the two procedures. The separate [C tables](../../src/otmac/pixel_tables.c)
supply both sets of 459 offsets.

## Calling conventions in the four transfers

MaskRows, CopyRows, TransferBits and ClearBackground create frames
and restore eight saved registers by popping the stack. With the same
register masks and frame sizes, the ordinary MPW C 3.2.4 epilogue
uses displacements from A6. The two local background fills also
receive no stack arguments. The caller passes the destination in A3,
the remaining byte stride in the low word of A4, the row count minus
one in D3, the two masks in D5 and D6 and the group count in D7.
The private fills can change registers normally preserved by C calls.

A single four-byte Pascal argument distinguishes several compiler
families. The CD ClearBackground pops its return address into A0, adds
four to the stack pointer and jumps through A0. All five MPW C versions
tested (3.0, 3.1, 3.2, 3.2.4 and 3.3.2) and five MPW Pascal versions
(3.0, 3.1, 3.2, 3.2.1 and 3.3.1) move the return address over the
argument and use RTS. Symantec C for MPW 6.0.1 does emit the CD's
return sequence for four, sixteen and twenty-two argument bytes.
Two counted loops using Symantec C's default optimization also match
the first eight and last fourteen bytes of MaskRows and CopyRows,
including all eight saved registers. The 108-byte and 110-byte
procedures passed 974 row comparisons. Their loop bodies differ from
the original computed jumps and repeated operations. The frame and
return sequences alone therefore cannot identify the source language.

## Limits of the evidence

The C conversion uses ordinary loops. The disc dispatches into repeated pixel operations and restores a fixed register group from the stack. Separate trials of 460-case C switches with MPW 3.0, 3.1 and 3.2.4 generated their lookup tables before the operations. The original tables follow the return and contain 459 words. Even the 3.2.4 `-bigseg` trial that reproduced both row routine sizes differed in 1,922 of 1,940 CopyRows bytes and 4,664 of 4,700 MaskRows bytes.

With default options, Symantec C for MPW 6.0.1 emitted 460 offsets
before each row and used 16 bytes per copy and 24 per masked pixel.
The CD uses two and eight respectively. With `-O all`, CopyRows
occupied 6,554 bytes and MaskRows occupied 9,320. The 460 offsets
still preceded the operations, starting at byte 86 in each procedure.
Neither setting reproduced the full row routines.

TransferBits uses a different kind of table. Symantec C's switch
generator compares case values directly for four or fewer cases.
Under the defaults and 13 accepted optimization settings, all 126
four-case controls used comparisons. All 280 controls with five to
nine dense cases used indexed jumps based two bytes before the table.
The [Mac transfer routine](mac-animator-transfers.md#transfer-modes)
bases its four offsets at the table itself. Replaying the compiler's
offset calculation with the CD's four block addresses put every
offset two bytes too high. These results apply to the tested compiler
and source forms. They do not establish the original toolchain.

The C model reproduces the observed results on the tested inputs.
The indexed callers accept width 460, but their dispatch tables end
at 459. The tests stop before dispatch at 460, leaving that behavior
unverified. The alternate fill entry has no identified game caller.
Synthetic buffers under a 68000 emulator do not establish behavior
during a full Macintosh game session.
