# Rebuilding the Macintosh CODE resources

[link_mac_code.py](../../tools/otmatch/link_mac_code.py) links the [MPW C game object](mac-mpw-2026-12-14.md) against the recovered Mac memory layout. It also accepts [Apple's runtime and Toolbox libraries](../../tools/otmatch/check_mac_runtime.py). The output is a set of resource payloads and a map of the unfilled ranges. The [application build](mac-build.md) supplies the full initialized A5 image and independently linked controls. With all inputs, every program resource matches the CD.

## Run the linker

From the repository root, set `$object` to the `helpers.o` in the directory printed by the MPW build. Set `$palette` to `runtime/application_data.o` and `$tables` to `pixel_tables.o` from the same build. Set `$entries` to the assembled `entries/callbacks.o` and `$routines` to the `routines` directory of the same build. Set `$libraries` to the local folder containing `Runtime323.o` and `Interface323.o`. Choose a fresh output directory.

```powershell
python -B tools/otmatch/link_mac_code.py --object $object --data-object $palette --runtime-dir $libraries `
    --table-object $tables --callbacks-object $entries --routines-dir $routines --output-dir a/mac-link --self-test
```

Omit `--runtime-dir` to exclude the libraries. Omit `--routines-dir` to exclude the nine string and graphics procedures. In that case `--table-object` can also be omitted. Omit `--callbacks-object` to leave the three system entries open. Omit `--data-object` to leave ReducePixels as a local import. Use `--fork` to specify a separately preserved Mac application resource fork for verification. The linker finishes generating the resources before opening that file. The Python API `link_runs(obj, runtime, data_obj, table_obj, callback_obj, routines)` takes the game object bytes, optional records from `check_mac_runtime.load` and the optional palette, table and callback object bytes. The last argument maps the five routine object filenames to their bytes. It returns a dictionary of complete images by CODE number, the report and a dictionary of fragments by relative filename.

## What is generated

* `CODE-00.bin` contains the A5 header and loader jump table. The application uses 428 slots. Each slot contains the procedure offset minus the four-byte segment header, an instruction to push the segment ID, and the LoadSeg trap. Calls enter two bytes past the start of the slot. The linker assigns the contiguous slot range for each segment, writing its relative offset and count in the segment header.
* `CODE-NN.bin` contains a complete linked segment, including its four-byte header. NN is the decimal CODE resource number. For example, `CODE-19.bin` is River.
* For an incomplete segment, `fragments/CODE-NN-XXXX.bin` contains a contiguous linked range starting at hexadecimal offset XXXX. The first range starts at zero and always includes the header. A segment with no compiled routines has just that four-byte range. Missing code contributes no bytes.
* `link.json` records each function's offset, size and digest, plus each run and each gap. End offsets are exclusive. `body_bytes` excludes the segment header and separates into `game_bytes`, `table_bytes` and `library_bytes`. The report lists missing implementations reached from the game object in `missing_bodies`. The separate `jump_table.reserved` list includes every unresolved loader target, even if no compiled game routine refers to it. These lists overlap. Local calls may also name routines without any loader entry.

The linker uses the segment sizes, slot order and symbol addresses recovered from the [CD entry inventory](mac-static-spans-2026-12-14.md). Main begins with the runtime entry instead of the lowest procedure address. Some SDK labels run in descending order. The export list names known game routines and reserves explicit addresses for the other entries. The linked library symbols independently check their assigned slots. A complete jump table alone establishes the loader layout. It can point at routines still awaiting recovery.

## Pixel lookup tables

[The C declarations](../../src/otmac/pixel_tables.c) compile to six MPW
data modules. The first two definitions live in
[unpack_tables.h](../../src/otmac/unpack_tables.h), which is also included
in the [separate decoder comparison](mac-main-c.md#where-the-tables-live).
The [table loader](../../tools/otmatch/mac_pixel_tables.py)
places their complete contents in Main and Animator. These are local
constants addressed relative to the program counter. They take no A5
space. Their locations follow from the original code, and the linker
emits their bytes directly from the object before reading the CD.

| CODE | Data module | Start (hex) | Bytes | Reference sites (hex) |
| --- | --- | --- | ---: | --- |
| 1 | unpackTables | 1626 | 152 | 15b6, 15c0, 15ca, 15da, 15e0 |
| 1 | indexContinuation | 17ac | 8 | 176e |
| 6 | maskRowOffsets | 2714 | 918 | 1864 |
| 6 | copyRowOffsets | 2ea8 | 918 | 2ac0 |
| 6 | transferEdges | 373e | 34 | 3416, 344a, 3478 |
| 6 | backgroundEdges | 3a16 | 34 | 387e, 38b2 |

The first five references select the field mask, group size in bytes,
number of samples, byte offsets and right shifts. ExpandPaletteIndices has its
own copy of the masks. The two Animator row tables select the suffix
of 460 operations for widths 1 through 459. Width 460 has no entry.
Each edge table supplies 17 masks with zero to sixteen high bits set.
The loads at 344a and 38b2 start at the second word.

The object is 2,300 bytes with SHA-256
`46843056fe54c84b339245f6749b9e288fe599a00db32b8f7b03e8d22f4c3b64`.
The linker checks all 13 address loads, including their destination
registers. Its negative tests change each displacement and each table
separately, omit the object identity and alter the object. The
[Main](mac-main-c.md) and [Animator](mac-animator-transfers.md) checks
independently calculate the values. The 2,064 data bytes appear as
`pixel_table_bytes` in the build report. The four transfer-mode offsets within
[TransferBits](../../src/otmac/transfer.a) come from differences between
local labels. They belong to the procedure and are counted once.

The [assembled routines](../../tools/otmatch/mac_routines.py) name each
table with an import. For a reference to a field, the object contains
the offset of that field. The linker adds the difference between the
array address and the address of the displacement word. It checks the
source procedure, load instruction, destination register and field
against the independent layout. The procedure must end exactly where
its own table begins. Both local background fills share one stack
frame, so the linker verifies the two calls, all three intervals and
the alternate fill entry within one procedure.

## Resolving the objects

The Display object has one code module and one data module. The linker
checks the object digest and the single A5 relocation against the
palette address. Both callers must still land at 4640. Three extra
negative tests remove the object identity, alter the object and
damage the second pixel fetch on the reference side.

MPW C records a reference and the target's dictionary name at each relocatable operand. For a same-segment call the linker writes the signed difference from the operand address to the target. For a call across resources it selects A5-relative JSR and the callee's jump-table slot. A callback address uses that same slot even when the caller and target share a segment. For a global the displacement is the A5 address plus the field offset already in the object.

When the palette unit and runtime are available, the linker derives each
A5 address from the compiled sizes in [recovered storage order](mac-runtime.md#reconstructing-code-23).
Partial builds without the full set use the recorded displacements.

The verifier counts unresolved references in the input objects and
compares unfilled loader slots with the CD jump table. It requires the
header, functions, tables, libraries and gaps to partition each resource
exactly once. The build driver uses the verified in-memory map and checks
that the saved map still agrees at packaging. The full link rejects 92
deliberate changes, including removed imports, altered reference counts,
an omitted reserved slot, incorrect byte totals, overlapping ranges,
a missing or damaged callback object and changes to each CD entry.

Only those references change the compiler's code. Missing symbols, invalid relocation forms, out-of-range words and overlapping placements fail the link. The verifier compares every generated range with the CD and checks complete procedures against the independently decoded extents. The negative tests include a mutated compiler instruction carried through the linker, changes to the table, complete and partial images, and invalid relocation records. Whole-file input hashes remain separate checks.

The grow-zone hook in MECCStartUp is the only recovered callback that the compiler loads into A1. The linker requires that form at offset 0152 of the procedure and checks the named target ReleaseReserve. The other callbacks pass a stack argument or load A0. Two negative tests swap the register at the grow-zone site and attempt an A1 load at a different callback.

The 697 MPW C functions supply 164,626 bytes. The 12 [assembly
entries](mac-assembly-review.md) supply 7,418 bytes. The full game has
1,056 local calls, 2,087 cross-segment calls, 272 callback addresses,
4,549 global data references and 13 table references. The libraries
add 6,078 bytes in Main, 20 in SANELIB and 428 in %A5Init. Including
the jump table, segment headers and 2,064 bytes of pixel tables, the
link accounts for 184,166 bytes before the remaining initializer data
and controls are included.

| CODE | Name | Resource bytes including header |
|---:|---|---:|
| 1 | Main | 23,172 |
| 2 | About | 3,202 |
| 3 | Init | 6,430 |
| 4 | Main2 | 20,422 |
| 5 | Attract | 1,752 |
| 6 | Animator | 14,912 |
| 7 | Main3 | 9,340 |
| 8 | Buy | 3,400 |
| 9 | Config | 4,628 |
| 10 | Display | 18,120 |
| 11 | Ending | 5,752 |
| 12 | Export | 816 |
| 13 | Game | 652 |
| 14 | Hunt | 11,054 |
| 15 | Message | 12,314 |
| 16 | Management | 6,476 |
| 17 | Model | 18,158 |
| 18 | Raft | 7,436 |
| 19 | River | 5,660 |
| 20 | Startup | 3,664 |
| 21 | UnPack | 2,910 |
| 22 | SANELIB | 24 |

The 3,440-byte CODE 0 and these 22 resources total 183,734 bytes. All
428 loader slots and all calls have implementations. The remaining
432-byte fragment begins CODE 23. The [application build](mac-build.md)
uses its fully linked 3,360-byte version, then adds 4,844 bytes of
controls and the six-byte list definition. This gives 191,944 bytes
in 28 resources, all compared with the CD. The resource writer checks
the complete 499,083-byte application separately.
