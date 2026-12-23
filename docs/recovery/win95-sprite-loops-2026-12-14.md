# Win95 sprite copies in the CD build

Both `AnimationObject` methods match the Win95 CD at their original addresses. The [comparison manifest](../../tools/otmatch/functions.vc40-real-cpp.csv) classifies both as `asm`. All 1,195 function bytes match without masks.

| Method | Win16 symbol in `ANIMATE.CPP` | Win95 address | Matching bytes |
| --- | --- | --- | ---: |
| `ClearOffscreen` | `27:0661` | `0x00410840` | 496/496 |
| `CopyObject` | `27:09ab` | `0x00410a30` | 699/699 |

The Win16 line table assigns separate lines to register saves, pixel copies and restores. The Win95 code saves ESI and EDI a second time around the loops. Both observations support handwritten assembly. The original source spelling remains unknown.

In [animate.cpp](../../src/otwin32/graphics/animate.cpp), C++ handles clipping, strides and addresses. Five `__asm` blocks implement the three reviewed loops for background, forward and mirrored copies. The [Win95 report](../../tools/otmatch/gen_decomp_dev_report.py) compares these methods in full, including the shared `finishRows` exit and the jump back to `mirrorPixel`. Raw byte emission remains prohibited.

## Size and evidence for the assembly

Each range below includes its first address and excludes its last. The two shared restores are counted once.

| Function and role | Source lines | Original address range | Instructions | Bytes |
|---|---|---|---:|---:|
| ClearOffscreen, copy the background | 173–196 | 4109eb–410a12 | 20 | 39 |
| CopyObject, forward transparent copy | 302–330 | 410c75–410ca8 | 24 | 51 |
| CopyObject, shared restore of EDI and ESI | 332–335 | 410ca8–410caa | 2 | 2 |
| CopyObject, reverse transparent copy | 338–347 and 349–368 | 410cb3–410ce9 | 24 | 54 |
| **Total written in inline assembly** | | | **70** | **146** |

