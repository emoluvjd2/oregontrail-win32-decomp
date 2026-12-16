# Which Win95 layout checks affect the build?

We removed **124 of the 131** size and offset assertions from the Win95 game code. With the resulting declarations and build options, every one of the seven remaining checks affects the linked program. The [individual results](win95-layout-checks.csv) list each original assertion, the file that defined it, the units that changed when it was removed, and its disposition. Each row also describes the surrounding source changes or the alternatives tested for its file.

A declaration such as `typedef char ImageSizeCheck[sizeof(Image) == 32 ? 1 : -1]` makes the compiler reject the file if the size is wrong. When the size is right it defines an array type. It allocates no bytes, changes no offsets and performs no work at runtime. Even so, VC4 sometimes generates different instructions when the declaration disappears. The tests establish that effect. They do not identify the compiler's internal cause or prove that MECC wrote any of these checks.

## How we tested each check

1. Build an unchanged control for each of the 176 C++ compilation units using the release flags. In a disposable source tree, remove one declaration, preserve line numbers, and recompile every unit that includes its file, directly or indirectly. Compare the bytes of each COFF `.text` section in order. Restore the declaration before the next trial.
2. The initial 1,183 comparisons found 63 checks with no individual effect and 68 that changed at least one unit. All 63 are gone. We also removed 61 of the 68 after testing ordinary source changes and combinations of deletions. The counts describe this starting point. Several individually harmless deletions can change code when combined.
3. Repeat the single deletions after integrating the source changes. The two checkouts give identical results across 313 comparisons. The counts below overlap because a source file can include several headers.
4. We rebuilt every distinct combination of relevant headers for each affected unit and used those objects to link all 128 configurations of the seven checks. The control matched all 220,508 bytes in the CD code section. Each of the 127 configurations with at least one deletion differed, including 15 with exactly the same section size. This tests combinations of the remaining seven in the current tree. It does not exhaust all possible source rewrites.
5. With all seven checks in place, both builds match all 857 function ranges and the complete CD files, including data and relocations. `Oregon32.exe` is 3,994,624 bytes and `Oregon32.dll` is 23,601,152 bytes. The experiments change only EXE sources.

## Seven remaining checks

The middle column gives the number of compilation units whose instructions changed over the number rebuilt for that one deletion. The final column compares the linked `.text` section with the control. A zero size difference can hide different instructions. The CSV records the first differing virtual address in the code section. A call to a function that moved can change before the function itself.

| Declaration | Changed / rebuilt | Linked code size change |
| --- | ---: | ---: |
| `RaisedPanelSizeCheck` | 9 / 34 | +16 bytes |
| `RaisedPanelResSizeCheck` | 26 / 115 | +16 bytes |
| `DIBObjSizeCheck` | 26 / 115 | +16 bytes |
| `ImageSizeCheck` | 3 / 17 | 0 bytes |
| `StoreDialogLayout` | 1 / 1 | 0 bytes |
| `LandmarkLayout` | 11 / 28 | -16 bytes |
| `DropInfoSizeCheck` | 2 / 3 | 0 bytes |

### Panels and bitmaps

* [RaisedPanelSizeCheck](../../src/otwin32/graphics/otctrl.h) checks a 16-byte drawing rectangle. [Win16 OTCTRL](../../src/otwin16/otctrl.h) groups the control and its resource descriptor. A natural Win32 version could put the two declarations together and use the SDK `RECT` for the live panel. We tested moving the descriptor and changing packing. The current panel already uses `RECT`.
* [RaisedPanelResSizeCheck](../../src/otwin32/graphics/positioned_bitmap_descriptor_state.h) checks the eight bytes read from a resource. These are four signed 16-bit values for position and size. The on-disk record stays narrow even though the drawing rectangle widens. We tested grouping it with `DIBRes` as in the Win16 reconstruction and declaring the two resource type IDs separately.
* [DIBObjSizeCheck](../../src/otwin32/graphics/positioned_bitmap_descriptor_state.h) checks a 40-byte bitmap object. We tested SDK handles and a Windows rectangle in place of the four-long `DIBRect`. Removing both bitmap-header checks together still changed [about.cpp](../../src/otwin32/app/about.cpp). Identical lists of affected files in the CSV do not mean the two declarations cancel each other.
* [ImageSizeCheck](../../src/otwin32/graphics/raw_indexed_bitmap_runtime.h) checks a 32-byte sprite image. The [Win16 image](../../src/otwin16/animate.h) distinguishes locked storage handles from pixel and header pointers. Trials with typed Windows handles and default alignment did not preserve all three affected units, including the sprite renderer.

