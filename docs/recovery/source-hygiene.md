# Reading the reconstructed source

A CD match establishes what the build produced. Multiple spellings, source file arrangements and compiler settings can produce that result. The comments in this repository explain the recovered behavior. They were written during reconstruction.

## Which names survived?

* **Windows 3.1** has the best evidence. The Borland records identify 33 application modules, source lines, types and many local names. Even very short names can be authentic. For example, the local `cb` appears in `HUNTING.CPP` at lines 437 and 649. Win16 retains it and explains its use. The records do not say what the letters stood for.
* **Windows 95** preserves resource names in the embedded `OREGON.RC`. Its 27 includes give useful leads, but it contains no pragmas and cannot establish the C++ compiler options. The [176 compiled units](../../tools/otmatch/vc4-exe-product-sources.txt) reflect our reconstruction and link order. Fourteen file names with recovery dates have been replaced with names based on the code. For instance, [init_raft_dialog.cpp](../../src/otwin32/river/init_raft_dialog.cpp) creates the rafting dialog state. Its old name referred to a trade list.
* **Macintosh CD** preserves [named CODE resources](../../src/otmac/program.r). The large [helpers.c](../../src/otmac/helpers.c) groups code for the MPW build. Segment names provide stronger evidence than the boundaries of individual C files.

Use original names where a record identifies the same entity. Give inferred names a clear purpose and units. Keep dates in historical reports. Describe decisions, lifetimes, timing and unexpected branches near the statements that need them.

## What the hunting test means

[CheckWater](../../src/otwin32/hunt/hunt_water.inl) answers whether a falling sprite landed in water. The caller plays the splash and removes it on a hit. The [Win16 version](../../src/otwin16/hunt/hunt_water.inl) uses `cb` for the displayed image resource. The [Win95 version](../../src/otwin32/hunt/hunt_runtime_state.h) calls it `scene` and computes it as the selected background plus the current view.

REA shows the four comparisons in the original Win95 function at `0x004138d0`. The [scene names](../../src/otwin32/hunt/hunt_scene.h) describe the CD artwork. The values and branches are verified. The descriptive names are inferred.

| Original comparison | Resource group | Effect |
| --- | --- | --- |
| Below `0x4b1e` (19230) | Before the pond | Skip water tests |
| 19230, 19240, 19250 | Pond, creek, foothills | Check the shoreline for this view |
| From `0x4b3c` (19260) up to `0x4b46` (19270 exclusive) | Mesas | Skip water tests |
| 19270 | River | Check the banks at the height of the sprite's feet |
| At or above `0x4b50` (19280) | Meadow and prairie | Skip water tests |

The [background selector](../../src/otwin32/hunt/choose_hunt_scene_resource_id.cpp) chooses a group spaced ten IDs from its neighbors. Each group has three views and three snowy counterparts. Adding three selects the snowy image with the same shoreline. `IsDryScene` rejects entire groups early. A remaining view can still be dry, as in the third pond view.

The next numbers have different units. In the first pond view, `left + sprite->width > 340` compares the sprite's right edge to a bank 340 pixels from the left. Exactly 340 misses. [CheckAnimalBounds](../../src/otwin32/hunt/hunt_bounds.inl) also uses the shoreline, but checks the leading edge in the direction of travel. The [rafting path](../../src/otwin32/river/move_little_raft.cpp) uses decimal pixel coordinates for the same reason. Symbolic names help with resource identity and flags. Naming each sample of a path would obscure its shape.

## Where compiler matching affects the source

### Visual C++ 4.0

The Win95 game now has 14 `typedef` declarations. Seven name ordinary types such as callbacks, a character and an animation time. Seven check sizes or offsets. The [individual audit](win95-layout-checks.md) explains why we removed 124 of 131 checks and what we tried in place of the remaining seven. The [results for every declaration](win95-layout-checks.csv) distinguish deletion in the starting tree from deletion after the source changes.

For example, a check once appeared necessary to keep `CheckHit` at 470 bytes. Describing the four collision objects and the separate progress marker in [Rafting](../../src/otwin32/river/rafting.h) allowed the check to go. A match can depend on surrounding declarations even when the check itself allocates no storage.

The release uses `/O2` with [per-file options](../../tools/otmatch/vc4-tu-metadata.csv), including `/Ow` for the welcome, occupation information, river help and Willamette arrival dialogs. Moving these choices into the build replaced 581 local `optimize` and 65 `intrinsic` directives. The Win95 tree now has 48 pragma lines, down from 922 in an earlier reconstruction.

| Separate experiment on the current tree | Same code | Changed code |
| --- | ---: | ---: |
| Remove all seven layout checks | 136 | 40 |
| Remove all 44 packing directives | 139 | 37 |
| Remove the remaining `code_seg(".text")` directive | 175 | 1 |