The C++ `goto mirrorPixel` emits a separate two-byte jump. The two surrounding methods occupy 1,195 bytes together. C++ handles the clipping and setup. Comments before the blocks explain row direction, register roles, transparency and the shared exit. Comments inside each loop explain how it reaches the next row. The [source note](../../src/otwin32/graphics/animate.cpp#L231) also explains why the repeated saves and restores remain.

### The same three loops in Windows 3.1

The [Win16 implementation](../../src/otwin16/animate.cpp) uses Borland inline assembly for the background and two sprite directions. Borland labels separate instruction blocks within a loop. Each of the 93 instructions starts at a separate source line recorded in the CD's debug table. The original line numbers below refer to `ANIMATE.CPP`. Segment 27 offsets are hexadecimal and the end is excluded.

| Operation | Original lines | Range | Instructions | Bytes |
|---|---|---|---:|---:|
| Copy the background | 275–319 | 0962–09a2 | 32 | 64 |
| Forward transparent copy | 426–460 | 0d0a–0d44 | 28 | 58 |
| Reverse transparent copy | 467–502 | 0d46–0d85 | 29 | 63 |
| Restore ES, DI, SI and DS for both directions | 508–511 | 0d85–0d89 | 4 | 4 |
| **Total written in inline assembly** | | | **93** | **189** |

The two-byte jump at `0d44` belongs to the C++ branch around the mirrored copy. The two complete methods occupy 842 and 999 bytes. Their C++ code handles rectangle clipping, row padding, transparent color selection and the initial location of the pixels. The same file retains the C++ versions for Borland 5 comparison builds.

Borland 3.1 now compiles [ANIMATE.CPP](../../src/otwin16/animate.cpp) directly. All 299 statement records in the ten implementation routines match the CD's source lines and instruction offsets, including the 93 instructions in these three loops and their exits. The [assembly audit](../../tools/otmatch/win16/check_sprite_assembly.py) checks the staged source against the repository file, then verifies the instruction lines and bytes. The separate Borland 5 comparison uses the earlier split sources from Git history.

In the 16-bit loops, DS:SI reads pixels, ES:DI writes them and DX counts columns. The background can span multiple segments. Adding one pixel or skipping the row padding can wrap SI past 65,535. When this happens, the code adds `ahincr` to DS to reach the next 64 KiB. The output buffer and the sprite sheet each fit in a single segment. The sprite loops also check the sign bit after stepping down a row. The comments at the loops explain those tests and how `tc` leaves earlier layers visible.

### Following one row in the debugger

| Loop label | What happens to one pixel | How the next row starts |
| --- | --- | --- |
| `copy_pixel` | AL reads a palette index through ESI. EDI receives it even if the value would be transparent in a sprite. Both pointers advance. | EDI backs up by the number copied, then advances by the padded output stride. ESI skips `rast_add` bytes. The loop includes the row at `last_raster`. |
| `copyPixel` | ESI and EDI advance together. A source value equal to `tc` skips only the store. | Both pointers back up by the number copied. Subtracting the respective strides moves to the next lower row in the bottom-up bitmaps. |
| `mirrorPixel` | EDI advances while ESI steps left. The same transparency test leaves earlier drawing intact. | Adding `count` undoes the leftward movement. Both pointers then subtract their respective strides. If EDI has passed `last_row`, the code jumps to `finishRows`. |

For example, take source indices `[4, 0, 9]`, a destination of `[7, 7, 7]` and `tc = 0`. Forward copying gives `[4, 7, 9]`. Mirroring the same visible columns gives `[9, 7, 4]`. The middle pixel still consumes one column in both directions. The background copy would write all three indices, including zero.

### Why C++ alone has not matched these bytes

The Win95 code saves and restores ESI and EDI both at function scope and again around the pixel loops. The second saves and restores are redundant for the C++ cases tried. VC4 emitted only the outer pair, including when it fully inlined helper functions. One such build produced methods of 412 and 474 bytes against 496 and 699. SDK copy routines differed as well. The Win16 debug table assigns separate source lines to individual saves, pixel operations and restores. These observations support handwritten loops, without proving the authors' choice or ruling out all possible C++ sources.

The earlier C++ experiments also checked 74 local libraries. Those experiments predate the matched build. C++ can express the same pixel operations. The remaining question is which source would make VC4 emit every original instruction.

### Cross-check after completing the Macintosh build

Recompiling the two methods before the source review with VC4 `/O1` reproduced all 496
and 699 bytes in their object sections. A second trial replaced just
the three loops with C++ written using increasing counters, array
indices or decreasing counters. Each form was compiled with `/O1`,
`/O2`, `/O1 /Ob2` and `/O1 /G5`. None of the 24 method comparisons
matched. Each C++ method pushed ESI and EDI once each. The CD contains
two pushes of each in ClearOffscreen and three of each in CopyObject,
including one pair for each direction.

The Borland 3.1 audit of the same build verified all 189 Win16 bytes and
93 source lines, and rejected 20 altered controls. Rechecking the
earlier Borland 5 C++ comparison object gave 894 and 932 bytes against
842 and 999 on the CD. Neither method emitted the inner saves of DS,
SI, DI and ES. The Borland 5 trial uses a different compiler from the
Win16 release. The instruction-level evidence in the original Borland
3.1 line table is stronger.

## Which compiler settings matter

The release compiles [the sprite file](../../src/otwin32/graphics/animate.cpp) with VC4 `/nologo /c /Gd /O2`. The [source review](source-hygiene.md#visual-c-40) removed the per-function optimization and library pragmas. The sprite renderer now also builds without `code_seg`. Naming the pixel depth and plane count in the frame setup and deriving the allocation from the palette size let VC4 emit the 199-byte `DrawAnimationObject` with its default section. The [combined animation source](../decompilation-metrics.md#what-changed-in-the-link) now contains all ten image and sprite methods. The three pixel loops are unchanged. The earlier comparison below started with `/O1` plus local overrides that favored speed. It compared the five COFF code sections and their relocations before linking. The sizes shown are the three relevant methods in bytes.

| Compilation | DrawAnimationObject | ClearOffscreen | CopyObject | All five code sections and their relocations match |
| --- | ---: | ---: | ---: | --- |
| Earlier product settings | 199 | 496 | 699 | Yes |
| Omit `optimize`, keep `/O1` | 179 | 471 | 813 | No |
| Omit `optimize`, use `/O1 /Ot` | 199 | 496 | 699 | Yes |
| Omit `optimize`, use `/O2` | 199 | 496 | 699 | Yes |
| Omit only `code_seg`, keep `/O1` | 201 | 496 | 699 | No |

The two matching flag variants also retain the other object section contents. In the earlier build, omitting only the library requests in `#pragma comment` preserves all five instruction streams but changes the link directives and symbol indices. The object comparison cannot establish the project's original compiler switches or source directives. It also does not replace the separate whole-file check.

## Reading the variable names

The Win16 debug records at `27:0661` and `27:09ab` preserve these names. Their meanings follow from the clipping and addressing calculations. Using the same spellings for Win95 is an inference.

| Name | Meaning here |
|---|---|
| `ani` | Object whose clipped update rectangle supplies the destination coordinates. It can differ from the object being drawn. |
| `dw`, `dh` | Width and height of the visible intersection, in pixels. |
| `dx`, `dy` | Position of the visible area within the update rectangle. |
| `tc` | Transparent palette index. A matching source pixel leaves the destination unchanged. |
| `owidth`, `bwidth`, `bits_width` | Bytes per padded scanline in the output buffer, background and complete sprite sheet respectively. |
| `rast_add` | Background bytes still to skip after copying the visible pixels in a row. |
| `b`, `h` | Base of the sprite sheet and source offset one byte before the first visible column. |
| `col` | Destination byte offset including the row stride. It is more than a column number. |
| `end` | Signed 16-bit destination offset used to form the final row pointer. It can wrap. |

## Pixel behavior

`ClearOffscreen` clips the union of the previous and current frames to the background. It copies bottom-up, leaving row padding untouched. `CopyObject` can draw into another sprite's update rectangle. Pixels matching the low byte of `transparent_color` leave the background visible. Direction 0 copies forward. Direction 1 mirrors the full frame before clipping. Other nonzero directions reverse only the visible columns.

The earlier reconstruction added input checks and widened the row limit. The matched code preserves the CD's handling of invalid inputs. Across nine precondition tests in each image, three returned without changes and six stopped at an unmapped access.

| Test input | Emulator observation |
| --- | --- |
| Null output buffer in either method, or null sprite sheet in `CopyObject` | Returned without changes |
| Null background descriptor in either method, or null update object in `CopyObject` | Invalid read |
| `0 × 0` or `0 × 3` update in `CopyObject` | Changed the first output byte, then read three bytes before the sheet |
| `3 × 0` update in `CopyObject` | Attempted to write four bytes before the buffer |

## Hunt boundary cases

`CopyObject` stores its final row offset in a signed 16-bit `short`. With the 37 × 23 sprite at `(0, 0)` and its previous position at `(219, 128)`, the update needs 256 × 151 = 38,656 bytes. This fits the 50,000-byte Hunt buffer, but the offset 256 × 128 = 32,768 wraps to −32,768. The loop continues past the sheet.

Of 378 constructed cases using `OREGON32.DLL` resources 19200 and 2000, 12 produced the same invalid reads in both images. Unicorn stopped 188 bytes before the sheet going forward and 152 bytes before it going backward. Whether gameplay reaches these positions remains unknown.

## Reproduce

From the repository root with Python `unicorn` installed and `$out` set to the [VC4 build output](../../src/README.MD), run both checks.

```powershell
python -B tools\otmatch\check_hunt.py "$out\products\cd-order"
python -B tools\otmatch\check_sprite_pixels.py "$out\products\cd-order"
```

The [Hunt check](../../tools/otmatch/check_hunt.py) verifies 28 functions, 15,616 linked Win95 bytes, 15 code relocations, 23 sprite fields and 30 call sites. In addition to the cases above, the [pixel check](../../tools/otmatch/check_sprite_pixels.py) runs 6,144 randomized extractions and 6,144 composites per image against an independent calculation. It checks sprite state, output including padding, sheet read order and the calling convention on return.