The Win16 declarations and resource formats give good evidence for the kinds of fields the programmers needed. We have much less evidence for where their Win95 headers split these declarations or which SDK names they used.

### Store, landmarks and discarded supplies

* [StoreDialogLayout](../../src/otwin32/trade/store.cpp) checks several offsets and the 296-byte size. The [Win16 store](../../src/otwin16/store.cpp) suggests a plain dialog record with three pairs of button images, a background, then a panel. Seven 40-byte bitmaps plus a 16-byte panel account for the entire Win95 record. We tried moving the dialog lookup into `StoreDlgInfo::FromWindow`, naming resource and control values, and varying the control declarations and packing. The store procedure still changed.
* [LandmarkLayout](../../src/otwin32/trail/landmark.h) checks a 316-byte record. The [Win16 class](../../src/otwin16/landmark.h) points to named month and animal counts and small accessors declared with the class. Win95 stores 12 × 11 frequencies as 16-bit values. That places the first bitmap at byte 290, immediately after 264 bytes of frequencies starting at byte 26. Class and file constants for the table bounds and six scene images, and removing the offset header, did not preserve every caller.
* [DropInfoSizeCheck](../../src/otwin32/trail/trvdlg.h) checks two 16-bit fields, the item and its quantity. The [Win16 travel header](../../src/otwin16/travel.h) suggests a small record shared by the caller and dialog. We tried consolidating their declarations, naming the commands and using the ammunition box count in [the selection code](../../src/otwin32/trail/drop_choice.inl). One trial matched `drop.cpp` while `drop_choice.cpp` still differed.

These seven checks mark places where the reconstruction still depends on the declarations seen by the compiler. A different source organization may eliminate more of them. Their names and their exact locations are reconstruction choices.

## What allowed the other checks to go?

* The [date names](../../src/otwin32/trail/copy_trail_date_names.cpp) and [application lifetime](../../src/otwin32/app/application_runtime_lifecycle.cpp) files alone lost 24 and ten checks respectively. The code needs the declarations of the objects it uses. It can do without repeating their offsets in each caller.
* The [hunt](../../src/otwin32/hunt/hunt_runtime_state.h) uses named limits for four selected animals, ten available sets, twenty objects, four moving objects and a 50,000-byte frame buffer. The [Win16 version](../../src/otwin16/hunting.h) supplied the comparison. Using those limits and Windows handle types allowed all twelve hunt-state checks to go.
* [Rafting](../../src/otwin32/river/rafting.h) once seemed to require its 140-byte check. Removing it in isolation grew `CheckHit` from 470 to 473 bytes. The constructor actually loads five sprite sheets for four collision objects and a separate progress marker. Naming those five slots in `RaftObject` let us remove the check. REA shows the original instruction at `0x00426ed3` reading the pointer at offset `0x7c`, consistent with `object[0]`. The offset is observable. The enum spelling is inferred.
* The [map](../../src/otwin32/trail/trail_map_composite.cpp) begins with the same four signed coordinates as a panel resource. Describing the bounds once and naming the four routes let us remove three checks together. At one stage each check could be removed separately, but removing all three changed four units.
* [Travel](../../src/otwin32/trail/travel_class.h) now names the controls and separates private state from the public interface. The [ox animation](../../src/otwin32/trail/trvbox.h) distinguishes a 16-bit resource from the live display. [River crossing](../../src/otwin32/river/river.h) names the roles of the eight animation slots. These changes also let us drop the constructor's local code-section directive.

## Repeat the individual test

Use a new output file. The script writes paths relative to `src/otwin32`. Run the Win95 release build first to expand the CD message templates. Point the command at that build’s source directory.

```powershell
python -B tools/otmatch/check_vc4_declarations.py --vc4 "$env:VC4" --sources a/release/win32/review-build/sources --jobs 4 --individual a/remaining.csv
```

The command measures object code for declarations that still exist. The initial columns of the CSV preserve the historical tests on the 131-check tree. To verify the final files, run the [Win95 release comparison](../../src/README.MD). See the [source review](source-hygiene.md) for the separate packing and section experiments.