Each experiment starts with the same 176 compilation units. The table counts differences in object code. A shared header can affect several units. Removing a group can also hide changes visible when testing one declaration at a time. No remaining size check failed in the packing experiment. Some structures no longer have a size check, so this result alone says little about their layout.

The local section directive still affects [DrawAnimationObject](../../src/otwin32/graphics/sprite_blitter_runtime.cpp) even though `.text` is already the default. The river constructor now matches without it. Three pragmas [retain runtime symbols at link time](../../src/otwin32/app/utility_stubs.cpp). These are reconstruction decisions. See the [sprite compiler comparison](win95-sprite-loops-2026-12-14.md#which-compiler-settings-matter) for a single-file example.

### Borland C++ for Windows 3.1

There are 72 project typedefs, including 68 size checks. None of the check names occurs in the CD debug names. Unused names can disappear during compilation. The [grouped aliases](../../src/otwin16/landmark.h) and [generated declarations](../../tools/otmatch/win16/link_bc31_names.py) deliberately control which debug definitions Borland emits and their order. These compensate for the reconstructed declarations and are separate from the [pre-link conversion](../decompilation-metrics.md).

The 138 source pragmas comprise 134 compiler options and four startup directives. Of the options, 84 are guarded for the later Borland 5 comparison. The 33 application modules staged for the 3.1 IDE contain 47 option directives in 16 modules. For example, the local processor settings in [ToggleSound](../../src/otwin16/toggle.cpp) made a one-byte difference with Borland 5.02. Borland 3.1 produced the same 208 bytes with or without them. The original SDK headers used packing directives. The compiler output leaves the game authors' own spelling and placement uncertain.

### MPW C for Macintosh

The production sources use 67 typedefs for structures, a union, handles and a callback. The observed offsets, copies and calling conventions support the layouts. The 105 segment pragmas distribute functions among 21 named segments. This affects [local calls and jump-table references](mac-code-link.md). The 22 `unused` directives identify unused arguments. The only `opt full` pragma belongs to an [experimental row routine](../../src/otmac/experimental/row_operations.c). The comparison sources add seven pragmas and one typedef to the production counts.

### MPW C for the diskettes and demo

Both diskette trees have 110 `typedef` declarations apiece, including repeated declarations in separate C files. These give names to records, handles and a callback. Neither tree uses a type declaration as a layout assertion. Each C file has one `segment` directive, 21 in all, which selects the output segment. The other pragmas identify unused parameters in fixed signatures, 25 in 1.0 and 24 in 1.2. There are no local optimization pragmas in these C files. The [assembly notes](mac-diskette.md#why-ten-procedures-still-use-assembly) explain the ten shared routines and the assembler's instruction choices.

The [journal](../../src/otmac12/message.c) uses names for the 19 string lists, so a reader can distinguish a pace label from a supply name or a trade message. An event byte selects a template. In many entries the next byte packs a wagon slot into the low five bits and another value into the high three. The [wagon record](../../src/otmac12/wagon.h) names quantities by unit. A few unresolved fields still have offset names. For example, we can see the word at byte 12 of a packet change from 2 to 4 between editions. We have no evidence for a more specific name.

## How much of the code has an explanation?

The table counts functions with at least one comment **inside** the body. The first three rows have a baseline from before the comment review. The diskette trees were added later. New comments can move a function across a length threshold.

| Platform | 50+ lines before | 50+ lines now | 100+ lines now |
| --- | ---: | ---: | ---: |
| Windows 95 | 69/119 | 118/118 | 64/64 |
| Windows 3.1 | 115/120 | 120/120 | 55/55 |
| Macintosh CD | 50/106 | 103/106 | 29/29 |
| Macintosh diskette 1.0 | — | 95/95 | 24/24 |
| Macintosh diskette 1.2 and demo 1.3 | — | 99/99 | 24/24 |

Counting an explanation immediately above a function as well as one inside it, all 546 diskette 1.0 definitions of ten lines or more have a comment. All 551 in the later tree do too. The number of definitions in a source inventory can differ from the count of linked procedures because of short functions, assembly and shared source files.

The inventory covers implementation files and included fragments, including Mac C comparison models. It omits header-only functions and assembly bodies. A comment can explain only one step of a long method. These numbers measure coverage, leaving the usefulness of individual explanations for human review.

## Repeating the checks

From the repository root, install `tree-sitter` and `tree-sitter-cpp` for the comment inventory. Run the [release comparisons](../../src/README.MD) separately. The optional compiler experiment compares raw object code sections before relocation and linking. Supply the expanded CD messages from the Win95 review build and set `VC4` to the compiler installation directory.

```powershell
python -B tools/otmatch/check_comments.py --all
python -B tools/otmatch/check_readability.py
python -B tools/otmatch/check_source_trees.py
python -B tools/otmatch/check_vc4_declarations.py --vc4 "$env:VC4" --sources a/release/win32/review-build/sources
```
