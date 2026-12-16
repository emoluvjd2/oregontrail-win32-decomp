# Macintosh Animator transfers

**The complete 14,912-byte Animator resource (CODE 6) matches the CD.**
The link contains a four-byte segment header, 6,226 bytes from 32
[MPW C functions](../../src/otmac/helpers.c), 6,778 bytes from four
MPW Asm procedures and 1,904 bytes from four
[C lookup tables](../../src/otmac/pixel_tables.c). The SHA-256 of
`code/CODE-06.bin` is
`b78dea3d0cbebbfc0a1caf59caf71e56c04247d35f4646ea2d4b92895abddc9f`.

Between `CopyPixels` and `LoadAnimatorSegment`, each assembled
procedure is followed by its own [lookup table](mac-code-link.md#pixel-lookup-tables).
The 8,682 bytes in these ranges include the alternate background
entry and both local fill routines. Offsets are hexadecimal within
CODE 6, with exclusive ends.

| Range | Entry and source | Procedure bytes | C table bytes | Direct calls from C |
|---|---|---:|---:|---:|
| `184e–2aaa` | [MaskRows](../../src/otmac/rows.a) | 3,782 | 918 | 1 |
| `2aaa–323e` | [CopyRows](../../src/otmac/rows.a) | 1,022 | 918 | 1 |
| `323e–3760` | [TransferBits](../../src/otmac/transfer.a) | 1,280 | 34 | 15 |
| `3760–3a38` | [ClearBackground](../../src/otmac/background.a) | 694 | 34 | 1 |

## Row operations

The two callers intersect the destination rectangle with the image bounds and clip. The fast path handles eight-bit indexed images. A source origin other than zero also sends CopyPixels to TransferBits. The [Windows animation code](../../src/otwin16/anirows.cpp) likewise separates clipping from pixel work, but Windows uses a bottom-up DIB with a different row layout.

Both Mac row routines use 80 bytes of setup. A width of zero returns immediately. A positive width selects a signed word at index `width - 1`. The routine adds it to the address of the first pixel operation and jumps to that point in a straight run of 460 identical operations. It repeats that suffix for each row, advancing the original row pointers by the two supplied strides.

* MaskRows starts at `189e` in the pixel sequence. It reads an index, leaves the destination intact for zero and otherwise writes the index. The destination advances for either result. Each operation takes eight bytes.
* CopyRows starts at `2afa` in its sequence. A two-byte instruction copies one index while advancing both pointers.

For width `w` from 1 through 459, every table word equals `(460 - w) * bytesPerOperation`. The two tables start at `2714` and `2ea8`, respectively. Each has **459 words**. The C callers compare against 460 at `1676` and `1764` and accept equality. The next word in each case is already the following procedure's frame instruction. There is no final zero offset. This is a static boundary observation. Whether a frame ever reaches that width during play is unknown.

A [separate MPW C experiment](mac-animator-c.md#matching-the-straight-line-pixel-operations)
matches all 4,600 repeated instruction bytes. Its two standalone
procedures have different calling conventions from the complete row
routines. Nothing from this comparison enters the application linker.

## Transfer modes

TransferBits gets the current QuickDraw port through A5. It clips to a bounding rectangle, scales horizontal positions by the destination pixel depth, then calculates masks for the first and last 32-bit groups. The code handles aligned copies separately and has specialized cases for one through five groups. The five-group path uses a single multiple-register load at `36e4`, rotates and combines neighboring groups, and stores the result with a multiple-register write at `3720`.

For the general case the routine takes the low two bits of the mode. The jump at `3516` dispatches via four signed word offsets relative to `3518`.

| Mode | QuickDraw name | Destination operation | Target (hex) | Offset in bytes | Block bytes |
|---:|---|---|---|---:|---:|
| 0 | srcCopy | Replace selected bits | `35bc` | 164 | 54 |
| 1 | srcOr | Set bits where the source is one | `3520` | 8 | 52 |
| 2 | srcXor | Toggle bits where the source is one | `3554` | 60 | 50 |
| 3 | srcBic | Clear bits where the source is one | `3586` | 110 | 54 |

The [flow checker](../../tools/otmatch/mac_pixel_flow.py) calculates the
four starts before it reads the offsets. Each block first writes a masked
group. A single group finishes the row. Two groups go straight to the
last masked write. Longer rows run a loop between the two edge writes.
Aligning the next group takes five operations, plus two in the loop to
save the rotated input for the following group. Copying an entire group
takes one write. Copying an edge takes four operations to preserve the
bits outside the mask.

The calculation works backwards from the shared row advance. Copy falls
through to it. The other three modes branch past the blocks that follow
them. A forward branch uses two bytes if the distance after a short branch
fits in 127 bytes, otherwise four. These choices give a total of 210
bytes after the eight-byte table, placing the row advance at `35f2`.
The checker verifies the decoded operations and all 15 branches inside
the four blocks, then compares the four predicted offsets to the table.
The report gives their sizes in `mode_blocks` and the common exit address
in `mode_advance`.

The eight bytes at `3518` belong to TransferBits. Its `modes` table
uses four `DC.W` differences between local labels and the table label.
MPW Asm calculates those differences after laying out the branches.
The [linker](../../tools/otmatch/link_mac_code.py) resolves three
PC-relative references to the separately compiled `transferEdges` table.
The right edge uses its second word as the base. This keeps the eight
dispatch bytes inside the procedure and counts the 34 mask bytes once.

TransferBits and the background routines both use a table of 17 words, at `373e` and `3a16` respectively. Word `n` has its high `n` bits set and all lower bits clear.

## The background entry

DrawSprites calls ClearBackground at `101a`. The entry at `3760` selects
zero and branches around FillBackground at `3764`, which selects one.
The latter has no identified direct caller. Both use the frame at
`3766` to clip the rectangle and compute the pixel depth, row addresses
and masks. The calls at `38cc` and `38d2` pass this state in registers
to local subroutines. The only new stack item is the return address.
The [static inventory](mac-static-spans-2026-12-14.md#pixel-transfers-and-embedded-tables)
bounds the two local bodies separately. The assembler and linker
count both within the same 694-byte procedure.

The `PaintRows` macro generates the clear routine at `38e2` and the
fill routine at `397e`. Each has dedicated paths for one through three
32-bit groups. For four through 24 groups the routine jumps into a
sequence of 22 writes starting at `3934` or `39cc`. The byte offset
is twice the difference between 24 and the group count. The last
write is reached only by falling through. Counts of 25 or more use
a loop.

The group count is a 16-bit calculation. Rounding a span above 65,504
bits up to the next group can produce zero. The formula then gives
an offset of 48, reaching the row countdown at `3964` or `39fc`. Both
routines have already written the first long word. This path skips
the remaining writes and the stride adjustment. The [68000 comparison](mac-animator-c.md#edge-cases-in-the-original-renderer)
checks both destinations using two-row images.

## Evidence for source language

The Pascal argument cleanup agrees with the surrounding MPW C
declarations. The four procedures restore D3 through D7 and A2 through
A4 by popping the stack. None of the 695 verified functions in
`helpers.o` uses this sequence immediately before the same frame
teardown. A scan of 1,772 SDK library modules found 12 similar Pascal
returns, so this sequence alone cannot identify the source language.

Three details explain the use of assembly in this reconstruction.

* Both row procedures keep the selected pixel address across rows and
  place the 459 offsets after the return. MPW C reproduced the pixel
  instructions in isolation. The tested C switches put the table
  before those instructions.
* TransferBits reuses one mode address for every row and preloads up
  to five groups in a single instruction. Of 365 source and option
  combinations under MPW C 3.0 through 3.3.2, 116 compiled. All 46
  indexed switches used a base two bytes before the table. Symantec C
  6.0.1 used comparisons for four cases. The CD counts from the table
  itself, putting the first block eight bytes after its start.
* ClearBackground and FillBackground share one frame and pass six
  values to the local routines without additional stack arguments.
  The [calling convention tests](mac-animator-c.md#calling-conventions-in-the-four-transfers)
  also distinguish their return sequence from the tested MPW C and
  Pascal compilers.

These observations support hand-written or macro-expanded 68000
assembly. The exact match establishes the generated bytes. The
original assembler, source spelling and author remain unknown.

A search of every consecutive 13-byte sequence in this region covered 1,593 nonempty forks from the MPW 3.0/3.1 disc and 13,668 from E.T.O. 13. Following the HFS extents overflow records recovered five fragmented data forks, including the MPW Release Notes. One Spotlight database used blocks marked free, so its original contents remain uncertain.

The longest shared instruction sequence was 14 bytes. The final 14 bytes of the two row procedures also occur in an 804-byte C++ member of Symantec's SCstreamsIO.o, at offset 790. The longest overlap anywhere was 44 bytes of the CopyRows offset table. Neither result identifies the source of the routines. Seven demo executables on the supplied CD identify themselves as Director 4.0.4 projectors. No complete routine matched their stored CODE. Three projectors have packed segments, limiting the comparison.

## Recheck

Use the same Python and Capstone 5.0.7 environment as the [entry inventory](mac-static-spans-2026-12-14.md). From the repository root run

```powershell
python -B tools/otmatch/check_mac_transfers.py --self-test
```

The [static checker](../../tools/otmatch/check_mac_transfers.py)
checks the six spans, alternate fill entry, neighboring boundaries,
decoded operations and table calculations. Its self-test rejects 18
altered locations. The [object checks](../../tools/otmatch/mac_routines.py)
validate the assembled modules and their C table references. The
[linker](../../tools/otmatch/link_mac_code.py) compares the complete
resource with the disc. Only the linked bytes contribute to coverage.

For [emulator checks](mac-animator-c.md#run-the-comparison), use the
Mac kit with MPW Asm, the runtime libraries and `MAC_CHECK_68K=1`.
The linked resource, original resource and experimental C
implementation produced identical results for 10,724 synthetic calls
per emulator. A full Macintosh game session has not been tested.
