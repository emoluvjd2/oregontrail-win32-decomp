# Rebuilding the Macintosh CODE resources

[link_mac_code.py](../../tools/otmatch/link_mac_code.py) links the [MPW C game object](mac-mpw-2026-12-14.md) against the recovered Mac memory layout. It also accepts [Apple's runtime and Toolbox libraries](../../tools/otmatch/check_mac_runtime.py). The output is a set of resource payloads and a map of the unfilled ranges. The [application build](mac-build.md) supplies the full initialized A5 image and independently linked controls. It omits resources with missing routines from the inspectable fork.

## Run the linker

From the repository root, set `$object` to the `helpers.o` in the directory printed by the MPW build. Set `$libraries` to the local folder containing `Runtime323.o` and `Interface323.o`. Choose a fresh output directory.

```powershell
python -B tools/otmatch/link_mac_code.py --object $object --runtime-dir $libraries `
    --output-dir a/mac-link --self-test
```

Omit `--runtime-dir` for the game object alone. Use `--fork` to specify a separately preserved Mac application resource fork for verification. The linker finishes generating the resources before opening that file. The Python API `link_runs(obj, runtime)` takes just the object bytes and optional linked library records from `check_mac_runtime.load`. It returns a dictionary of complete images by CODE number, the report and a dictionary of fragments by relative filename.

## What is generated

* `CODE-00.bin` contains the A5 header and loader jump table. The application uses 428 slots. Each slot contains the procedure offset minus the four-byte segment header, an instruction to push the segment ID, and the LoadSeg trap. Calls enter two bytes past the start of the slot. The linker assigns the contiguous slot range for each segment, writing its relative offset and count in the segment header.
* `CODE-NN.bin` contains a complete linked segment, including its four-byte header. NN is the decimal CODE resource number. For example, `CODE-19.bin` is River.
* For an incomplete segment, `fragments/CODE-NN-XXXX.bin` contains a contiguous linked range starting at hexadecimal offset XXXX. The first range starts at zero and always includes the header. A segment with no compiled routines has just that four-byte range. Missing code contributes no bytes.
* `link.json` records each function's offset, size and digest, plus each run and each gap. End offsets are exclusive. `body_bytes` excludes the segment header and separates into `game_bytes` and `library_bytes`. The report lists missing implementations reached from the game object in `missing_bodies`. The separate `jump_table.reserved` list includes every unresolved loader target, even if no compiled game routine refers to it. These lists overlap. Local calls may also name routines without any loader entry.

The linker uses the segment sizes, slot order and symbol addresses recovered from the [CD entry inventory](mac-static-spans-2026-12-14.md). Main begins with the runtime entry instead of the lowest procedure address. Some SDK labels run in descending order. The export list names known game routines and reserves explicit addresses for the other entries. The linked library symbols independently check their assigned slots. A complete jump table alone establishes the loader layout. It can point at routines still awaiting recovery.

## Resolving the object

MPW C records a reference and the target's dictionary name at each relocatable operand. For a same-segment call the linker writes the signed difference from the operand address to the target. For a call across resources it selects A5-relative JSR and the callee's jump-table slot. A callback address uses that same slot even when the caller and target share a segment. For a global the displacement is the assigned A5 address plus the field offset already in the object.

Only those references change the compiler's code. Missing symbols, invalid relocation forms, out-of-range words and overlapping placements fail the link. The verifier compares every generated range with the CD and checks complete procedures against the independently decoded extents. The negative tests include a mutated compiler instruction carried through the linker, changes to the table, complete and partial images, and invalid relocation records. Whole-file input hashes remain separate checks.

The first run with 426 game functions supplied 92,138 bytes from MPW C. The optional libraries added 6,078 bytes in Main, 20 in SANELIB and 428 in %A5Init. Together with the table and headers, those objects generated 102,196 bytes. Eight ordinary segments were complete in that run.

| CODE | Name | Resource bytes including header |
|---:|---|---:|
| 8 | Buy | 3,400 |
| 12 | Export | 816 |
| 13 | Game | 652 |
| 15 | Message | 12,314 |
| 19 | River | 5,660 |
| 20 | Startup | 3,664 |
| 21 | UnPack | 2,910 |
| 22 | SANELIB | 24 |

The 3,440-byte CODE 0 and those eight resources total 32,880 bytes. Another 69,316 bytes were verified in 72 fragments. REA compared all 81 generated files against their corresponding ranges in the original resources. The two inventories matched in full. The byte counts and address assignments measure this build only. They cannot establish the original authors' identifiers or toolchain.
