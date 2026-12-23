# Which Win95 layout checks affect the build?

All **131 size and offset checks** have been removed from the game source. Two clean [period builds](../decompilation-metrics.md#windows-95) reproduced the complete Win95 EXE and DLL. This includes every resource, timestamp and event table. The [individual results](win95-layout-checks.csv) list every original assertion, the file that defined it, the units affected by a simple deletion and the source changes that let us remove it.

A declaration such as `typedef char ImageSizeCheck[sizeof(Image) == 32 ? 1 : -1]` makes the compiler reject the file if the size is wrong. When the size is right it defines an array type. It allocates no bytes, changes no offsets and performs no work at runtime. Even so, VC4 sometimes generates different instructions when the declaration disappears. The tests establish that effect. They do not identify the compiler's internal cause or prove that MECC wrote any of these checks.

## How we tested each check

1. Build an unchanged control for each of the 176 C++ compilation units using the release flags. In a disposable source tree, remove one declaration, preserve line numbers, and recompile every unit that includes its file, directly or indirectly. Compare the bytes of each COFF `.text` section in order. Restore the declaration before the next trial.
2. The initial 1,183 comparisons found 63 checks with no individual effect and 68 that changed at least one unit. All 63 are gone. By the end of that audit we had also removed 61 of the 68 after testing ordinary source changes and combinations of deletions. The counts describe this starting point. Several individually harmless deletions can change code when combined.
3. Repeat the single deletions after integrating the source changes. The two checkouts give identical results across 313 comparisons. The counts below overlap because a source file can include several headers.
4. We rebuilt every distinct combination of relevant headers for each affected unit and used those objects to link all 128 configurations of the seven checks. The control matched all 220,508 bytes in the CD code section. Each of the 127 configurations with at least one deletion differed, including 15 with exactly the same section size. This tests combinations of the remaining seven in that version of the tree. It does not exhaust all possible source rewrites.
5. Both earlier reconstructions matched all 857 function ranges after the old workflow adjusted objects and output. Those historical comparisons do not measure what the stock tools alone produce. The period build measures the complete files separately.

## What happened with simple deletions

Each fraction counts the units whose machine code changed when that declaration alone was removed, out of the units that include it. With 143 source files the seven checks required 277 recompilations. After the store and Drop Supplies changes, we repeated all 273 comparisons for the five surviving checks. At that stage, all five still affected instructions. The 143-unit column shows that test, before the changes below. We used VC4 with the game's compiler options on private copies of the expanded sources, kept line numbers fixed and compared the ordered COFF code sections against a clean build. These tests cannot establish what the original developers called their types.

| Declaration | VC4 (143 units) | VC4 (159 units) | VC4 (176 units) | Earlier audit | Earlier linked code size change |
| --- | ---: | ---: | ---: | ---: | ---: |
| `RaisedPanelSizeCheck` | 8 / 33 | 9 / 34 | 9 / 34 | 9 / 34 | +16 bytes |
| `RaisedPanelResSizeCheck` | 26 / 101 | 27 / 102 | 27 / 115 | 26 / 115 | +16 bytes |
| `DIBObjSizeCheck` | 26 / 101 | 27 / 102 | 27 / 115 | 26 / 115 | +16 bytes |
| `ImageSizeCheck` | 7 / 12 | 6 / 18 | 3 / 17 | 3 / 17 | 0 bytes |
| `StoreDialogLayout` | Removed | 1 / 1 | 1 / 1 | 1 / 1 | 0 bytes |
| `LandmarkLayout` | 15 / 26 | 14 / 27 | 11 / 28 | 11 / 28 | -16 bytes |
| `DropInfoSizeCheck` | Removed | 2 / 3 | 2 / 3 | 2 / 3 | 0 bytes |

The 176-unit build predates the message, event and hunting cleanup. The 159-unit build predates the river and trail cleanup. The last two columns describe the earlier audit. The CSV retains the initial tests and records the current disposition of each check. A zero size change can hide different instructions. For checks removed later, the final comparison fields in the CSV are blank. The earlier linked sizes remain in the table above. A call to a function that moved can change before the function itself.

### Panels and bitmaps

* The [panel](../../src/otwin32/graphics/otctrl.h) is a 16-byte Windows rectangle. The two-pixel border determines both the pen width and the inset used to [draw the bevel](../../src/otwin32/graphics/otctrl.cpp). Naming that shared measurement let us remove `RaisedPanelSizeCheck`.
* The [resource and bitmap declarations](../../src/otwin32/graphics/positioned_bitmap_descriptor_state.h) retain the four signed 16-bit coordinates in the panel resource and the 40-byte live bitmap. The [loader](../../src/otwin32/graphics/otctrl.cpp) sets one plane and eight bits per pixel. It calculates the number of palette entries from the depth and uses it for allocation and initialization. This removed `RaisedPanelResSizeCheck` and `DIBObjSizeCheck`.
* The [sprite image](../../src/otwin32/graphics/raw_indexed_bitmap_runtime.h) is 32 bytes. The loader and renderer now use the same count of 256 palette entries. Removing `ImageSizeCheck` and returning all three headers to normal compiler alignment preserved the files.

The [Win16 controls](../../src/otwin16/otctrl.cpp) and [animation code](../../src/otwin16/animate.cpp) help explain these measurements. The names and locations of the Win95 constants are inferred.

### Landmarks

The [landmark](../../src/otwin32/trail/landmark.h) occupies 316 bytes. Its twelve months of eleven animal frequencies start at byte 26. Each Win95 frequency takes two bytes, placing the first bitmap at byte 290. The [Win16 class](../../src/otwin16/landmark.h) uses one byte per frequency. Both versions reserve six scenes.

The string group for a stop begins at 208 plus sixteen times the landmark ID. The name and recording come first. The next three speakers each have a name, text and recording. Slot 11 holds the short name. The [Talk dialog](../../src/otwin32/trail/talk_dialog_runtime.cpp) now asks the landmark for these IDs and groups the three controls numbered 4720 through 4722. The two accessors used for the speaker’s name and text take an `int`. The recording accessor takes a `short`. Those parameter choices reproduce the callers. Their original spelling is unknown.

In one trial without `LandmarkLayout`, each compiled function had identical instructions before linking. The linked EXE still differed in 117 bytes. VC4 had rotated the 34 derived [event tables](../../src/otwin32/trail/rndevent.cpp) by six places, changing the pointers to them too. Using the first speaker’s offsets and the size of a triplet in the accessors restored the table order. The final whole-file comparison includes those addresses. The [landmark methods](../../src/otwin32/trail/landmark.cpp) also use `char` directly for journal text.

### Two checks removed after regrouping

* [StoreDialogLayout](../../src/otwin32/trade/store.cpp) used to check the size and offsets of seven bitmaps and one panel. Seven 40-byte bitmaps and a 16-byte panel already account for all 296 bytes. A direct deletion changed `StoreDlgProc`. Naming the store pictures, warning strings, supply units and journal entries and putting `FillStoreFields` back in the file allowed us to remove the assertion. We kept `<stddef.h>` for `NULL`. Omitting that include in a separate test changed both `StoreDlgProc` and `FillStoreFields`.
* [DropInfoSizeCheck](../../src/otwin32/trail/trvdlg.h) used to check the two 16-bit fields returned by the dialog. Removing it alone changed both dialog files. The [caller](../../src/otwin32/trail/travel_commands.cpp) now uses `DropInfo::HasSelection()` to decide whether to write a journal entry. Cancel leaves the item at −1. The [selection code](../../src/otwin32/trail/drop_choice.cpp) counts ammunition in boxes, including the last partial box. The method name is inferred.

Both changes passed clean, whole-file comparisons. The tests cannot establish the exact declarations used by the original authors.

## What allowed the other checks to go?

* The [calendar and save identifiers](../../src/otwin32/trail/simtime.cpp) and [application lifetime](../../src/otwin32/app/window_lifetime.cpp) files alone lost 24 and ten checks respectively. The code needs the declarations of the objects it uses. It can do without repeating their offsets in each caller.
* The [hunt](../../src/otwin32/hunt/hunting.h) uses named limits for four selected animals, ten available sets, twenty objects, four moving objects and a 50,000-byte frame buffer. The [Win16 version](../../src/otwin16/hunting.h) supplied the comparison. Using those limits and Windows handle types allowed all twelve hunt-state checks to go.
* [Rafting](../../src/otwin32/river/rafting.h) once seemed to require its 140-byte check. Removing it in isolation grew `CheckHit` from 470 to 473 bytes. The constructor actually loads five sprite sheets for four collision objects and a separate progress marker. Naming those five slots in `RaftObject` let us remove the check. REA shows the original instruction at `0x00426ed3` reading the pointer at offset `0x7c`, consistent with `object[0]`. The offset is observable. The enum spelling is inferred.
* The [map](../../src/otwin32/trail/trvbox.cpp) begins with the same four signed coordinates as a panel resource. During these trials we described the bounds with `RaisedPanelRes` and named the four routes. That let us remove three checks together. At one stage removing all three changed four units even though each could be removed separately. The current `MapRes` gives `x`, `y`, `width` and `height` their own fields, as in [the Win16 code](../../src/otwin16/trvbox.cpp).
* [Travel](../../src/otwin32/trail/travel_class.h) now names the controls and separates private state from the public interface. The [ox animation](../../src/otwin32/trail/trvbox.h) distinguishes a 16-bit resource from the live display. [River crossing](../../src/otwin32/river/river.h) names the roles of the eight animation slots. These changes also let us drop the constructor's local code-section directive.

## Verify the result

The single-deletion experiment is historical. There are no checks left to remove from the current Win95 source. For the complete comparison, follow the [period build instructions](../../tools/period/README.md#windows) and [verify both files](../../tools/period/README.md#compare-the-results). The [source review](source-hygiene.md) covers the 15 remaining pairs of packing directives.
