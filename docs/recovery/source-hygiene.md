# Reading the reconstructed source

A CD match establishes what the build produced. Multiple spellings, source file arrangements and compiler settings can produce that result. The comments in this repository explain the recovered behavior. They were written during reconstruction.

## Which names survived?

* **Windows 3.1** has the best evidence. The Borland records identify 33 application modules, source lines, types and many local names. Even very short names can be authentic. For example, the local `cb` appears in `HUNTING.CPP` at lines 437 and 649. Win16 retains it and explains its use. The records do not say what the letters stood for.
* **Windows 95** preserves resource names in the embedded `OREGON.RC`. Its 27 includes give useful leads, but it contains no pragmas and cannot establish the C++ compiler options. The [85 compiled units](../../tools/period/win32/sources.txt) reflect our reconstruction and link order. Fourteen file names with recovery dates have been replaced with names based on the code. For instance, [raftdlg.cpp](../../src/otwin32/river/raftdlg.cpp) creates the rafting dialog state. Its old name referred to a trade list.
* **Macintosh CD** preserves [named CODE resources](../../src/otmac/program.r). The large [helpers.c](../../src/otmac/helpers.c) groups code for the MPW build. Segment names provide stronger evidence than the boundaries of individual C files. A [surviving fragment of the sign-up code](../decompilation-metrics.md#what-the-mac-headers-tell-us-about-the-source) supplies several names across the Mac editions.

Use original names where a record identifies the same entity. Give inferred names a clear purpose and units. Keep dates in historical reports. Describe decisions, lifetimes, timing and unexpected branches near the statements that need them.

## What the hunting test means

[CheckWater](../../src/otwin32/hunt/hunt_water.inl) answers whether a falling sprite landed in water. The caller plays the splash and removes it on a hit. The [Win16 version](../../src/otwin16/hunting.cpp) uses `cb` for the displayed image resource. The [Win95 version](../../src/otwin32/hunt/hunting.h) calls it `scene` and computes it as the selected background plus the current view.

REA shows the four comparisons in the original Win95 function at `0x004138d0`. The [scene names](../../src/otwin32/hunt/hunt_scene.h) describe the CD artwork. The values and branches are verified. The descriptive names are inferred.

| Original comparison | Resource group | Effect |
| --- | --- | --- |
| Below `0x4b1e` (19230) | Before the pond | Skip water tests |
| 19230, 19240, 19250 | Pond, creek, foothills | Check the shoreline for this view |
| From `0x4b3c` (19260) up to `0x4b46` (19270 exclusive) | Mesas | Skip water tests |
| 19270 | River | Check the banks at the height of the sprite's feet |
| At or above `0x4b50` (19280) | Meadow and prairie | Skip water tests |

The [background selector](../../src/otwin32/hunt/hunting.cpp) chooses a group spaced ten IDs from its neighbors. Each group has three views and three snowy counterparts. Adding three selects the snowy image with the same shoreline. `IsDryScene` rejects entire groups early. A remaining view can still be dry, as in the third pond view.

The next numbers have different units. In the first pond view, `left + sprite->width > 340` compares the sprite's right edge to a bank 340 pixels from the left. Exactly 340 misses. [CheckAnimalBounds](../../src/otwin32/hunt/hunt_bounds.inl) also uses the shoreline, but checks the leading edge in the direction of travel. The [rafting path](../../src/otwin32/river/raftmove.cpp) uses decimal pixel coordinates for the same reason. Symbolic names help with resource identity and flags. Naming each sample of a path would obscure its shape.

## Where compiler matching affects the source

### Visual C++ 4.0

The Win95 game has five `typedef` declarations. Four describe callbacks or function pointers and one names an animation time. The [individual audit](win95-layout-checks.md) explains how we removed all 131 size and offset checks. The [results for every declaration](win95-layout-checks.csv) distinguish the effect of deleting each check in the starting tree from what became possible after changing the source.

For example, a check once appeared necessary to keep `CheckHit` at 470 bytes. Describing the four collision objects and the separate progress marker in [Rafting](../../src/otwin32/river/rafting.h) allowed the check to go. A match can depend on surrounding declarations even when the check itself allocates no storage.

The period build uses `/O2` with [per-file options](../../tools/period/win32/sources.txt). The river help and Willamette arrival dialogs now use the same rectangle helpers and exception handling as the other dialogs. No file needs `/Ow`. Moving these choices into the build replaced 581 local `optimize` and 65 `intrinsic` directives. The Win95 tree now has 30 pragma lines, down from 922 in an earlier reconstruction.

| Experiment on the period build before the message files were combined | Same code | Changed code |
| --- | ---: | ---: |
| Remove all seven layout checks | 135 | 41 |
| Remove all 44 packing directives | 139 | 37 |
| Remove the remaining `code_seg(".text")` directive | 175 | 1 |

These trials used 176 compilation units before `SetDelay` moved into `usermsg.cpp`. Combining the event methods in [rndevent.cpp](../../src/otwin32/trail/rndevent.cpp) brought the count to 172. Grouping the hunting methods brought it to 159. Regrouping the map, river, rafting and trade code and moving the remaining utility functions to their callers’ modules brought it to 143. The [party setup and travel changes](../decompilation-metrics.md#what-changed-in-the-link) reduced this to 127. Regrouping window setup and menu handling brought the count to 118. The landmark panel, map and wagon now share one file, bringing the count to 103. Combining the four image and sprite files into [animate.cpp](../../src/otwin32/graphics/animate.cpp) reduced it to 100.

Following the [Win16 game methods](../../src/otwin16/usergame.cpp) reduced that count to 94. The old `party_health_runtime.cpp` calculated wagon weight. Its two methods are now in [wagon.cpp](../../src/otwin32/trail/wagon.cpp), with the three weight limits from [constant.h](../../src/otwin32/constant.h). In [usergame.cpp](../../src/otwin32/trail/usergame.cpp), `weather >= thunderstorm && (weather <= hail || weather == fog)` explains which conditions always trigger a new weather draw. The intervening dust storm still depends on chance.

Following the order in the Win16 [controls](../../src/otwin16/otctrl.cpp) and [main program](../../src/otwin16/oregon.cpp) reduced the count to 88. [OTCTRL.CPP](../../src/otwin32/graphics/otctrl.cpp) now contains the panel constructor, previously in the title screen code. The hunt results and save prompt appear together in [game_dialogs.cpp](../../src/otwin32/app/game_dialogs.cpp). The hunt summary belongs with the other [MainWindow methods](../../src/otwin32/app/window_transition.cpp) that prepare to leave a screen. Combining the death notice and epitaph editor in [death.cpp](../../src/otwin32/trail/death.cpp) reduced the count to 87. The editor uses the length limit from [graves.h](../../src/otwin32/trail/graves.h). Its four bitmap objects need no extra packing directive. The [welcome dialog](../../src/otwin32/app/welcome.cpp) now uses one file for its callback, painting and setup. That brought the total to 86. Combining the [river choice and help dialogs](../../src/otwin32/river/river_method.cpp) removed two files of included code and brought the number of compilation units to 85. The [main window constructor and destructor](../../src/otwin32/app/window_lifetime.cpp) now compile together, bringing the total to 84 at that stage.

The final removal of `/ORDER` added one compilation unit. In the [Win16 message code](../../src/otwin16/usermsg.cpp), the check for a nonempty list comes just before the routine that loads the wagon. Compiling [these two methods](../../src/otwin32/trail/wagon_load.cpp) together lets VC4 generate the original code for both. The check uses the length of the array, which includes the party members as well as the goods. The [main window procedure](../../src/otwin32/app/window_options.cpp) now follows the option methods. The [first store and playback flags](../../src/otwin32/app/window_state.cpp) share a file. The order is consistent with the Win16 records. The division into 85 files is our reconstruction.

Two of the function pointer types affect the [message loop](../../src/otwin32/app/application_message_pump_runtime.cpp). Calling both Windows functions directly with the same headers kept the method at 233 bytes, but changed 14 instruction bytes. The CD loads three API addresses at `0x402EF2`, `0x402EFD` and `0x402F03`. The loop jumps back to `0x402F09` and reuses them. VC4 chose different CPU registers for those calls in the direct version. Calling only `TranslateMessage` directly changed seven bytes. The Win16 code calls both functions directly. We cannot infer the original Win95 declarations from these tests.

Removing the derived event classes’ packing also changed field offsets and the virtual table order in a separate VC4 test. The table counts differences in object code. A shared header can affect several units. Removing a group can also hide changes visible when testing one declaration at a time. No remaining size check failed in the packing experiment. Some structures no longer have a size check, so this result alone says little about their layout.

In [TRVBOX.CPP](../../src/otwin32/trail/trvbox.cpp), the landmark descriptor identifies the image and the position of the title. `RT_LANDMARK_DISPLAY` selects that resource type (2003), while `LANDMARK_TITLE` identifies the title control (8000). The map has four routes depending on which forts the party visits. The [Win16 code](../../src/otwin16/trvbox.cpp) provides the order of these methods and the names of several locals. A trial that changed the shared width calculations matched the travel panel alone but changed other callers. The [shared header](../../src/otwin32/trail/trvbox.h) keeps the two accessors used by those callers.

[ANIMATE.CPP](../../src/otwin32/graphics/animate.cpp) uses `InitPalette` for both scene backgrounds and moving sprites. With `DIB_PAL_COLORS`, the 256 words after the bitmap header select colors in the active Windows palette. `BitmapOrigin` borrows the two coordinates until the draw finishes. This helper is inferred. Calling `StretchDIBits` directly as in [Win16](../../src/otwin16/animate.cpp) changed how VC4 loaded the coordinates.

The [Win95 palette loader](../../src/otwin32/app/window_setup.cpp) uses the same `PalRes` fields as [Win16](../../src/otwin16/oregon.cpp). The first 20 bytes hold a file header. A two-byte version and two-byte count come before the color entries. Using one loop counter for copying the colors and marking the animated entries reproduced the original code. With separate counters, VC4 interchanged two processor registers and changed 11 bytes. The frame and splash loads use the resource names from [OREGON.H](../../src/otwin32/app/oregon.h).

A separate test put the sound-on message number in the shared window message header. This changed the order of the virtual tables for random events, moving 109 bytes in the EXE comparison. The [options code](../../src/otwin32/app/window_options.cpp) names it at its only use, where the Win16 code also passes `WM_USER + 104`. There is no evidence for the original placement of that declaration.

All 30 remaining Win95 pragmas control structure packing. The [travel status panel](../../src/otwin32/trail/travel.cpp) and [river results](../../src/otwin32/trail/travel_route.cpp) now use the normal header declarations. Removing the two surrounding pairs of packing directives preserved the full files. Earlier versions used three pragmas to force runtime symbols into the link. The last section directive, in [the sprite renderer](../../src/otwin32/graphics/animate.cpp), selected `.text` even though that was already the default. Removing it alone lengthened `DrawAnimationObject` from 199 to 201 bytes. Naming the single plane and eight bits per pixel used by `InitFrameBits` and calculating the allocation from the palette size restored all five methods and both complete files. This explains how to reproduce the result. The original compiler directives remain unknown. See the [sprite compiler comparison](win95-sprite-loops-2026-12-14.md#which-compiler-settings-matter) and the [remaining linker choices](../decompilation-metrics.md#what-changed-in-the-link).

VC4 warns about three uninitialized local variables (C4700). We checked each path in the CD executable with REA. These are the original virtual addresses. The build leaves the warnings visible.

| Where the warning occurs | What the CD does |
| --- | --- |
| [Title screen](../../src/otwin32/app/title.cpp) | At `0x41BE3B` the dialog reads an unset stack slot and passes it to `InitTitleDlg`. The initializer allocates its own object and never uses that argument. |
| [Journal](../../src/otwin32/trail/log.cpp) | If the player leaves the edit box without making a change, the branch to `0x40F8D8` skips the call that obtains the control ID. The low 16 bits of an unset stack slot become the ID in the notification to the parent window. |
| [Hunting](../../src/otwin32/hunt/init_hunt_dialog_callback.cpp) | When the pointer is outside the playable window’s client area, the branch at `0x41506A` skips the lookup of the hunt state. At `0x4150F9` the code loads an unset pointer, then writes zero through it. This can corrupt memory or crash the game. |

The instruction checks explain the warnings. They do not establish that a particular play session took any of these paths.

### Borland C++ for Windows 3.1

The [33 Win16 modules](../../src/otwin16/) now carry their own declarations and method definitions. The earlier comparison split them for multiple Borland versions. We removed the alternate implementations, the step that joined fragments and all 65 remaining size assertions from the direct sources. Clean builds before and after the removal produced identical EXE and DLL files. The sole remaining typedef names a [DLL termination callback](../../src/otwin16/atexit.h). The [direct build](../../tools/period/win16/build.cmd) leaves the compiler output intact.

Borland’s debug information constrains formatting. For example, splitting the bodies of three short inline methods across several lines introduced six extra statement records. The one-line forms reproduce the recorded offsets and line numbers. No directive resets the compiler’s line counter. The [browser results](../decompilation-metrics.md#windows-31) give stronger evidence for names and positions than for whitespace or comments.

The game uses `extern` in 25 places across ten files for [36 names supported by the CD](../decompilation-metrics.md#how-many-declarations-are-involved). One declaration can introduce several variables or give a group of functions C linkage. Each shared variable has one definition. For example, [USERGAME.H](../../src/otwin16/usergame.h) declares the base prices, [USERGAME.CPP](../../src/otwin16/usergame.cpp) supplies their values in cents and [LANDMARK.H](../../src/otwin16/landmark.h) applies the local markup. The party, route, event, message, grave and journal data no longer need extra classes to share storage.

[OREGON.H](../../src/otwin16/oregon.h) declares the wave commands and [MIDI.H](../../src/otwin16/midi.h) declares the sequencer device. The travel window checks its ID before acting on a playback notification. The rafting dialog and travel view use the Windows SDK’s `MMNOMCI` switch to omit media command structures they never use. All the project’s former `HAS_*` switches for shared declarations have been removed.

All 33 modules use the same 386 setting. There are no pragmas in the game modules. Four startup pragmas remain in the separate runtime comparison files. In [ANIMATE.CPP](../../src/otwin16/animate.cpp), ordinary declarations let Borland resolve the two [selector imports](../decompilation-metrics.md#how-the-graphics-code-crosses-a-segment-boundary) from its stock Windows library.

### Borland C for DOS Deluxe

The [DOS game modules](../../src/otdos/) use Borland C with three small assembly routines in the later editions. There are no packing pragmas or layout assertions. Names describe the recovered behavior and may differ from the original names. The save and load routines transfer the entire 165-byte [party record](../../src/otdos/game.h). The [dialog reader](../../src/otdos/dialog.c) allocates 44 bytes per control and 18 bytes per dialog. Its temporary array capacities are inferred from the positions of neighboring arrays on the stack.

The 1992 GX Graphics 2.00 header supplies names for [the drawing and input interface](../../src/otdos/genus.h). The prefix `grE` marks an event and `grC` a cursor. For example, the [list control](../../src/otdos/list.c) asks for `grEALLMOUSE` during a drag. On release it goes back to `PRESS_EVENTS`, our name for keystrokes and either mouse button going down. The [hunting game](../../src/otdos/hunt.c) uses the custom cursor slot `grCUSER` for the sight and `grFILL` for the bullet. The same flag fills rectangles. These names come from the earlier kit. We cannot tell whether the game used them directly. Clean builds of all three editions produced the same EXEs as before the changes.

The [event record](../../src/otdos/genus.h) follows the field names and signed types in the kit's `GREVENT`. Its `mask` records what changed. Its `state` tells the game which buttons and keyboard modifiers remain down. For example, a release with the other button held keeps the [list](../../src/otdos/list.c) in drag mode. We tested the original queue code in each DOS edition with all eight button combinations and all 256 keyboard flag bytes. Both the keyboard and mouse paths returned the expected 14-byte record in all 4,096 cases per edition. The tests supplied the driver state and the BIOS keystroke.

The GX Kernel 2.00 and Text 2.02 headers also identify the search mode, drawing operations, conversion palettes, BIOS font and [text alignment](../decompilation-metrics.md#how-do-the-text-alignment-arguments-work). The [trade panel](../../src/otdos/trade.c) and three [warning routines](../../src/otdos/warning.c) pass 2 as a vertical alignment. We had called it centering. Genus calls that value `txBASE` vertically and `txCENTER` horizontally. After the corrections, all three clean DOS builds reproduced the previous EXEs and linker maps byte for byte.

[Genus images and fonts](../../src/otdos/genus.h) have separate types. Callers use `sizeof` for a picture header or a sprite, and the compiler can check which one a function expects. The picture header now names the memory pages, dimensions and last-byte masks used by the library. The remaining 74 private bytes in a picture and six in a sprite are part of the toolkit interface. For example, the last word of the sprite records whether it shares pixels with the source. The 236 reserved bytes in `VesaInfo` complete the controller information block that the BIOS writes. The [tests on the original routines](../decompilation-metrics.md#how-the-game-stores-pictures-and-text) explain how we identified the font image and its two character tables inside the 136 bytes the text library reserves.

The [two sound interfaces](../decompilation-metrics.md#reconstructing-the-dos-sound-interfaces) use Turbo Assembler, as does the separate DOSCALLS file library. The vendor sources stay private. The [music startup routine](../../src/otdos/midstart.inc) places two far pointers in the registers required by MIDPAK and returns its status in AX. The evidence for assembly comes from the vendor interfaces and their instruction sequences.

The CD and demo use Borland's inline assembler for the 71-byte [Windows check](../../src/otdos/startup.c). Saving CX across the final interrupt matters because the reply can change it. The CD alone uses Turbo Assembler for [two drawing routines](../../src/otdos/sprite.asm). Both set up the stack differently from Borland C. Named fields describe the arguments, frame and image records. One shared macro clips the animal and sets up the image pointers. The two loops then write either palette indices or individual bits in four color planes.

The [C comparison build](../../src/otdos/README.md#compare-the-c-versions) retains the interrupt calls and [both pixel loops](../../src/otdos/sprite.c). The [tests and compiler trials](../decompilation-metrics.md#dos-assembly-and-c-comparisons) support the choice of assembly for these three routines. They cannot establish the original authors' exact source.

Twenty `extern` declarations cover 25 variables in [game.h](../../src/otdos/game.h), [screen.h](../../src/otdos/screen.h), [sound.h](../../src/otdos/sound.h), [startup.h](../../src/otdos/startup.h) and [product.h](../../src/otdos/product.h). The [readability check](../../tools/otmatch/check_readability.py) permits these exact declarations. [Main](../../src/otdos/main.c) owns most shared storage. [The interrupt handler](../../src/otdos/critical.c) defines the two disk error flags. [PlayGame](../../src/otdos/play.c) keeps the journal date and trade selection between calls to other overlays. The table shows hexadecimal offsets in each original's data segment. The build uses none of these addresses.

| Shared data | 3.0 | 3.0.1 | Demo |
| --- | --- | --- | --- |
| Show disk errors | `00DE` | `00E2` | `00B2` |
| Product and save directory | Local product, no save directory | `7792`, `78F0` | `7204`, `7362` |
| Original drive and directory | `76D6`, `76D8` | `7970`, `7972` | `73E2`, `73E4` |
| Music and sound switches | `7728`, `772A` | `79C2`, `79C4` | `7434`, `7436` |
| Beep sound | `772C` | `79C6` | `7438` |
| Fonts and logical colors | `7738`, `7748` | `79D2`, `79E2` | `7444`, `7454` |
| Brown, black and white | `7768`, `776A`, `776C` | `7A02`, `7A04`, `7A06` | `7474`, `7476`, `7478` |
| Driver settings | `776E` | `7A08` | `747A` |
| Instruments, music driver and XMS buffer | `779A`, `779E`, `77A2` | `7A36`, `7A3A`, `7A3E` | `74A8`, `74AC`, `74B0` |
| Memory type for images and fonts | `77A6` | `7A42` | `74B4` |
| 16-color and 256-color palettes | `77A8`, `77D8` | `7A44`, `7A74` | `74B6`, `74E6` |
| Screen depth and archive | `7AD8`, `7ADA` | `7D74`, `7D76` | `77E6`, `77E8` |
| Drive not ready | `7C5B` | `7EF7` | `7969` (local use only) |
| Trade selection and journal day | `7CAC`, `7CAE` | `7F48`, `7F4A` | `79AE`, `79B0` |

Borland lays out these uninitialized variables in reverse order of their first declarations. Defining them before including the shared declarations in `main.c` reproduces the observed spacing. The area between the fonts and logical colors fits four far pointers. [Startup](../../src/otdos/startup.c) loads only three fonts, so the fourth slot is an inference. With the [five libraries tested](../decompilation-metrics.md#linking-with-all-five-libraries), both arrays start 366 bytes later in the data segment. The spacing is correct. The earlier Genus kernel contributes 366 extra bytes of initialized data.

The order of the first function declarations controls how TLINK assigns [overlay jump slots](../decompilation-metrics.md#why-declaration-order-matters). This is why some prototypes in [dialog.h](../../src/otdos/dialog.h) and [options.h](../../src/otdos/options.h) appear in a different order from the definitions. The slot tables give evidence for the order. The original header names and boundaries are uncertain.

**What does a control store at offset `24h`?** In all three DOS games, [DrawLabel](../../src/otdos/label.c) and [DrawField](../../src/otdos/field.c) pass the far pointer there to the text width routine. [DrawRows](../../src/otdos/list.c) uses it as the base of an array, stepping four bytes per row to fetch another far pointer. [CloseDialog](../../src/otdos/dialog.c) frees the text of labels and edit fields. The caller keeps ownership of the row strings and their array.

The [control structure](../../src/otdos/dialog.h) expresses these two uses with a C union. All 11 calls to `SetList` pass an array of string pointers. Naming both members removes a cast and lets the compiler check those calls. The binary establishes the shared offset but cannot tell us whether the original authors wrote a union. Across the three editions the change preserved the code, symbols and linker references in 135 game objects. Each new EXE and map matched the preceding build byte for byte. The [differences from the originals](../decompilation-metrics.md#how-we-found-the-missing-instruction) remain.

In [the file dialogs](../../src/otdos/picker.c), grouping the drive, path and click state in one record gives the stack offsets seen in both retail games. The field positions support this grouping. The original type and field names are unknown. Both filename filters take the standard field argument even though they only inspect the key. The filters use the library versions of `isalpha` and `isdigit`. The drive selector checks the carry flag after DOS interrupt `21h` using Borland's `_FLAGS`.

The retail and demo [travel loops](../../src/otdos/play.c) declare the same path variable. Only the retail versions offer to load a saved game. Excluding the declaration from the demo changed the way Borland optimized the whole function and shortened it by 296 bytes. The demo also stores the exit result twice after the unavailable option. Both instructions appear in the original. All three versions store the last landmark without reading it again.

The [C library](../decompilation-metrics.md#dos-deluxe) matters even when a call instruction has the right size. Six modules use `#undef atoi` to request Borland's actual integer conversion function. The header normally substitutes a call to `atol`. The [store](../../src/otdos/store.c) uses both routines. The [dialog reader](../../src/otdos/dialog.c) and [conversations](../../src/otdos/talk.c) use `_fstrtok`, while the [title](../../src/otdos/title.c) and [animation](../../src/otdos/anim.c) readers call `strtok`.

Several warnings reflect the program's calling conventions. DOS supplies the saved CPU words in a fixed order even though [DiskError](../../src/otdos/critical.c) uses only two of them. The title menu calls [Options](../../src/otdos/options.c) with a single argument. Only an active game supplies the second argument, the party record. Borland also warns about a status assignment in [ShowTitle](../../src/otdos/title.c).

**Why does the score editor keep an unused string?** In [RemoveLegend](../../src/otdos/options.c), 3.0 passes an empty string to `strcpy`. The CD and demo clear the first character of the last name directly. Both still have a zero byte immediately before the ten default names. Deleting the declaration in those editions preserved the code but moved all ten strings one byte earlier and changed all ten pointer values. Calling `strcpy` with a literal empty string preserved the data but added nine bytes of code. The shared declaration explains the layout. We cannot tell whether the authors left that exact declaration behind.

[The event code](../../src/otdos/events.c) keeps two unreachable returns in `SickOx` and `Fracture`. All three executables contain the corresponding return sequences. Deleting them shortened the generated module by 11 bytes. [ExitChoice](../../src/otdos/exitdlg.c) also tests the same button twice. These quirks are included so a reader can compare the behavior with the original game.

Some original behaviors can cause errors. [Talk](../../src/otdos/talk.c) writes a terminator one byte past the requested allocation. [ChooseParty](../../src/otdos/party.c) can examine a choice before the first input arrives. The [ending screens](../../src/otdos/valley.c) assume the music file was found. The save dialog can overrun a 14-byte buffer by one byte with a full 8.3 filename. The travel loop checks the reason for a screen reload before the first assignment, and the hunt can test a choice before the first input. Each case is marked in the source.

### MPW C for Macintosh

The Macintosh CD sources use 71 typedefs, including records, handles and callback types. The [shared definitions](../../src/otmac/application.h) describe the data used by [the game](../../src/otmac/helpers.c) and [its global variables](../../src/otmac/application_data.c). The production code has 26 segment pragmas for 21 application segments and the controls. Several C files contribute to `Main` and `Animator`. The previous arrangement repeated these pragmas 105 times. Grouping routines by segment affects [local calls and jump-table references](mac-code-link.md). The 22 `unused` directives identify unused arguments. The only `opt full` pragma belongs to an [experimental row routine](../../src/otmac/experimental/row_operations.c). The comparison sources add seven pragmas and one typedef.

**Why does the CD build use Link’s `-f`?** The [game header](../../src/otmac/game_state.h) gives several source files tentative definitions of the same variables. The [data file](../../src/otmac/application_data.c) supplies the initial values and the sizes of 57 open arrays. Apple Link takes the largest definition of each variable with `-f`. Removing it produces duplicate definition warnings. The original link command is unknown.

Declaring all 603 variables `extern` removed the warnings without `-f`, but 28 routines changed size and the resource fork grew by 252 bytes. For example, `PktAddFilter` grew from 144 to 156 bytes. Changing just the 57 open arrays to `extern` had no effect on the output. The other variables still needed `-f`. Moving the definitions ahead of the main body of code exposed the array bounds and changed 19 routine sizes. We kept the shared declarations.

We removed `-msg multiple`, which only repeats diagnostics for undefined symbols. With that change and three Toolbox headers moved to their callers, [all three CD builds](../decompilation-metrics.md#what-the-build-reconstructs) still matched every resource. The same 141 bytes of saved file and resource map information differed on each disc.

The [CD game](../../src/otmac/helpers.c) checks two different prices of $5. `tollCents` pays for the road and `ferryCents` pays for the river crossing. The [crossing choices](../../src/otmac/application.h) use half feet, so a depth of 3 allows a wagon to float at 1.5 feet and a depth of 5 allows the ferry at 2.5 feet. The guide takes three sets of clothes. The screen check uses the Apple header’s `envSE30` for machine type 7. The model names are inferred from behavior.

**How do the dialog numbers work?** The [window code](../../src/otmac/helpers.c) translates Macintosh events into [item messages](../../src/otmac/application.h). For example, a mouse press becomes `clickItem`. The dialog replaces the mouse coordinates with the item number and the control's result. On the sign-up screen this tells `SignUp` which occupation the player chose. The message names follow the [diskette source](../../src/otmac12/items.h). They describe the calls we can trace. The original spelling is unknown.

A dialog opens in two steps. The first call returns a style and a resource number. For example, `fullWindowStyle` is `0x010d`. Its low byte selects rectangle 13 in [displayPanels](../../src/otmac/application_data.c), which spans the game window. Its high byte puts the panel at level 1. On the second call the dialog can set up the controls. This is why an `openItem` handler often checks whether the item already has data.

The [1.0](../../src/otmac10/items.h) and [1.2](../../src/otmac12/items.h) trees use the same style names. Look at the difference between [a store warning](../../src/otmac12/buy.c) and [a hunting result](../../src/otmac12/files.c). The warning uses `overlayStyle` to suspend the store while the player reads it. The result uses `centerStyle` to replace the panel in the middle of the screen. Both used to be called `noticeStyle` in their respective files.

### MPW C for the diskettes and demo

The [Rez item lists](../../src/otmac12/about.r) show the rectangles, buttons and text fields used by the [About dialogs](../../src/otmac12/about.c) on diskette 1.2 and demo 1.3. For example, the startup panel has no OK button. A zero-size first item leaves the picture at item 2 and the owner’s name at item 8, where the same routines find them in the About box. These item numbers come from the shipped resources. The names and comments are reconstructed.

Each tree has 107 `typedef` declarations for records, handles and callbacks. Some declarations still repeat across files. None serve as layout assertions.

The [1.0 configuration](../../src/otmac10/config.h) and [1.2 and demo configuration](../../src/otmac12/config.h) each describe the 1,108 bytes in the default `CONF` 1000 resource. A 38-byte header precedes 418 bytes of settings and two 326-byte score tables. The separate 1.0 Oregon Config file uses the same layout. The settings hold eight named journeys. Each score table has room for ten entries. Its third word is 26 in all four files. We have no evidence of what it means, so it keeps the offset name `unknown4`.

The [1.0 journal](../../src/otmac10/journal.h) stores up to 221 characters in a display record. The [1.2 and demo journal](../../src/otmac12/journal.h) has room for 255. Both index every eighth message to find the first visible line when scrolling. Each edition defines its saved journey in one place, including the journal state. The game writes the text buffer separately. Configuration and file handling use the same System 7 `FSSpec` declaration from the [File Manager headers](../../tools/period/disk/headers.awk).

Each tree uses 25 `segment` directives. Several modules contribute to `Main`. The remaining pragmas identify unused parameters in fixed signatures, 25 in 1.0 and 24 in 1.2. There are no local optimization pragmas in these C files. The [assembly notes](mac-diskette.md#why-ten-procedures-still-use-assembly) explain the ten shared routines and the assembler’s instruction choices.

The [journal](../../src/otmac12/message.c) uses names for the 19 string lists, so a reader can distinguish a pace label from a supply name or a trade message. An event byte selects a template. In many entries the next byte packs a wagon slot into the low five bits and another value into the high three. The [wagon record](../../src/otmac12/wagon.h) names quantities by unit. A few unresolved fields still have offset names. For example, we can see the word at byte 12 of a packet change from 2 to 4 between editions. We have no evidence for a more specific name.

In all Mac editions, a train can be active without moving. For example, [the model](../../src/otmac12/model.c) advances the date during a rest at a landmark. A rest or a delay suppresses random events. The [1.0](../../src/otmac10/wagon.h) and [1.2 and demo](../../src/otmac12/wagon.h) headers now give the model and the display code the same flag names. The CD uses the same names in its own tree.

## How much of the code has an explanation?

The table counts functions with at least one comment **inside** the body. The first three rows have a baseline from before the comment review. The diskette trees were added later. New comments can move a function across a length threshold.

| Platform | 50+ lines before | 50+ lines now | 100+ lines now |
| --- | ---: | ---: | ---: |
| Windows 95 | 69/119 | 119/119 | 65/65 |
| Windows 3.1 | 115/120 | 113/113 | 56/56 |
| DOS Deluxe (partial) | — | 56/56 | 23/23 |
| Macintosh CD | 50/106 | 106/106 | 29/29 |
| Macintosh diskette 1.0 | — | 95/95 | 24/24 |
| Macintosh diskette 1.2 and demo 1.3 | — | 99/99 | 24/24 |

Counting comments immediately above a function or inside its body, every definition of ten or more lines now has a comment. The inventory includes 332 for Win95, 334 for Win16, 200 for DOS Deluxe, 597 for Mac CD, 546 for diskette 1.0 and 551 for diskette 1.2 and the demo. The CD review added explanations to 198 definitions, including [score locking](../../src/otmac/config.c), [monochrome row padding](../../src/otmac/dialogs.c) and [how a moving sprite is redrawn](../../src/otmac/animator.c). The number of definitions can differ from the count of linked procedures because of short functions, assembly and shared source files.

The inventory covers implementation files and included fragments, including Mac C comparison models. It omits header-only functions and assembly bodies. A comment can explain only one step of a long method. These numbers measure coverage, leaving the usefulness of individual explanations for human review.

## Repeating the checks

From the repository root, install `tree-sitter` and `tree-sitter-cpp` for the comment inventory. Run the [file comparisons](../../tools/period/README.md#compare-the-results) separately.

```bat
python -B tools/otmatch/check_comments.py --all
python -B tools/otmatch/check_readability.py
python -B tools/otmatch/check_source_trees.py
```
