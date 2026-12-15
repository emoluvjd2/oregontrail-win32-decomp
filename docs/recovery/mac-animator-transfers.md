# Macintosh Animator transfers

CODE 6 still has an **8,682-byte gap** between `CopyPixels` and `LoadAnimatorSegment`. Four entry points are called by the [recovered C](../../src/otmac/helpers.c). The last range contains two additional local routines. All offsets below are hexadecimal within CODE 6, with exclusive ends. The names describe the operations and calling convention.

| Range | Bytes | Entry | Direct calls from C |
|---|---:|---|---:|
| `184e–2aaa` | 4,700 | MaskRows | 1 |
| `2aaa–323e` | 1,940 | CopyRows | 1 |
| `323e–3760` | 1,314 | TransferBits | 15 |
| `3760–3a38` | 728 | ClearBackground | 1 |

## Row operations

The two callers intersect the destination rectangle with the image bounds and clip. The fast path handles eight-bit indexed images. A source origin other than zero also sends CopyPixels to TransferBits. The [Windows animation code](../../src/otwin16/anirows.cpp) likewise separates clipping from pixel work, but Windows uses a bottom-up DIB with a different row layout.

Both Mac row routines use 80 bytes of setup. A width of zero returns immediately. A positive width selects a signed word at index `width - 1`. The routine adds it to the address of the first pixel operation and jumps to that point in a straight run of 460 identical operations. It repeats that suffix for each row, advancing the original row pointers by the two supplied strides.

* MaskRows starts at `189e` in the pixel sequence. It reads an index, leaves the destination intact for zero and otherwise writes the index. The destination advances for either result. Each operation takes eight bytes.
* CopyRows starts at `2afa` in its sequence. A two-byte instruction copies one index while advancing both pointers.

For width `w` from 1 through 459, every table word equals `(460 - w) * bytesPerOperation`. The two tables start at `2714` and `2ea8`, respectively. Each has **459 words**. The C callers compare against 460 at `1676` and `1764` and accept equality. The next word in each case is already the following procedure's frame instruction. There is no final zero offset. This is a static boundary observation. Whether a frame ever reaches that width during play is unknown.

## Transfer modes

TransferBits gets the current QuickDraw port through A5. It clips to a bounding rectangle, scales horizontal positions by the destination pixel depth, then calculates masks for the first and last 32-bit groups. The code handles aligned copies separately and has specialized cases for one through five groups. The five-group path uses a single multiple-register load at `36e4`, rotates and combines neighboring groups, and stores the result with a multiple-register write at `3720`.

For the general case the routine takes the low two bits of the mode. The jump at `3516` dispatches via four signed word offsets relative to `3518`.

| Mode | QuickDraw name | Destination operation | Target |
|---:|---|---|---|
| 0 | srcCopy | Replace selected bits | `35bc` |
| 1 | srcOr | Set bits where the source is one | `3520` |
| 2 | srcXor | Toggle bits where the source is one | `3554` |
| 3 | srcBic | Clear bits where the source is one | `3586` |

TransferBits and the background routines both use a table of 17 words, at `373e` and `3a16` respectively. Word `n` has its high `n` bits set and all lower bits clear.

## The background entry

The call from DrawSprites at `101a` selects zero at `3760` and branches around the instruction at `3764`, which selects one. Both paths share the frame at `3766`. The second entry has no identified direct caller. The common code reads the current port's clipping rectangle and pixel depth before selecting the zero-fill routine at `38e2` or one-fill routine at `397e`. Each has special paths for the narrowest rectangles, a computed jump into 22 repeated writes and a counted loop for wider rows. These internal jumps are why the static inventory reports six unresolved addresses across four outer ranges.

## Evidence for source language

The Pascal stack cleanup agrees with the surrounding MPW C declarations. The clustered transfer routines look like hand-written or macro-expanded 68000 assembly. In particular, both row routines preserve D3 through D7 and A2 through A4 even though their bodies leave D3, D6 and D7 unused. They restore those registers by popping from the stack. None of the 445 verified MPW C functions in this comparison has that restore immediately followed by the same frame teardown. Computed entries into hundreds of repeated operations, the use of register groups for packed pixels and the two entries sharing one frame reinforce that interpretation. The evidence does not identify a specific assembler or original author.

Ten signatures from the setup, dispatch, repeated operations, tables and packed-pixel paths had no exact hits in the readable data and resource forks of the local MPW 3.0/3.1 and E.T.O. 13 images. That search included 1,593 and 13,653 forks respectively. Five E.T.O. forks could not be read, including the MPW release notes. This comparison cannot rule out code from another SDK or an earlier library revision.

## Recheck

Use the same Python and Capstone 5.0.7 environment as the [entry inventory](mac-static-spans-2026-12-14.md). From the repository root run

```powershell
python -B tools/otmatch/check_mac_transfers.py --self-test
```

The [static checker](../../tools/otmatch/check_mac_transfers.py) checks the six open entries, neighboring function boundaries, decoded operations, table calculations and 16 deliberately altered locations. The [MPW game checker](../../tools/otmatch/check_mac_mpw_game.py) separately verifies the full four range digests and individual call sites. REA compared both calculated row tables and both calculated edge-mask tables with the four CD slices and found no changes. Its Windows provider did not decode the raw 68K segment. Capstone supplied the instruction decoding. These checks emit no game bytes and give no build credit. The original routines have not been exercised in a running Mac application.
