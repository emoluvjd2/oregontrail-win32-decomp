# Measuring the original game files

A complete match means every byte agrees with [your copy of the game](../src/README.MD#original-inputs). That includes file headers, dates, resource layout, alignment and Borland debug information. Use a fresh output folder for each [period build](../tools/period/README.md). Keep modern comparisons separate. No change to a compiler object or a linked file qualifies.

## Windows 95

The [report generator](../tools/otmatch/gen_decomp_dev_report.py) checks each CD file’s hash, reads the VC4 output and uses the linker map to confirm ownership. Each tracked range must match byte for byte at its original address. Addresses inside instructions and jump tables count. The old manifest’s masks have no effect. The `images` section of [the report](../build/report.json) covers the entire files, including areas outside those ranges.

| Clean VC4 output with the [original dates](../tools/period/README.md#reproduce-the-win95-dates) | Exact ranges | Whole-file differences |
| --- | ---: | --- |
| EXE | 788 / 788 | None, all 3,994,624 bytes match |
| DLL | 69 / 69 | None, all 23,601,152 bytes match |

The staged source produced an EXE and DLL identical to the copies on both the 1996 and 1997 CDs. The [report](../build/report.json) records the original and rebuilt SHA-256 hashes for each file.

The last 116 differences came from [the random events](../src/otwin32/trail/rndevent.cpp). Each of 34 event classes has a table of two methods. When the tables appeared in a different order at `0x00437018`, the addresses in `initevents` changed with them. That accounted for 43 instruction bytes and 73 table bytes. The two tracked ranges starting at `0x00418230` and `0x0041896D` now match, including every pointer.

The Win16 records put the constructors, event handlers and daily queue in `RNDEVENT.CPP`. Compiling these together, with each class next to its handler, lets VC4 produce the original table order. `CopyDefaults` reads the weather and snowfall through the game’s accessors. `DoDelay` compares the requested days with the current stop before updating the wagon. The [queue and window pointer](../src/otwin32/trail/trail_random_events_runtime.cpp) still have their own storage file. Defining them after the message and part name changed 318 bytes of references. These file boundaries and the exact spelling of the C++ are inferred.

VC4’s C++ front end (C1XX) orders the classes by the low twelve bits of the compiler’s internal address for each class. For equal values the later entry comes first. The object lists the tables in reverse order. Observing C1XX during nine trials predicted all 306 positions in its intermediate files. This helps explain why a header change can shift a whole group of tables without changing the methods. It does not tell us which headers the original developers used.

### What the older comparison skipped

The [manifest](../tools/otmatch/functions.vc40-real-cpp.csv) once allowed 10,670 operand ranges covering 42,812 bytes in 794 rows to differ. These were addresses or displacements. The [audit](../tools/otmatch/audit-function-masks.ps1) can still read them from the `historical_mask` column. They have no effect on the measurements above. A separate run of the [PowerShell range checker](../tools/otmatch/match-functions.ps1) compared all 857 original addresses with no bytes skipped and confirmed all 857 matches.

### What changed in the link

- The older Win95 scripts changed the visibility of two compiler-generated symbols, reordered sections in an event object, rearranged imports and replaced timestamps. They also used explicit lists to select 198 Windows imports and 100 runtime symbols for the EXE and 21 imports for the DLL. Those scripts have been retired. The old 857/857 comparison describes their corrected output.
- [The current build](../tools/period/win32/build.cmd) gives LINK the original compiler objects, native import libraries and resources. The names `itoa` and `strlwr` resolve through VC4’s standard libraries. The link no longer filters the runtime library, forces the three runtime symbols from `utility_stubs.cpp` or supplies import lists. Both import tables match with a [period runtime](../tools/period/README.md#windows) for the linker itself.
- LINK now uses the [object list](../tools/period/win32/sources.txt) and the order of the methods in the source. The earlier `/ORDER` file once named 386 functions. Its final 16 names and 33 module entries are gone. The linker receives no function placement instructions. The object order and the division into 85 files remain reconstruction choices.
- [OREGON.CPP](../src/otwin16/oregon.cpp) places the window procedure after the options and before the startup functions. Following that sequence and keeping the [first store and sound flags](../src/otwin32/app/window_state.cpp) together after the startup module restored the addresses of the shared data. Putting those two flags in the startup file itself moved seven symbols.
- In [RNDEVENT.CPP](../src/otwin16/rndevent.cpp), `DoDelay` follows the constructor and comes before `CopyDefaults`. In the [Win95 version](../src/otwin32/trail/rndevent.cpp), the constructor reads the resource as bytes and the dialog and journal ask for the finished text in the appropriate voice. With the methods in Win16 order, VC4 reproduces the 35 virtual tables, 11,709 bytes of code and 1,010 relocations for this object.

### How the source groups were tested

These tests describe intermediate builds. An entry or placement below refers to a directive in the former order file.

- Following the method order recorded by Borland brought all 17 [river animation methods](../src/otwin32/river/river.cpp) and all six [map methods](../src/otwin32/trail/trvbox.cpp) back together in their respective files. Together with the rafting, travel, trade and audio changes, this initially replaced 41 individual entries with five module entries. The exact Win95 files establish that VC4 accepts this grouping, but leave the original file boundaries uncertain.
- The Win16 records place the hunt in [HUNTING.CPP](../src/otwin16/hunting.cpp). Following its method order let us replace 17 small Win95 files with four. VC4 compiles the [animal list](../src/otwin32/hunt/hunt_animals.cpp), [animation and shots](../src/otwin32/hunt/hunting.cpp) and [dialog setup and painting](../src/otwin32/hunt/huntdlg.cpp) as groups. The [dialog callback](../src/otwin32/hunt/init_hunt_dialog_callback.cpp) still has its own entry because it uses the Windows headers with `STRICT`, which gives the window handle a distinct type. At that stage the order file listed three groups and one function in place of one group and 17 functions. The four-file split is a reconstruction choice.
- [Party setup on Win16](../src/otwin16/whoami.cpp) gives the order of five functions. In Win95 the [main callback](../src/otwin32/app/whoamidlg.cpp) still compiles separately. The [other four](../src/otwin32/app/whoami.cpp) share a file and use the same rectangle calculations as Win16. Both files use `/GX` for exception handling. The occupation dialog no longer needs `/Ow`. All 14 measured ranges, including compiler cleanup code, match. Compiling all five together changed the callback in our tests.
- [Win16 travel](../src/otwin16/travel.cpp) places the button dispatcher between the main dialog procedure and its setup routine. Following that sequence in [traveldlg.cpp](../src/otwin32/trail/traveldlg.cpp) keeps the three [button drawing methods](../src/otwin32/trail/travel_buttons.cpp) together without ordering the dispatcher twice. The [commands](../src/otwin32/trail/travel_commands.cpp), [route decisions](../src/otwin32/trail/travel_route.cpp) and [status updates](../src/otwin32/trail/travel.cpp) follow the same source evidence.
- The [Win16 main window](../src/otwin16/oregon.cpp) gives the order of the display checks, palette, menu and startup functions. We grouped 13 Win95 files into four for [window transitions](../src/otwin32/app/window_transition.cpp), [palette and frame setup](../src/otwin32/app/window_setup.cpp), [painting and menus](../src/otwin32/app/main_window.cpp) and [options](../src/otwin32/app/window_options.cpp). Putting `find_prev_wnd` before `WinMain` as in Win16 lets the linker place both with a single [startup module](../src/otwin32/app/winmain.cpp) entry. These changes removed ten entries.
- [TRVBOX.CPP on Win16](../src/otwin16/trvbox.cpp) puts the landmark panel, map and animated wagon in that order. The [Win95 file](../src/otwin32/trail/trvbox.cpp) follows the same sequence for 25 methods. These had been spread over 16 files and part of [the travel commands](../src/otwin32/trail/travel_commands.cpp). One module entry replaces 18 placements. Both the EXE and DLL still match on the 1996 and 1997 CDs.
- The [Win16 animation module](../src/otwin16/animate.cpp) records three `Image` methods followed by seven `AnimationObject` methods. In [Win95](../src/otwin32/graphics/animate.cpp) those ten methods now compile together. Both classes use the same palette initialization. `CopyObject` declares the clipped dimensions and buffer pointers where it first needs them, following the Win16 records. This let us replace six function names and a module with one `animate.obj` entry. The [three pixel loops](recovery/win95-sprite-loops-2026-12-14.md) are unchanged.
- [USERMSG.CPP](../src/otwin16/usermsg.cpp) first builds a [supply list](../src/otwin32/trail/supply.cpp), then [checks it and loads the wagon](../src/otwin32/trail/wagon_load.cpp), [removes losses](../src/otwin32/trail/wagon_loss.cpp) and [checks capacity and prepares messages](../src/otwin32/trail/usermsg.cpp). With `AddToWagon` alone in a file, VC4 generated 554 bytes in place of 551. The EXE differed in 354 bytes including relocations. Compiling `SomethingThere` immediately before it restored all 581 bytes and 19 relocations for the pair. The whole EXE then matched.
- [USERGAME.CPP on Win16](../src/otwin16/usergame.cpp) records the calendar, save identifiers, wagon weight, party setup and daily travel in that order. On Win95 the [calendar](../src/otwin32/trail/simtime.cpp), [two weight methods](../src/otwin32/trail/wagon.cpp) and [party and travel methods](../src/otwin32/trail/usergame.cpp) now follow the same sequence. This removed eight more individual entries, leaving 59 at that stage. Combining all twelve early methods in one file changed the weight calculation from 93 to 98 bytes. That moved the following method by 16 bytes. Keeping the weight code separate preserves both files in full.
- Putting the [shared message](../src/otwin32/trail/trail_state_initializers.cpp) at the end of the game file placed it eight bytes earlier in memory and changed 107 bytes. Combining all the supply and message routines in Win16 order let us omit every order entry after the event handlers. It still changed 599 bytes, including instructions in `AddToWagon` and `TakeFromWagon`. The separate files reflect the results of these compiler tests. We do not know the original Win95 file boundaries.
- In [OTCTRL.CPP](../src/otwin16/otctrl.cpp), Borland lists the panel drawing, loading and construction methods before the six bitmap methods. Using that order in [Win95](../src/otwin32/graphics/otctrl.cpp) replaces six placements with one. The constructor clears its rectangle with `memset`. The signed bitmap overload remains after the loader.
- [OREGON.CPP](../src/otwin16/oregon.cpp) places the save prompt after the hunt results and the hunt summary before the help and save checks. Combining the [two dialogs](../src/otwin32/app/game_dialogs.cpp) and grouping the [window methods](../src/otwin32/app/window_transition.cpp) removes another two placements. Putting the message loop in the same file changed the instructions VC4 used for calls to Windows.
- Following [DEATH.CPP](../src/otwin16/death.cpp) brought the [death notice and epitaph editor](../src/otwin32/trail/death.cpp) together. Both own bitmaps during dialog setup. VC4 with `/GX` generated the original cleanup code for both. A single module placement replaces the two callbacks.
- [WELCOME.CPP](../src/otwin16/welcome.cpp) puts the callback before the dialog setup. [The Win95 version](../src/otwin32/app/welcome.cpp) now follows the same order and names the five blocks of text in dialog 212. Both methods match with the full Windows headers and `/GX`. Adding `/Ow` in this arrangement changed 47 instruction bytes and a relocation. One module placement replaces the two function entries, leaving 50 entries at that stage.
- The [river help](../src/otwin32/river/river_method.cpp) and [Willamette arrival](../src/otwin32/trail/willvall.cpp) dialogs were the last two files built with `/Ow`, which tells VC4 to allow for different functions accessing the same storage through different names. The [Win16 travel dialogs](../src/otwin16/trvdlg.cpp) and [WILLVALL.CPP](../src/otwin16/willvall.cpp) show how to lay out these windows with ordinary rectangles. With [shared rectangle calculations](../src/otwin32/app/window_rect.h) and named controls, both callbacks and all five cleanup routines match under `/O2 /GX`. Keeping the paint device context local to the help dialog’s paint handler let VC4 compile the choice and help dialogs together in Win16 order. The two files that previously supplied the button drawing and setup code are now part of the dialog source.
- The [main window constructor and destructor](../src/otwin32/app/window_lifetime.cpp) follow each other in [OREGON.CPP](../src/otwin16/oregon.cpp). Compiling them together with the full Windows headers removed two platform macros and let us replace the two names with one module, leaving 49 order entries at that stage. Combining the [message handler](../src/otwin32/app/application_message_dispatch.cpp) with them changed two instruction bytes in the hunt results path. VC4 swapped the registers it used to add fresh meat to the wagon’s existing food.
- The call to `Window::Show` illustrates why the whole file matters. VC4 with `/Ob2` inlines the call and emits an 18-byte standalone method in the object. LINK discards that method. With an explicit `inline` definition before the constructor and ordinary `/O2 /GX`, the object lacked the standalone method and its one relocation. Every byte of the final EXE matched except the byte at file offset `0x248`. The virtual size of the relocation section fell from `0x6A36` to `0x6A34`, even though the relocation table itself stayed at `0x41C0` bytes. We also tried 44 variations under `/O2 /GX`, including an in-class definition like the one in [OREGON.H](../src/otwin16/oregon.h). None preserved both the constructor and the separate copy of `Show`. The current Win95 build keeps `/Ob2` for this module. We do not know whether the original project chose it per file.
- All [131 size and offset checks](recovery/win95-layout-checks.md) have been removed. The [sprite renderer](../src/otwin32/graphics/animate.cpp) no longer needs a section directive. The remaining 15 pragma pairs control structure packing. The Win16 source records support a flag for the first store visit. Its placement as a private static member of `MainWindow` in the Win95 reconstruction is inferred.

### Why the dates count

The DLL’s 531 resource directories date to 03:08:29 UTC on March 10, 1996. Its PE header is exactly one minute later. The EXE’s 443 resource directories date to 21:52:41 UTC on April 5, 1996. Its export directory follows at 21:52:59 and its PE header at 21:53:00.

REA and the kit’s disassembler show two choices in VC4 LINK 3.00.5270. At `0042AA69` LINK reads its clock or writes all ones if `/Brepro` is set. The librarian makes the same choice at `0041323B` for the export object. CVTRES chooses at `028F14DE` for the resource directories. The kit rejected `/timestamp:0` and `/Brepro:0`. Changing the file dates from 1993 to 2033 left CVTRES and LIB output unchanged within a second. Repeating the test five seconds later advanced the embedded dates by five seconds.

[Preparation](../tools/period/win32/resources.c) records five times as private inputs. The [clock launcher](../tools/period/win32/clock.c) supplies the resource copy’s time to CVTRES, the PE header time to LINK and the export directory time to the child librarian. Using LINK’s own `/DEF` step matters. Passing an already built export object on the command line put the game description before the runtime’s day and month names, moving other data and the instructions that reference it.

Two clean builds, including a fresh copy of the staged source, used only prepared inputs with the disc path disabled. Both produced the CD hashes. All 977 timestamps agree. Advancing only the temporary DLL resource file’s date by one second changed one byte in each of its 531 resource directory timestamps and nothing else. Using the ordinary Windows clock instead changed 1,780 EXE bytes and 2,128 DLL bytes, all inside timestamp fields. Those counts can vary with the clock. The [report](../build/report.json) checks the dates at their original offsets and includes them in the full-file comparison.

Those tests supplied the dates through Wine on Linux. The [clock launcher](../tools/period/win32/clock.c) has since replaced it. The build then runs entirely on Windows 11 and still produces both CD hashes. CVTRES imports its clock from Windows’ own `CRTDLL.DLL`, which calls `KERNELBASE.DLL` directly, while LINK goes through `KERNEL32.DLL`. The launcher redirects the date functions in both.

To check which tool supplied each date, we advanced the five clock readings by different amounts in a private copy of the inputs and rebuilt from source. The only differences were one byte in each of the 977 date fields. The files from this test fail the whole-file comparison, as expected.

| Clock input | Change in seconds | Fields that changed by exactly that amount |
| --- | ---: | --- |
| EXE resource copy’s modification date | +1 | All 443 EXE resource directories |
| EXE link time | +2 | EXE file header |
| DLL resource copy’s modification date | +3 | All 531 DLL resource directories |
| DLL link time | +4 | DLL file header |
| EXE librarian time | +5 | EXE export directory |

## Windows 3.1

**Both Windows 3.1 files match the [CD hashes](#cd-hashes) in full.** The [period build](../tools/period/README.md#compare-the-results) produces a 4,624,766-byte `OREGON.EXE` and a 23,676,416-byte `OREGONSP.DLL`. The Borland tools generate the debug records from source, with no edits to the compiler objects or linked files.

The first 4,119,552 bytes of `OREGON.EXE` include all 545 functions, 420 resources and the records that tell Windows how to load the program. The last **505,214 bytes** contain Borland’s debug information. This is where the CD preserves variable names, the source lines on which they were defined and the types of values they held.

### Which compiler and operating system?

The evidence points to **Borland C++ 3.1**. The CD records 114 uses of eight Borland headers dated June 10, 1992 at 03:10. The [DOS IDE project](../tools/period/win16/ide.c) builds the [33 game modules](../tools/period/win16/modules.txt) for Windows with the large memory model, 386 instructions, byte alignment, optimization off and full debug and browser information. The browser records let a developer look up where a name was defined. The [date helper](../tools/period/win16/dates.c) sets the [recorded file times](../tools/otmatch/win16/bc31-source-dates.csv) on private copies of the project and SDK files before compilation. There are 279 project references and 114 SDK references. The host and DOSBox-X need to agree on local time and daylight saving rules.

**The original build host is unknown.** Windows 3.1 was the target. Borland supported batch builds in both the [DOS IDE](https://bitsavers.trailing-edge.com/pdf/borland/borland_C%2B%2B/Borland_C%2B%2B_Version_3.1_Users_Guide_1992.pdf#page=31) and the [Windows IDE](https://bitsavers.trailing-edge.com/pdf/borland/borland_C%2B%2B/Borland_C%2B%2B_Version_3.1_Users_Guide_1992.pdf#page=48). REA shows that both integrated linkers and TLINK 5.1 write the same default debug format, 3.10. The table gives decimal segment numbers and hexadecimal offsets inside the tools.

| Linker | Writes the Borland signature | Sets the default version | Tests for the older format |
| --- | --- | --- | --- |
| DOS IDE (BC) | `192:76B1` | `192:76B5` | `192:76B8` |
| Windows IDE (BCW) | `215:76D2` | `215:76D6` | `215:76D9` |
| TLINK 5.1 | `1:8724` | `1:8728` | `1:872B` |

The DLL has no comparable debug section. Its startup code matches the 1992 library. The [DLL build](../tools/period/win16/build.cmd) uses Borland 5 BCC, TLINK 5.1 and Borland 5 RLINK. The match establishes that this combination works. The original DLL compiler remains uncertain.

### What still differs in the debug information?

**Every debug byte matches with the DOS IDE.** Independent clean builds from the 1995, 1996 and 1997 inputs reproduced both complete Windows 3.1 files. The standalone compiler, BCC, adds a lowercase spelling of each of the 33 uppercase source filenames. The BCC comparison found 28,165 differing positions including 371 extra bytes. Changing case, quoting the names, using wildcards and passing a response file all gave lowercase names in ten BCC tests. Linking the DOS IDE objects separately with TLINK 5.1 and binding the resources reproduced the IDE’s output in a controlled comparison.

In an earlier build, we compared DOS `BC /b` with Windows `BCW /b` under [OTVDM](https://github.com/otya128/winevdm/releases/tag/v0.9.0) and Wine. Twenty-eight objects were identical. In the other five only the dates for `CONSTANTS.H` differed. That spelling exceeds the DOS eight-character limit. The Windows test recorded an invalid date for it. The DOS test and the CD record July 1, 1993 for both spellings of [the header](../src/otwin16/constant.h). Handling that filename depends on the filesystem, so this result cannot rule out the Windows IDE on a period machine.

### How many declarations are involved?

The Win16 source uses `extern` for **36 distinct names**. A shared header can declare several names in one place. The CD establishes the symbol names and types. The placement and wording of the original declarations are inferred.

| Names | Purpose | Evidence from the CD |
| ---: | --- | --- |
| 25 | Share variables, including two constant event bounds, across modules | Each has one public definition and other modules refer to the same storage. |
| 9 | Give selected functions C linkage with `extern "C"` | [RNDEVENT](../src/otwin16/rndevent.h) has seven C names alongside 99 C++ names. [USERGAME](../src/otwin16/usergame.h) has two alongside 35. |
| 2 | Import the Windows selector constants | Both use the same far pointer to an unsigned word and refer to KERNEL by ordinal. |

For example, [NewGame](../src/otwin16/usergame.cpp) clears all events from `firstevent` to `lastevent`. The debugger records each bound twice, once as a file constant and once as a public word. Both records point back to the same [source definition](../src/otwin16/rndevent.cpp#L25-L26). The values 1 and 34 occur at offsets 448 and 450 in data segment 35. Declaring them as `extern const int` in [the event header](../src/otwin16/rndevent.h) lets other modules read those two words while the definitions retain their original source lines.

The compiler needs to generate C names for those nine functions while preserving the C++ names in the same files. The [Borland C++ 3.1 Programmer’s Guide](https://bitsavers.org/pdf/borland/borland_C%2B%2B/Borland_C%2B%2B_Version_3.1_Programmers_Guide_1992.pdf#page=47) describes language linkage for individual functions and groups. A C calling convention alone still left encoded parameter lists on the C++ names in our tests.

### How the graphics code crosses a segment boundary

A Win16 address has a selector and an offset within a 64 KiB segment. A background image can span several segments. In [ANIMATE.CPP](../src/otwin16/animate.cpp), the scanline copy needs the step to add to the selector when the offset wraps. Borland also needs the corresponding shift when it indexes a huge pointer.

```cpp
extern LPWORD PASCAL __AHINCR, PASCAL __AHSHIFT;
```

The stock Borland `IMPORT.LIB` supplies KERNEL ordinals 114 and 113 respectively. The code takes the offset of the imported symbol to get the step. It never reads through the pointer. Borland lists the shift first in its object, putting the imports at public indexes 128 and 129 in the order on the CD. Both use type 9,900. No custom import library is needed.

A class member cannot replace the global shift declaration. REA found that the compiler searches the global table directly for the shift it generates during pointer arithmetic. The lookup starts at `36:192B` in BCC, `127:1981` in BC and `183:1981` in BCW. A class member gave the explicit reference a different name from the implicit one, so the linker kept two symbols.

### Comparing the Borland types

An earlier direct build represented shared variables as static class members and the selectors as procedures. Its program bytes matched but its EXE was 3,427 bytes longer. The following counts describe **that earlier build**. The [historical object conversion](#borland-debug-records) used a different source layout and had a different excess.

| Source of extra debug data | Extra bytes |
| --- | ---: |
| Shared variables represented by 69 additional class declarations across the modules, including their members, names and browser records | 3,354 |
| Nine longer C++ function names | 30 |
| Two procedure types, an extra public symbol and associated names for the selector imports | 43 |
| **Total** | **3,427** |

Restoring the declarations removed all 3,427 extra bytes. In the first trial with the new headers, all 10,815 definitions and 416 class member lists matched, but 836 bytes still differed. Eight of the 9,792 type signatures were out of order. Moving a type can change the numeric index held by many other records. The [media declarations](../src/otwin16/oregon.h), [event declarations](../src/otwin16/rndevent.h) and [game declarations](../src/otwin16/usergame.h) provide examples where order matters.

Making the store’s price array, `basecosts`, visible to every file including [USERGAME.H](../src/otwin16/usergame.h) initially changed how the [Guide Book dialog](../src/otwin16/gb.cpp) dispatched button commands. The dialog grew by four bytes even though all 9,792 type positions matched. Making the corresponding [inline price calculation](../src/otwin16/landmark.h) visible too restored the original instructions. The final source needs no project switches to control these declarations.

| Records in the matching DOS IDE build | Identical to CD |
| --- | ---: |
| Statements by module, filename, line and code offset | 12,185 |
| File symbols at their original module positions | 9,632 |
| Definitions including file and line | 10,815 |
| Type signatures at their original module positions | 9,792 |
| Class member lists | 416 |
| Method records including public symbol indexes | 3,887 |
| Public records including name and type indexes | 1,009 |
| Imported DLLs and ordinals at their public indexes | 173 |
| Module, filename and modification date | 393 |

### Which declaration does the debugger use?

Borland sometimes records the same type several times. For example, the occupation name and each party member’s name both use arrays of 15 characters. In `INTRO`, the game’s two-dimensional array of names refers to the second copy of that array type. Pointing it to the first would leave every type signature unchanged.

The [type checker](../tools/otmatch/win16/check_bc31_types.py) follows each reference by module, signature and occurrence. It checks 13,866 symbol references, 11,446 member references and 13,156 references from other types. The [EXE checker](../tools/otmatch/win16/check_bc31_link.py) also checks the actual indexes, compares function bodies at their original addresses and looks up definition names on the recorded lines of the staged source. No directive resets the line counter. Neither check can recover the original whitespace or comments.

Run the [whole-file comparison](../tools/period/README.md#compare-the-results) after a fresh build. For more detail, keep the staged files beside the EXE and run both checks with `--period`. Supply `--original` with the path to the CD’s `OTWIN/OREGON.EXE` if needed.

```bat
python -B tools/otmatch/win16/check_bc31_link.py a/period/win16/exe/OREGON.EXE --period
python -B tools/otmatch/win16/check_bc31_types.py a/period/win16/exe/OREGON.EXE --period --self-test
```

### Is there a hidden debug setting?

REA identified several options that Borland’s short help omits. None of the tested settings restored the individual names, types and source locations in the earlier class-based build. The compiler had already written the extra classes into its objects before the linker saw them.

| Test | What changed |
| --- | --- |
| DOS and Windows IDE keys 270, 271 and 4020 | These control full debugging, line numbers and browser information. Each test REA located compares the corresponding setting with zero. Changing the debug and browser values from 1 to 255 in both IDEs left the linked files unchanged. Disabling the browser removed all definition locations and kept the classes. |
| BCC `-v -R` | Enables full debug and browser records. Adding `-vi` after `-v` changed code in all four modules tested. Using `-y -R` without `-v` lost type and class records. The option dispatcher is at `38:0598`. |
| BCC `-Fc` and `-Fm` | These options produced shared definitions in C tests. In C++ mode the check at `22:3678` skips that path. Each module would allocate its own definition. At `22:32CC` a prior external declaration changes the linkage of a C++ constant. |
| TLINK 5.1 `/v`, `/V` and `/Z2` | Lowercase `/v` enables debugging. Uppercase `/V` merges types across modules but kept all 485 classes in the earlier trial. Suffixes `/Vt` and `/Vxyz` gave the same result. The `/Z2` option wrote the older 2.09 format. |

The compilers also explain the missing source locations when the event bounds were static class members. For a qualified definition the compiler updates an existing symbol and skips the assignments of file index and line number. The branch is at `155:3866` in BC, `160:3822` in BCW and `22:3722` in BCC. The debug writer omits the line for a zero file index. Reordering the inputs to TLINK cannot restore it.

### An IDE setting that changes the selector references

One undocumented setting changed how Borland described an automatically generated `__AHSHIFT`. With project key 254 set to 1, the DOS IDE produced the two additive loader records seen on the CD. The shift still had a procedure type returning a signed word. The CD describes a pointer. Changing this option across the project also changed the type of the structure copy routine `F_SCOPY@` in 13 modules.

REA located the choice between ordinary and loader-resolved offsets at `147:0C72` in BC, `144:0CE4` in BCW and `67:0BDB` in BCC. TLINK at `1:B92E` tests the reference kind in the compiler object. Four runtime references to KERNEL ordinal 113 on the CD are chained, while both game references are additive.

PRJCFG and PRJ2MAK printed `-F` for key 254. BCC rejected that switch on the command line, in a response file and in the generated configuration. All 31 projects in the Borland 3.1 kit set the key to zero. The [project generator](../tools/period/win16/ide.c) leaves it at the default. The explicit global declaration supplies the required type and offset behavior.

## DOS Deluxe

**All three [DOS builds](../src/otdos/README.md#what-matches-so-far) now link.** All the game code matches. The complete files match with the [rebuilt Genus libraries](../src/genus/README.md) and [differ with the older kit](#linking-with-all-five-libraries). The table below measures the game code before linking. The original Borland overlay directory lists public function entry positions. A private function may have no entry of its own. The total byte counts below exclude resident modules. They measure coverage of the overlay code, which is only part of the executable.

| Edition | Original entries | Entries compiled | Positions agreeing | Compiled bytes / original overlay bytes | Raw differences |
| --- | ---: | ---: | ---: | ---: | ---: |
| 3.0 | 241 | 241 | 241 | 115,918 / 115,918 | 12,575 |
| 3.0.1 | 244 | 244 | 244 | 116,339 / 116,339 | 12,755 |
| Demo | 224 | 224 | 224 | 98,965 / 98,965 | 10,398 |

The clean builds used [Borland C++ 3.1 in the large memory model](../tools/period/dos/compile.bat) with overlay support. The CD also uses Turbo Assembler 3.1 for the [sprite overlay](../src/otdos/sprite.asm). [Tests with two Borland releases](#which-borland-compiler-fits-dos-deluxe) favor 3.1 for the game code. We have no original project file to establish the precise tool versions. Builds with previously prepared data required no access to the original EXE. The guided CD build, which prepares its own data from the EXE, produced the same code, data and linker references in all 47 game objects. Compiler records can still have different source timestamps.

The 44 diskette, 45 CD and 40 demo overlays with code all have source. The CD also has an empty overlay in directory row 138. [PlayGame and its helpers](../src/otdos/play.c) compile to 13,685 bytes in each retail game and 13,696 in the demo. The demo returns to the menu when the party leaves Fort Kearney. The [hunting overlay](../src/otdos/hunt.c) has 13 entries. Its 10,321 bytes on diskette and in the demo include the drawing code. The CD moves the drawing loops into their own overlay and has 9,245 bytes here. A shot can move three steps per timer tick on diskette and two in the later versions.

### How we found the missing instruction

The scroll-bar routine [TrackThumb](../src/otdos/list.c) was two bytes short for a long time. The answer was one unused line:

```c
rows = VISIBLE_ROWS(list);
```

[TrackArrow](../src/otdos/list.c) starts the same way and uses the count. `TrackThumb` never does. Borland removes the unused division but keeps the `XOR DX,DX` that prepared for it. With this line, `TrackThumb` is 315 bytes and all three DOS editions match.

Changing the whole function had failed many thousands of times. This time we compiled about 9,800 small random functions and looked only for an unused `XOR DX,DX`. Five had one. Reducing those cases showed that DX had to be set and discarded before the first mouse call. We then tried short statements at that point in the real function.

Other unused values also match, such as `list->limit - VISIBLE_ROWS(list)`. The bytes cannot tell us which one the author wrote. We chose the line that `TrackArrow` already has.

### Earlier tests of the scroll bar

These notes describe the source before that fix. They record what we ruled out.

In all three originals, [TrackThumb](../src/otdos/list.c) starts at offset `09C3` in overlay 102. The previous hit test, `InsideTrack`, leaves the click's vertical coordinate in DX. At `09CD` the game clears DX before hiding the cursor. The compiled C leaves the coordinate there. This is the only place where the game clears DX immediately before setting up the argument to `grDisplayMouse`. The diskette and CD overlays each contain 66 calls to hide the pointer and 69 to show it. The demo has 55 and 58 respectively.

In the [1992 Graphics header](https://discmaster.textfiles.com/view/20189/2015-02-12.fidonet.org.ua.tar/fidonet.org.ua/pub/sources/pcxt501c.arj/INCLUDE/GRLIB.H), `grDisplayMouse` takes one `int`. The [Kernel header](https://discmaster.textfiles.com/view/20189/2015-02-12.fidonet.org.ua.tar/fidonet.org.ua/pub/sources/pcxt501c.arj/INCLUDE/GXLIB.H) defines the two values it uses. `grHIDE` expands to `gxFALSE` (0) and `grSHOW` to `gxTRUE` (1). Neither argument requires a 32-bit conversion. The vendor's `GREVENTS.C` example distinguishes displaying the pointer from tracking its movement.

The Genus mouse code starts in software cursor mode. It reads the show or hide instruction from the stack. The next position read replaces DX. In the alternate driver mode, the difference reaches interrupt `33h`. [Hide cursor](https://fd.lod.bz/rbil/interrup/io_mouse/330002.html) takes its command in AX and [read position](https://fd.lod.bz/rbil/interrup/io_mouse/330003.html) returns the row in DX. Neither lists DX as an input.

In each original, 16 instructions that clear DX reach a call without another instruction first reading or changing DX in the same straight-line sequence. Fourteen feed Borland's long multiplication helper and one feeds its long left shift. Those helpers use DX as part of a 32-bit number. The remaining case is this cursor call. The cursor routine removes one 16-bit argument from the stack on return. We found no evidence of a second argument.

An isolated CPU test ran the hit test and drag loop with the original Genus cursor and position routines. We supplied mouse positions and events and recorded the drawing calls. The two versions agreed on thumb positions, redraws and the final scroll request in 4,275 paired trials per edition. These covered visible and hidden software cursors and a simulated driver. The driver saw different incoming DX values at hide and at the first position read after it. This test did not run a complete game or a physical mouse driver.

The compiled C is two bytes shorter. Borland discards an initial value for the thumb position before its first use. We tried 38 forms of the initialization and mouse call under 29 optimizer settings, including a long zero narrowed to a word, chained assignments and a local used for cursor visibility. None reproduced the original opening instructions. Ten later entries move by two bytes.

We also tried keeping the mouse release and the decision to stop dragging in separate variables. None of the 256 Borland 3.1 trials generated the missing instruction at the start. In a separate set of 256 trials we varied how the vertical position and cursor argument were stored. Twenty emitted the clear, but followed it with a test and a conditional jump absent from the original. We kept the simpler drag loop.

#### How much of the list code differs?

The linked overlay differs at **3,004 byte positions** in each edition. To see why, we compared instructions separately at the 18 entry points from each file’s jump table. We paired instructions by operation, size and register operands within each function, then compared their actual bytes. Each original has 2,134 instructions. Each rebuild has 2,133. Only `XOR DX,DX` at `09CD` has no partner.

| Instruction comparison per edition | Count |
| --- | ---: |
| Identical bytes at corresponding instructions | 1,996 |
| Different far call addresses | 65 |
| Different data addresses | 43 |
| Different distances to local functions | 29 |

Each of the 40 local calls reaches the same function in both files. For example, `RefreshList` moves two bytes earlier. Its calls to `DrawList` and `UpdateList` still reach offsets `0000` and `0161`, so both call distances are two bytes shorter. The 73 far calls have the same relocation order. In each retail original all 73 targets agree with calls from other overlays. In the demo 66 have that cross-check. Its seven calls to `grGetMousePos` occur only in the list. They all reach the 70-byte routine at offset `09EC` within resident row 34, which reads both coordinates and returns with `RETF 8`.

This comparison explains the effect of moving ten functions. It does not change either file or reduce the difference count. We also tried varying the cursor argument, the button flags and how the code updates the thumb position at each end of the track. None of these Borland trials reproduced the first 16 bytes of `TrackThumb`.

#### Testing the C source for the drag loop

Sending the compiler output through Turbo Assembler 3.1 with `BCC -B` moves the start of `TrackThumb` one byte later, to `09C4`, and still omits the instruction. The resulting module is 5,462 bytes long, one byte closer to the original size but already misaligned before the drag begins. Varying the type of the loop flag and testing it at the beginning or end of the loop also failed to produce the missing instruction. The build still uses Borland's direct object writer.

We also compiled the full list module with the Borland 3.1 DOS IDE. With equivalent optimization settings, its 5,461 bytes of code matched the command-line compiler. Both compilers gave the same code for 57 additional source forms with `-Oa` on and off. Across 1,929 command-line and 114 IDE samples covering 137 source forms, none produced the 315-byte function or the early DX clear. These were object comparisons. The standalone IDE project lacked the game entry point and graphics library.

The game code in each edition has just two adjacent clears of DX and AX in that order. One is in `TrackThumb`. The other is at offset `0577` in [FieldText](../src/otdos/field.c), where it returns a null far pointer. Another 220 Borland samples tested pointer and long conversions and chained initializations. Four had the right length, but five or six of their first 15 bytes differed. None reproduced the opening instructions.

We also tried using one local variable for several parts of the drag. None of 864 variations produced the original opening. In a separate test of 160 variations under five optimizer settings, 144 of 800 compilations cleared DX after DI. Those builds pushed DX as the mouse argument. The game clears AX and pushes AX instead. We kept the simpler C and still count the two missing bytes.

[TrackArrow](../src/otdos/list.c) saves the return value of `grGetMousePos`. We tried the same pattern during a thumb drag, reusing a local for the button state from the next input event. Across 48 variants and five optimizer settings, no opening matched. The current function still ignores the return value and uses the coordinates written by the call. Another 269 trials covered argument conversions, chained assignments and initial values for the input record. None gave a 315-byte routine.

Grouping initialization and the cursor call in a `for` loop also tested whether the optimizer treats them differently. Of 48 source forms built with and without `-Oa`, twelve of the 96 results had the original length. All still lacked the initial DX clear.

We tested hiding the pointer on the first pass through the loop, then keeping it hidden until release. None of the 96 C variants under four optimizer settings matched the opening. Keeping separate variables for cursor visibility and drag state gave 36 functions of the right length in 608 compilations. All 36 still omitted the initial DX clear. In 1,200 further compilations we varied how a 32-bit visibility value became the 16-bit mouse argument. In 60 of them Borland cleared AX and sign-extended it into DX with `CWD` before pushing AX. That sequence sets the same two registers to zero but takes one byte less than the game's two clears.

A further 148 C forms tested a separate result variable and conditions before hiding the cursor. In 444 compilations, 84 cleared DX but kept an extra test or branch. Another 96 forms used button flags, coordinates or status values to choose whether to display the cursor. Four of 384 compilations produced 315 bytes. None of the 828 results reproduced the opening instructions.

A separate set of 48 compilations used the complete list module. We varied the initial thumb position and the cursor argument, including a named visibility constant and a local of that enum type. We tried Borland’s register reload setting (`-Z` and `-Z-`), short enums (`-b-`), line numbers (`-y`) and debug information (`-v`). Thirty builds gave a 313-byte routine and 18 gave 337 bytes. None emitted the extra DX clear.

We also tested a local variable for the top of the scroll track, where the thumb position is zero. All 44 variants kept the extra value on the stack. We then tried 48 ways to declare or initialize the loop flag and thumb position together. All 48 produced the same 313 bytes as the control and omitted the DX clear.

#### Can a compiler option explain the two bytes?

The right length can hide a different error. With `-O2 -O-p -Og`, the unmodified [list module](../src/otdos/list.c) reached the original 5,463 bytes. But Borland still made `TrackThumb` two bytes short, so `ScrollToThumb` and `PositionThumb` both started two bytes early. Across 108 full-module builds testing optimizer settings, loop conditions and initial values, 17 had the right length and five also matched all 18 entry offsets. None matched the first 16 bytes of `TrackThumb` in any edition.

The order of the switches matters. [Borland’s guide](https://bitsavers.trailing-edge.com/pdf/borland/borland_C%2B%2B/Borland_C%2B%2B_Version_3.1_Users_Guide_1992.pdf#page=107) describes copy propagation and moving calculations out of loops as separate optimizations. In the DOS compiler, REA traced both switches to the same code in segment 38 of `BCC.EXE`, offset `0CF3`. Turning either off also disables global common subexpression elimination. After `-O2`, adding any one of `-O-p`, `-O-m` or `-O-g` produced the same 5,561 bytes of code and all 154 of the same linker references. A subsequent `-Og` turns the shared setting back on.

We held the source fixed for a separate test of 586 compiler invocations. We tried all 512 combinations of `-O-b`, `-O-p`, `-O-m`, `-O-l`, `-O-v`, `-O-g`, `-O-e`, `-Oa` and `-Z-` after `-O2`, plus 74 checks including the order of the switches. Borland produced 107 distinct code sequences for the module. Six builds had the right length. None matched all 18 entry offsets or the opening 16 bytes of `TrackThumb`. Turning off loop compaction alone also left the instructions unchanged in 404 pairs of C samples. We kept the existing options.

We also tried saving the result of hiding the cursor, since the nearby arrow routine saves the result of reading the mouse. In 80 C variants we changed the type and initial value of the receiving variable and tested reusing it for subsequent mouse calls. None produced the opening instructions or the required 315 bytes.

Moving the assignment of the thumb position into the condition produced a different two-byte instruction. Of 96 C variants, 48 had the right length but copied CX to AX inside the drag loop instead of clearing DX at entry. Two full-module tests matched all 18 entry offsets in each edition but left 61 or 63 differing bytes outside linker addresses. We kept the separate assignment.

We also tested 84 ways of keeping a cursor visibility flag for both calls and 76 ways of saving the previous thumb position for the redraw check. Twelve of the latter reached 315 bytes. None of the 160 variants had the game's first 16 bytes. In the reverse sequence, `XOR AX,AX` followed by `XOR DX,DX`, the overlays always push **both** words. We counted 96 such sequences in each retail edition and 84 in the demo. The game pushes only AX here.

Could the missing instruction initialize the thumb position? Borland’s assembly listing drops an explicit `position = 0`. The original copies the list’s top edge into DX at `09ED` and starts computing the position in CX at `0A0B`. We also tried saving the track limits in local variables, including assignments inside the first comparison. None of the 576 test builds matched the opening 16 bytes. The purpose of the earlier clear of DX remains unknown.

Initializing a drag offset to zero and using it in the position, track limits or loop tests left the opening unmatched in all 480 samples. We also checked 128 forms that changed a cursor flag while passing the visibility argument and 240 that used conditions, switches or comma expressions for the first call. None reproduced the first 16 bytes. The source still passes the visibility constants directly.

We varied how the loop handles an empty queue, including an early `continue` and separate exits for a button release. Twelve of 256 compilations reached 315 bytes. None cleared DX at the required position. In 384 further trials, initializing the mouse coordinates or the event mask and button state left extra stores to the stack. Varying which of the coordinates, status and event record belonged to the loop still gave 313 bytes in all 256 scope tests.

The [current source](../src/otdos/list.c) names the track boundaries and skips the event checks when the queue is empty. During a drag the mouse sits one pixel below the thumb’s top edge, so the last drag coordinate is the bottom of the track minus the thumb height plus one. These changes preserved all 5,461 code bytes, all 18 public offsets and all 154 linker references. Each rebuilt EXE and map matched the previous build byte for byte.

We also tried using the same local for the upper edge of the list and the thumb's lower limit. The original uses DX for both calculations at different points in the loop. Of 560 compilations of 140 forms, 48 produced 315 bytes. None cleared DX at entry.

We then tried explicit retry labels alongside `for`, `while` and `do` loops. We varied where the loop checks for a mouse release and how it stores the last event or position. Across six optimizer settings, 48 of 660 compilations gave the right length and 376 matched the first ten bytes. None matched the next instruction, `XOR DX,DX`.

We also tried initializing the drag flag and event status together, as in `long status = done = 0;` and `int done = status = 0L;`. We kept the original `grDisplayMouse(grHIDE)` call. Of 288 compilations, 80 matched the first ten bytes and none matched the next two. The shortest result took 321 bytes, compared with 315 in the game and 313 in the current source.

A separate compiler test reused a local for the top of the list, the thumb’s travel or the button state. We varied where it was set to zero, including assignments in a condition around the hide call. In 512 compilations, 50 matched the first 12 bytes, including the DX clear. None matched the next instruction, which clears AX. The 36 functions of the correct length also differed at the start.

#### Which Borland compiler fits DOS Deluxe?

**Borland C++ 3.1 fits the five interface modules better than 3.00.** We compiled the same diskette sources with [3.00](https://archive.org/details/borland-cpp-3.0) and 3.1 using `-ml -v- -O2 -k -Yo`. The numbers below are code bytes before linking. For the originals we used the overlay directory, excluding the relocation table and spare space.

| Module | Original | Borland 3.00 | Borland 3.1 |
| --- | ---: | ---: | ---: |
| [Buttons](../src/otdos/button.c) | 929 | 908 | 929 |
| [Dialogs](../src/otdos/dialog.c) | 5,525 | 5,444 | 5,525 |
| [Text fields](../src/otdos/field.c) | 2,321 | 2,296 | 2,321 |
| [Labels](../src/otdos/label.c) | 307 | 308 | 307 |
| [Lists](../src/otdos/list.c) | 5,463 | 5,467 | 5,461 |

REA identified changes in all five objects. We then exchanged the header directories between the two kits. Each compiler still produced its own earlier code, public offsets and linker references. In the first four modules, all 28 entry positions agreed with 3.1 and only five agreed with 3.00. We checked those positions in jump table order against all three editions.

The list sizes hide an important detail. Both compilers made `TrackThumb` **313 bytes**. All five bytes that differed between those two versions of the function were in references to `DrawThumb` and `ScrollToThumb`. Neither version emitted the initial DX clear. The extra bytes elsewhere in the 3.00 module do not fix it.

The startup code provides a separate check. The large-model startup object declares 612 code bytes in 3.00 and 661 in 3.1. At offset `0028` in the loaded image, 3.00 loads ES and DI together with `LES`. Version 3.1 loads ES through AX and clears AX before copying it to BX and DI. All three original games have the latter sequence. This identifies a difference between the two startup objects even though both carry the same copyright message. Startup code alone cannot tell us which compiler built a game module.

The [first](https://files.mpoli.fi/unpacked/software/programm/c/bc31p1.zip/readme.pat), [second](https://files.mpoli.fi/unpacked/software/programm/c/bc31p2.zip/readme) and [third](https://files.mpoli.fi/unpacked/software/programm/c/bc31p3.zip/readme.pat) 3.1 patch notes describe changes to the C++ runtime, TLINK and the Windows browser respectively. None supplies a replacement DOS C compiler.

#### Does the Borland C++ banner identify the source language?

The banner comes from Borland’s large-model startup object, `C0L.OBJ`. The same startup code works with C and C++. In all three games the caller passes two far pointers to `TrackThumb` on the stack and removes eight bytes after the call. Borland’s register calling convention changes that interface.

With the [typed list of strings](recovery/source-hygiene.md#borland-c-for-dos-deluxe), the same [list source](../src/otdos/list.c) compiles as C and C++ without a cast in `SetList`. We tested both languages with Borland 3.1. The symbol names changed. Within each pair the code bytes, all 18 entry offsets and the positions and widths of all 154 linker references agreed.

| Change to the usual options | Module bytes in either language | `TrackThumb` bytes |
| --- | ---: | ---: |
| None | 5,461 | 313 |
| `-Oa` | 5,460 | 313 |
| `-Z-` | 5,895 | 337 |
| `-pr` | 5,411 | 303 |

The opening of the original clears DI, DX and AX before pushing AX. Tests with constant and volatile locals, conditional cursor calls and inline C++ helpers all missed this sequence. Of 2,060 sample compilations, 31 gave the required 315 bytes. None matched the first 16 bytes. The game source still uses the direct C call.

Borland can produce the two adjacent clears when a C++ inline function returns `visible ? grSHOW : 0L` as a `long`. When we passed `done` to this function, Borland tested DI and branched. The hide path then cleared DX and AX, pushed AX and called the mouse routine. This version took 326 bytes. Passing the constant `grHIDE` removed both the test and the clear of DX. REA confirmed that this version and the direct call produced identical 313-byte function bodies in the isolated test. The original takes 315 bytes and has no test there.

We checked 1,984 compilations of inline functions and 1,152 of conditional expressions in C. The two clears appeared together in 528 of the C++ results. All 528 included a conditional jump before them. None of the C expressions produced the pair. To check whether a compiler switch could remove just the branch, we also compiled 23 examples under 20 combinations of optimizer settings. None of the 460 results matched the original opening or length.

We tried another 840 C++ compilations with explicit returns, switches, assignments and unsigned conversions. Borland warned that it could not expand the switches inline. In 54 results we found the two clears followed by a push of AX and a far call near the start. In all 54 the clears followed a jump that skips over them. None matched the opening. We also checked Borland’s [three 3.1 updates](https://ftp.zx.net.nz/pub/archive/ftp.icm.edu.pl/pub/coast/msdos/borland/). They change the C++ allocation libraries, TLINK and the Windows object browser respectively. None contains a new DOS compiler.

### DOS assembly and C comparisons

The [Windows check](../src/otdos/startup.c) is present only in the CD and demo. The original increments CX after the Windows initialization broadcast, passes the incremented value to the exit broadcast and saves a copy across that interrupt with a push and pop. A reply of `FFFFh` wraps to zero. The game tests the saved copy with `JCXZ`. This is the only use of that instruction among the 244 CD overlay entries we examined.

[Microsoft's Windows 3.1 SDK example](https://jeffpar.github.io/kbarchive/kb/075/Q75338/) uses the same six interrupt services in the same order. Its enhanced-mode test masks AL with `7Fh`. The game uses `2Fh`. The example skips the exit broadcast when CX is `FFFFh`, while the game makes that call even when the increment wraps to zero. The example helps identify the checks. It cannot stand in for the game's routine.

The earlier 83-byte C routine made the same decision but passed the unmodified reply to the exit broadcast. Correcting that value costs one byte. In the [C comparison build](../src/otdos/README.md#compare-the-c-versions), Borland's `geninterrupt` and a local variable produce 84 bytes against 71. Using `int86` and a structure for the CPU state took 252 bytes. In the C build four later entry points in overlay 94 move by 13 bytes. An isolated CPU test supplied 265 sets of interrupt replies per edition, including every low byte for the enhanced mode probe. The original and compiled C made the same calls with the same AX, BX, CX, DX, ES and DI values and returned the same decisions.

In a further 481 Borland trials, 61 distinct instruction sequences appeared. None used `JCXZ`, saved CX with the original push and pop, or cleared the same values by subtracting a register from itself. The shortest version used 75 bytes and kept a value in DX across an interrupt that could change it.

Using Turbo Assembler alone gave the correct 71-byte length but seven different bytes. Several register operations, including `OR AX,AX`, have two encodings. Borland's inline assembler chose the same ones as the game. The compiler supplies the stack frame and saves DI. All 71 bytes now agree in the object and in TLINK's partial output in both editions. The same 530 interrupt cases passed with the rebuilt code. This is evidence for the implementation, though it cannot establish exactly how the authors wrote it.

Only the CD has [two separate sprite routines](../src/otdos/sprite.asm). They are the only two of its 244 overlay entries that reserve space before setting up the frame pointer. They also save the two index registers in the opposite order to Borland and preserve both data segments. In ten compiler configurations the generated functions used different prologues. The [C versions](../src/otdos/sprite.c) compile to 375 and 451 bytes. The original `CopyHunt256` takes 280 bytes and `CopyHunt16` takes 532.

A second clue comes from the jumps. Across 129 nonempty game overlays and six resident game modules, the only short forward jumps followed by a `NOP` were in the CD sprite routines at offsets `009C`, `009F`, `00F3` and `01B7`. All four forward unconditional short jumps there have the spare byte. None of the 34 forward conditional jumps have it. This is consistent with an assembler reserving three bytes before it knows the destination of an unconditional jump.

With `TASM /ml`, the default single pass generates all four spare bytes from ordinary jumps. The source contains no explicit padding. The word-aligned `HuntSprites` segment has no relocation fields. All 812 bytes match the original in the object and in the linked EXE. The two jump slots point to offsets 0 and 280 in that order. This outcome supports the tool choice without identifying the original assembler.

**The CD also has an empty overlay just before the sprites.** Declaring the large C memory model with `.model large, C` lets the assembler supply the leading underscores on both names. A plain `.code` section puts the 812 bytes in the default segment and the linker writes 150 directory rows. Naming the section `.code HuntSprites` leaves that default segment empty. TLINK then emits all 151 rows, including the zero-length row 138 and the two sprite entries in row 139. Two different section names produced identical executables. The name is descriptive. We have no evidence of its original spelling.

The named section adds 64 bytes to the trial EXE and increases the whole-file difference count by 43. It reproduces the original overlay structure and the original 122,768-byte length of the appended section. The contents of that section still differ.

Both callers pass a word for the transparent color. The 256-color routine compares the whole word. The 16-color routine compares just its low byte in both directions. Declaring the argument as a byte shortened the calling overlay by one byte and displaced ten later entries. Keeping the word and narrowing it at the comparison preserved all 13 entry positions in that overlay. A 16-bit CPU test ran the originals, the compiled C and the assembled routines on synthetic images. All matched an independent pixel calculation in 5,064 cases covering both color modes, facing directions, clipping, three frames and transparent values with the upper byte set to either zero or `FFh`.

The [object comparison](../tools/otmatch/dos/compare_objects.py) measures each overlay from its original start, including shifted code. It counts differing bytes inside `FIXUPP` fields separately. A field at the same offset is no guarantee of an identical destination. It also checks changes to local calls. For example, [DialogChoice](../src/otdos/dialog.c) calls `RunDialog` before its definition. The object contains far calls to the same segment at offsets `1173` and `1317` in hexadecimal. The linked game uses `NOP`, `PUSH CS` and a near call to `1527` at both sites. A separate TLINK 5.1 overlay trial reproduced this transformation.

### Why declaration order matters

Other modules call an overlay through a table of five-byte jumps. Sorting the starting positions loses the order of those jumps. For example, [memory.c](../src/otdos/memory.c) defines the sound callbacks before the graphics callbacks. The original jump table puts the three graphics callbacks first. The [header](../src/otdos/otalloc.h) now declares them in that order.

In a diagnostic link with TLINK 5.1, the jump slots followed the first declarations in the C source, in reverse order of the compiler's public symbol records (`PUBDEF`). Changing the prototypes corrected the order without moving the function bodies. All 129 nonempty tables across the three editions now list the functions in the original order. The positions in the table above count the slots with the correct byte offset.

The overlay manager also needs a list of addresses to adjust when it loads the code. TLINK preserves the order of those references in the compiler's `FIXUPP` records. Within one block of code the positions usually count down. They can jump forward at the start of the next block. The verifier checks both positions and order. All 2,617 diskette, 2,644 CD and 2,145 demo entries agree in the 126 overlays with matching layouts.

### Why does the next overlay still start in the right place?

TLINK 5.1 reserves space for two bytes per segment reference, with a six-byte minimum. It rounds the combined size of the code and this space up to a multiple of 16. This rule predicted all 212 allocations in three test links and all 129 nonempty overlays in the rebuilt games. It counts local far calls even when TLINK later shortens them and drops their relocation entries.

For example, the rebuilt list has 5,461 code bytes and 111 segment references. TLINK reserves 222 bytes and rounds the total up to 5,696. After shortening 38 local calls, only 73 relocation words remain. That leaves 89 unused bytes. The original uses the same space with 5,463 code bytes and 87 unused bytes.

The [verifier](../tools/otmatch/dos/compare_objects.py) measures starts relative to the end of the 16-byte `FBOV` header. All 130 starts and allocations agree, including the CD’s empty 16-byte overlay. The two missing bytes still shift ten list entry points and 51 relocation positions in each edition. The whole-file comparison includes the unused bytes as well.

### Resident program and reference checks

The first two game modules after the runtime are [main](../src/otdos/main.c) and [the DOS error handler](../src/otdos/critical.c). Together they compile to 1,592 bytes for 3.0, 1,988 for 3.0.1 and 1,290 for the demo. The respective 329, 388 and 271 differing bytes are all linker operands. Borland's `interrupt` convention creates the handler's saved CPU state. Compiling it with `-r-` keeps the local error number on the stack and reproduces the original 593-byte length. Ordinary `-O2 -k` produced 581 bytes. We have no project file establishing which switches the authors used.

The verifier reads the resident segment bounds and DOS relocation table to identify far calls. A resident code address uses the load paragraph, while an overlay uses the corresponding directory row. Each callback has separate segment and offset loads. Both have to identify the same destination. For [shared data](recovery/source-hygiene.md#borland-c-for-dos-deluxe), it subtracts each field offset and checks the inferred variable address against its public position in the defining object.

Modules with mismatched lengths or entry positions are excluded from address checks. A call to a missing function can be checked for consistency with other calls to the same name. The destination is only counted as recovered when its definition is also checked. There were no conflicting addresses in this comparison.

| Edition | External calls examined | Calls to recovered entries | Callbacks confirmed | Shared addresses confirmed |
| --- | ---: | ---: | ---: | ---: |
| 3.0 | 2,675 | 757 | 6 | 23 |
| 3.0.1 | 2,713 | 774 | 6 | 25 |
| Demo | 2,192 | 624 | 4 | 24 |

An earlier diagnostic on the C versions checked the functions surrounding the size differences. It paired entries by jump table slot only when the order agreed, then compared each equal-length span from its own entry point. It checked segment relocation positions within each span and the destinations of local calls whose distances changed. For instance, the two calls in `RefreshList` reach `DrawList` and `UpdateList` in both versions even though the caller moved two bytes.

This covered 17 more list functions in each edition and four more startup functions on CD and in the demo. Their 67, 140 and 139 additional external calls respectively gave no conflicting addresses. The diagnostic excluded `TrackThumb`, `WindowsActive` and both CD sprite routines. The default comparison above now covers the startup and sprite overlays directly. It now includes the list overlay too.

In the earlier partial links the other 17 list entries have the original lengths. Comparing each one from its own start leaves 280 differing bytes per game. Of these, 278 occur in linker operands. The last two are the changed call distances in `RefreshList`. All 36 calls within this module from these entries still reach the intended functions. The list overlay as a whole remains two bytes short.

An independent check against Borland's runtime library placed 573, 555 and 434 calls at the expected addresses. It distinguished `atoi` from `atol` and identified the path splitter in `main` as `_splitpath`. In 3.0 the integer routine at `3210` calls the long conversion at `319B`. The pairing is `33B8` and `3343` on CD, `3192` and `311D` in the demo.

### Initialized data

The verifier reads the data paragraph from Borland startup's first instruction. It checks that the DOS relocation table and the segment directory support that address. References from the game code locate each module's initialized data. In the C comparison builds of the later two startup modules the surrounding modules leave exactly enough space for the compiler's data block, rounded up to the next word boundary. This gives an independent location for the 653 CD bytes and 664 demo bytes when the startup entry points move. In the default builds the code references now locate these blocks directly.

Before linking, the verifier compares the unmodified object bytes, then checks every far pointer against its target offset, segment and DOS relocation. These checks measure the compiler's layout and pointer emission. Many of the literals come from the owner's copy of the game.

| Edition | Bytes checked | Raw differences | Outside pointers | Pointers verified |
| --- | ---: | ---: | ---: | ---: |
| 3.0 | 14,725 | 1,012 | 0 | 253 / 253 |
| 3.0.1 | 14,841 | 1,012 | 0 | 253 / 253 |
| Demo | 13,419 | 980 | 0 | 245 / 245 |

After linking with all five libraries, the map locates every initialized game data block at its original offset in the data segment. The segment itself has moved. The 506 differing bytes on diskette, 253 on CD and 245 in the demo are all in the segment halves of far pointers. All 751 pointers across the three games still have the expected targets and loader relocations.

The stack size and disk-error flag retain their original offsets. Every public uninitialized variable checked starts 366 bytes later in its data segment, matching the growth of the Genus data. That accounts for 22 variables on diskette and 24 each on CD and in the demo.

### Libraries needed for the link

The Borland kit supplies the runtime and overlay manager. Each game also has 80,975 bytes of resident code in directory rows 3 through 82. Calls into these rows cover drawing, input, timing, images and archives. All three games identify the same five Genus components in their data segments.

| Genus library | Game version | Large-model C library | Version in the 1992 listings |
| --- | --- | --- | --- |
| GX Kernel | 2.02 | `GX_CL.LIB` | [2.01](https://discmaster.textfiles.com/view/20189/2015-02-12.fidonet.org.ua.tar/fidonet.org.ua/pub/sources/pcxt501c.arj/GXREAD.ME) |
| GX Graphics | 2.01 | `GR_CL.LIB` | [2.01](https://discmaster.textfiles.com/view/20189/2015-02-12.fidonet.org.ua.tar/fidonet.org.ua/pub/sources/pcxt501c.arj/GRREAD.ME) |
| PCX Programmer's Toolkit | 5.01 | `PCX_CL.LIB` | [5.01](https://discmaster.textfiles.com/view/20189/2015-02-12.fidonet.org.ua.tar/fidonet.org.ua/pub/sources/pcxt501c.arj/PCXREAD.ME) |
| GX Effects | 2.03 | `FX_CL.LIB` | [2.02](https://discmaster.textfiles.com/view/29626/ibm0080-0089/ibm0081.tar/ibm0081/GXFX1.ZIP/FXREAD.ME) |
| GX Text | 2.03 | `TX_CL.LIB` | [2.02](https://discmaster.textfiles.com/view/29626/ibm0080-0089/ibm0081.tar/ibm0081/GXTEXT1.ZIP/TXREAD.ME) |

The [PCX kit directory](https://discmaster.textfiles.com/browse/20189/2015-02-12.fidonet.org.ua.tar/fidonet.org.ua/pub/sources/pcxt501c.arj/LIB) lists the first three filenames. The [Effects](https://discmaster.textfiles.com/browse/29626/ibm0080-0089/ibm0081.tar/ibm0081/GXFX1.ZIP/FXLIB.LIF) and [Text](https://discmaster.textfiles.com/browse/29626/ibm0080-0089/ibm0081.tar/ibm0081/GXTEXT1.ZIP/TXLIB.LIF) directories give the other two. The [link trial](../tools/period/dos/link.bat) uses these names and puts the kernel first, as in the [1992 Borland examples](https://discmaster.textfiles.com/view/20189/2015-02-12.fidonet.org.ua.tar/fidonet.org.ua/pub/sources/pcxt501c.arj/EXAMPLE/GRTEST.C). We tested all five together. The original command line remains unknown.

#### Where are the original libraries archived?

The [FidoNet archive record](https://archive.org/metadata/2015-02-12.fidonet.org.ua) marks the archive containing `PCXT501C.ARJ` as private. Its DiscMaster listing above gives the game’s versions of Graphics and PCX, but an earlier Kernel. Another [indexed copy of the toolkit](https://discmaster.textfiles.com/browse/30146/2023.10.happy.kiev.ua.tar/2023.10.happy.kiev.ua.tar/happy.kiev.ua/sources/pcxt501c.arj/LIB) lists all three large-model C libraries. Its [Kernel readme](https://discmaster.textfiles.com/view/30146/2023.10.happy.kiev.ua.tar/2023.10.happy.kiev.ua.tar/happy.kiev.ua/sources/pcxt501c.arj/GXREAD.ME) identifies version 2.01.

**Which tape should I start with?** `ibm0080-0089.zip` contains all five earlier kits on tapes 81 and 82. The copies in `wbiz0280-0289.zip` and `wbiz0290-0299.zip` have the same library versions. The [tape indexes](https://archive.org/details/ibm-lists-details) give the number of the TAR file inside each ZIP. For example, open `wbiz0290-0299.zip`, then `wbiz0297.tar`, then `GXFX1.ZIP`. Its installer stores the Effects library in `FXLIB.LIF`.

| IBM tape | WBIZ tapes | ZIP on tape | Installer file | Large-model C library | Included | Game needs |
| --- | --- | --- | --- | --- | ---: | ---: |
| 81 | 283, 297 | `GXKERNEL.ZIP` | `GXLIB.LIF` | `GX_CL.LIB` | [2.00](https://discmaster.textfiles.com/file/29626/ibm0080-0089/ibm0081.tar/ibm0081/GXKERNEL.ZIP/DISK.ID) | 2.02 |
| 81 | 297 | `GXGRAPH.ZIP` | `GRLIB.LIF` | `GR_CL.LIB` | [2.00](https://discmaster.textfiles.com/file/29626/ibm0080-0089/ibm0081.tar/ibm0081/GXGRAPH.ZIP/DISK.ID) | 2.01 |
| 81 | 297 | `GXFX1.ZIP` | `FXLIB.LIF` | `FX_CL.LIB` | [2.02](https://discmaster.textfiles.com/file/29626/ibm0080-0089/ibm0081.tar/ibm0081/GXFX1.ZIP/DISK.ID) | 2.03 |
| 81 | 297 | `GXTEXT1.ZIP` | `TXLIB.LIF` | `TX_CL.LIB` | [2.02](https://discmaster.textfiles.com/file/29626/ibm0080-0089/ibm0081.tar/ibm0081/GXTEXT1.ZIP/DISK.ID) | 2.03 |
| 82 | 283, 298 | `PCXKIT1.ZIP` | `PCXLIB.LIF` | `PCX_CL.LIB` | [5.00](https://discmaster.textfiles.com/file/29626/ibm0080-0089/ibm0082.tar/ibm0082/PCXKIT1.ZIP/DISK.ID) | 5.01 |

**How to check a disk without installing it.** Open `DISK.ID` in a text editor. On disk 1 of each kit above, its three lines give the product, version and disk number. For instance, `GXFX1.ZIP` contains disk 1 of Effects 2.02. In `INSTALL.DAT`, read the `@Version` setting. The opening comment in the Text 2.02 installer still says 2.01. For a kit that may have been updated, [check the extracted library](../src/otdos/README.md#check-a-genus-library).

**What if the ZIP has a different name?** Look for a zero-byte DOS volume label in the directory. We checked 718 labels in 2,821 ZIPs stored directly on the 30 IBM and WBIZ tapes above. All 19 Genus installer disks carry labels that agree with their version and disk number. For example, `GX 200 1.L1` marks Kernel 2.00. The two Effects 2.02 disks read `FX 202 1.L2` and `FX 202 2.L2`.

If Genus kept that convention, look for `GX 202 1.L1`, `FX 203 1.L2` and `TX 203 1.L2`. A raw disk label omits the dot. These are predictions. We found none of them. Search indexes can omit even the known labels, so also check [GXLIB.LIF](https://discmaster.textfiles.com/search?q=GXLIB.LIF), [FXLIB.LIF](https://discmaster.textfiles.com/search?q=FXLIB.LIF) and [TXLIB.LIF](https://discmaster.textfiles.com/search?q=TXLIB.LIF). All 19 indexed installer files led back to earlier kits.

The Kernel 2.00 readme (`GXREAD.ME`) says Genus shipped the Kernel with every GX Series product. Check the other disks in a full toolkit even if the box only names the add-on.

The [WBIZ directory lists](https://archive.org/download/ibm-wgam-wbiz-collection/ibm-wgam-wbiz-collection/wbiz-lists.zip) show two sizes for `GXKERNEL.ZIP`. The larger copy has two extra bulletin board files. We compared all 38 installer files across the 11 WBIZ disks with their IBM counterparts. Each matched byte for byte. We also unpacked the seven large-model C libraries, including duplicate copies of Kernel and PCX. Each matched its IBM copy, and all 3,000 object records passed their checksums. The second disks of Effects, Text and PCX contain no additional large-model C libraries.

The earlier releases have misleading filenames. [`GXKERN-1.ZIP`](https://discmaster.textfiles.com/view/29622/ibm0040-0049/ibm0041.tar/ibm0041/GXKERN-1.ZIP/GXREAD.ME) has Kernel 1.50. [`GXFX2-1.ZIP`](https://discmaster.textfiles.com/view/29621/ibm0030-0039/ibm0035.tar/ibm0035/GXFX2-1.ZIP/FXREAD.ME) and [`GXTXT2-1.ZIP`](https://discmaster.textfiles.com/view/29623/ibm0050-0059/ibm0052.tar/ibm0052/GXTXT2-1.ZIP/TXREAD.ME) have Effects and Text 2.00.

The four [Graphics installers](https://discmaster.textfiles.com/search?q=GRLIB.LIF) also lead to older kits. `GXGRF-1.ZIP` on [IBM 27](https://discmaster.textfiles.com/file/33119/ibm0020-0029/ibm0027.tar/ibm0027/GXGRF-1.ZIP/DISK.ID) and [WBIZ 110](https://discmaster.textfiles.com/file/29995/wbiz0110-0119/wbiz0110.tar/wbiz0110/GXGRF-1.ZIP/DISK.ID) identifies Graphics 1.00. The other two are the 2.00 copies above. Searching for the [six toolkit readmes](https://discmaster.textfiles.com/search?q=GRREAD.ME%20%7C%20GXREAD.ME%20%7C%20TXREAD.ME%20%7C%20FXREAD.ME%20%7C%20PCXREAD.ME%20%7C%20GIFREAD.ME) led to 26 IBM and WBIZ entries, six files in two copies of `PCXT501C.ARJ` and five unrelated files.

**Could those tapes also contain the updates?** The [CSV index](https://archive.org/details/ibm-lists-details) leaves out `.RTP`. We checked 4,568 files in the [original directory listings](https://archive.org/details/ibm-wgam-wbiz-collection), including corrections and duplicate lists. None named the [three compiled library patches](#which-genus-disks-are-worth-checking). Searching for just the product code and version gave seven entries.

| Name fragment | Archives | What the directories identify |
| --- | --- | --- |
| `GX202` | [GL-GX202.ZIP](https://discmaster.textfiles.com/browse/29883/ibm2670-2679/ibm2671.tar/ibm2671/GL-GX202.ZIP) | Game Executor 2.0.2 on IBM 2671 |
| `FX203` | `INDFX203.ZIP`, `NBLFX203.ZIP`, `SGNFX203.ZIP` | Ulead GIF, Font F/X and RenderWorld on [IBM](https://archive.org/download/ibm-wgam-wbiz-collection/ibm-wgam-wbiz-collection/ibm-lists.zip) 1451, 1909 and 1932 respectively |
| `TX203` | `TDUTX203.ZIP` | Part 3 of the Thexder resolution pack on IBM 561, [WGAM](https://archive.org/download/ibm-wgam-wbiz-collection/ibm-wgam-wbiz-collection/wgam-lists.zip) 272 and [XTRA](https://archive.org/download/ibm-wgam-wbiz-collection/ibm-wgam-wbiz-collection/xtra-lists.zip) 561 |

**Are there gaps around late 1992?** We found a directory for every tape in the ranges IBM 74–119 and WGAM 62–117. The WBIZ lists cover 169 of the 170 tapes from 280 through 449. [Tape 373’s own directory](https://discmaster.textfiles.com/view/30021/wbiz0370-0379/wbiz0373.tar/wbiz0373/0DIRB373.PRN) fills the gap. It describes all nine PCX archives as clip art.

We checked the file dates across the [WBIZ lists](https://archive.org/download/ibm-wgam-wbiz-collection/ibm-wgam-wbiz-collection/wbiz-lists.zip), including tape 373. Of 3,539 entries dated July through December 1992, the 11 identifiable Genus kit disks were all on tapes 283, 297 and 298. The [IBM lists](https://archive.org/download/ibm-wgam-wbiz-collection/ibm-wgam-wbiz-collection/ibm-lists.zip) and corrections repeat eight kit entries on tapes 81 and 82. We found no additional candidate in the [WGAM](https://archive.org/download/ibm-wgam-wbiz-collection/ibm-wgam-wbiz-collection/wgam-lists.zip) or [XTRA](https://archive.org/download/ibm-wgam-wbiz-collection/ibm-wgam-wbiz-collection/xtra-lists.zip) listings for those months. The directories describe the outer archives, so an unlisted file inside one could still turn up.

The *Database Graphics Toolkit* on WBIZ [424](https://discmaster.textfiles.com/browse/30026/wbiz0420-0429/wbiz0424.tar/wbiz0424/DATATOLK.ZIP/DGTINST.EXE/CLIPPER) and [445](https://discmaster.textfiles.com/browse/30028/wbiz0440-0449/wbiz0445.tar/wbiz0445/DATATOLK.ZIP/DGTINST.EXE/CLIPPER) is also a different product. Both copies of `DATATOLK.ZIP` contain a Clipper library named `DGT.LIB` that identifies Blackhawk Data.

**What was inside the archives?** We opened the three volumes containing the earlier kits. In those volumes, none of the 76,134 entries in 4,280 readable ZIP directories matched a patch filename or its uncompressed size. That search includes nested ZIPs.

To check for renamed archives, we also searched the contents of 80,569 files and containers on those 30 tapes, including the correction to IBM 87. This included files compressed with PKZIP’s Shrink and Implode methods and readable ARJ and LZH archives. The search found references to the earlier libraries but none of the six compiled or source patch names. Some entries could not be decoded. Two DBOSS archives reported implausible file sizes, so we checked their directories only. A kit filed under another name or on an unexamined tape remains possible.

DiscMaster indexed 11 copies of [GX_CL.LIB](https://discmaster.textfiles.com/search?q=GX_CL.LIB), eight of [FX_CL.LIB](https://discmaster.textfiles.com/search?q=FX_CL.LIB) and six of [TX_CL.LIB](https://discmaster.textfiles.com/search?q=TX_CL.LIB) on IBM and WBIZ. The 25 copies reduce to 14 distinct files. In ten, the version routine removes four bytes from the stack on return. The games pass two far pointers and expect the routine to remove eight bytes. The remaining four report Kernel 2.00, Effects 2.02, Text 2.00 and Text 2.02. This rules out those copies.

**Could a kit be listed under another compiler?** We searched for the eight other library names on each of the Kernel, Effects and Text disks, including [small and medium model C](https://discmaster.textfiles.com/search?q=GX_CM.LIB%20%7C%20GX_CS.LIB) and [Turbo Pascal](https://discmaster.textfiles.com/search?q=GX_TP.TPU). Of 37 directories with a hit, 28 also held the corresponding large model C library. The other nine led to earlier versions. Five on IBM and WBIZ had PCX Effects 1.04 or 1.06 and PCX Text 1.00 or 1.01. Four in the [Turbo User Group collection](https://discmaster.textfiles.com/browse/34571/tug.zip/tug/DOS/MIS/GT002/TRADER) had identical copies of Kernel 1.01.

**Could a source disk be hiding under another name?** We took the assembly filenames from the three trial libraries (34 Kernel, 27 Effects and 32 Text) and searched DiscMaster for each name with both `.ASM` and `.OBJ` extensions. We also checked [`gxCP` and `gxSM`](https://discmaster.textfiles.com/search?q=gxCP%20%7C%20gxSM&extension=asm%20%7C%20obj), two names from the [November 1992 header](#how-can-i-recognize-a-later-gx-kernel). Neither turned up as a separate file.

All 592 matching object files were in 24 Turbo Pascal directories on IBM and WBIZ, including [Kernel on IBM 81](https://discmaster.textfiles.com/browse/29626/ibm0080-0089/ibm0081.tar/ibm0081/GXKERNEL.ZIP/GX_TP.LIF). The 54 assembly files came from the PCX 4.00 kit on [FidoNet](https://discmaster.textfiles.com/browse/20189/2015-02-12.fidonet.org.ua.tar/fidonet.org.ua/pub/sources/pcx4_00s.arj/GX/ASM) and [Happy Kiev](https://discmaster.textfiles.com/browse/30146/2023.10.happy.kiev.ua.tar/2023.10.happy.kiev.ua.tar/happy.kiev.ua/sources/pcx4_00s.arj/GX/ASM), the [1989 PCX Effects 1.0 disk](https://discmaster.textfiles.com/view/30126/07.iso/c/c011/1.ddi/READ.ME2) and an unrelated [radio transmitter](https://discmaster.textfiles.com/view/19753/2015-02-07.ftp.circuitcellar.com.tar/ftp.circuitcellar.com/pub/Circuit_Cellar/2001/132/ftb132.zip/txrf.asm). This check covers individual files visible to the index. It cannot see a module stored only inside a library.

WBIZ tape 289 contains *GX Games* 1.01 (`GXXAP1.ZIP` through `GXXAP3.ZIP`). We found five games and their C, Pascal and BASIC sources, as described in the [June 1992 review in Computer Gaming World, pp. 40–42](https://mirrors.apple2.org.za/ftp.apple.asimov.net/documentation/magazines/computer_gaming_world/Computer%20Gaming%20World-1992_06_issue95.pdf#page=40). All five executables use Kernel 1.52. The disks contain no `.LIB` or `.OBJ` files. IBM tape 73 lists the same three filenames.

The later `PNX-GX.ZIP` on [IBM 210](https://discmaster.textfiles.com/view/29639/ibm0210-0219/ibm0210.tar/ibm0210/PNX-GX.ZIP/GAREAD.ME), [WGAM 218](https://discmaster.textfiles.com/view/30095/wgam0210-0219/wgam0218.tar/wgam0218/PNX-GX.ZIP/GAREAD.ME) and [WGAM 219](https://discmaster.textfiles.com/view/30095/wgam0210-0219/wgam0219.tar/wgam0219/PNX-GX.ZIP/GAREAD.ME) contains *GX Games* 1.06. All three readme files identify Kernel and Text 3.00, Effects and Graphics 2.06 and PCX 6.00 as the versions used to compile the examples. The [manual](https://discmaster.textfiles.com/view/29639/ibm0210-0219/ibm0210.tar/ibm0210/PNX-GX.ZIP/GAMAN.TXT) asks the programmer to supply the toolkits separately.

**Do other projects on the tapes include the libraries?** Searching [inside files for `GX_CL.LIB`](https://discmaster.textfiles.com/search?qfields=t&q=%22GX_CL.LIB%22) turned up two more projects with build instructions for GX.

* *Tricks of the Graphics Gurus* on [IBM 154](https://discmaster.textfiles.com/browse/29633/ibm0150-0159/ibm0154.tar/ibm0154/SLV-TRK1.ZIP/TG.LZH) and [WBIZ 555](https://discmaster.textfiles.com/browse/30039/wbiz0550-0559/wbiz0555.tar/wbiz0555/SLV-TRK1.ZIP/TG.LZH) includes `TGMSGX.BAT` in `SLV-TRK1.ZIP`. Its two examples, `MOIRE.EXE` and `TGDEMO.EXE`, identify Kernel 2.00. The eight LZH archives contain four libraries, all for TIFF and VSA256.
* Menuet/CPP 2.0 on [IBM 240](https://discmaster.textfiles.com/browse/29642/ibm0240-0249/ibm0240.tar/ibm0240/GLMENCP4.ZIP/B3L_LIBS.ZIP) and [WBIZ 752](https://discmaster.textfiles.com/browse/30059/wbiz0750-0759/wbiz0752.tar/wbiz0752/GLMENCP3.ZIP/B4L_LIBS.ZIP) supplies `MGBC3GX.LIB` and `MGBC4GX.LIB`. Each refers to 39 distinct GX or GR symbols and defines none of them. Its [version guide](https://discmaster.textfiles.com/view/29642/ibm0240-0249/ibm0240.tar/ibm0240/GLMENCP2.ZIP/MN_DOC.ZIP/VERSIONS.DOC) specifies Graphics 3.00 and Kernel 3.01.

**What to look for on other disks.** Page 33 of the 109-page software catalog in [Daniel’s Legacy Computer Collections](https://www.tumblr.com/danielslegacycomputercollections/799407039691538432/dlccs-goals-morals-ethics) lists **GX Kernel 2.02** and **GX Graphics 2.01** as DOS source code on 360K and 720K disks from 1992. The [earlier inventory](https://www.scribd.com/document/377834130/Dlcc-Legacy-Sw-Catalog-Commercial) lists the same pair on page 28. Neither gives a download or says whether the disks include the compiled C libraries.

We already have Graphics 2.01 for testing. For Kernel, look for `GX_CL.LIB` or [the later palette modules](#how-can-i-recognize-a-later-gx-kernel). We also need **GX Effects 2.03** (`FX_CL.LIB`) and **GX Text 2.03** (`TX_CL.LIB`). Neither appears in the 109-page catalog. All three libraries must support the large memory model.

The [GX Games 1.05 notes included with 1.06](https://discmaster.textfiles.com/file/29639/ibm0210-0219/ibm0210.tar/ibm0210/PNX-GX.ZIP/GAREAD.ME) describe a mail-order patch disk for the real-mode 2.x Kernel. Genus also offered updates through its bulletin board and CompuServe. The notes do not say which intermediate patches came on the disk. The archived [GENPATCH.ZIP](https://discmaster.textfiles.com/view/18153/ftp.srk.fer.hr.tar/ftp.srk.fer.hr/pub/msdos/programming/misc/genpatch.zip/READ.ME) covers the 3 series. [BetaArchive’s floppy image](https://www.betaarchive.com/database/view_release.php?uuid=83661c6f-70fa-437e-a8b2-55cf4ebf6b41) is for GX Graphics 3.01, a later release.

#### Which Genus disks are worth checking?

**Look for a late 1992 kit or a 2.x update disk.** Genus's [July 1, 1992 readme](https://discmaster.textfiles.com/file/20189/2015-02-12.fidonet.org.ua.tar/fidonet.org.ua/pub/sources/pcxt501c.arj/GXREAD.ME) identifies Kernel 2.01. The [December 22 diskette build](#original-dos-output-names-and-dates) already uses Kernel 2.02, Effects 2.03 and Text 2.03. The [IBM directory](https://archive.org/download/ibm-wgam-wbiz-collection/ibm-wgam-wbiz-collection/ibm-lists.zip) dates the kits on tapes 81 and 82 to September, but they contain the same earlier software as the July and August WBIZ listings. Check the version inside the kit before relying on a date.

Two file lists on later tapes are useful for identifying older copies. [IBM 128](https://discmaster.textfiles.com/view/29630/ibm0120-0129/ibm0128.tar/ibm0128/NICK.ZIP/FULL0731.LST) spells Kernel as “Kernal” and lists version 2.00. [IBM 193](https://discmaster.textfiles.com/view/29637/ibm0190-0199/ibm0193.tar/ibm0193/FILE0494.ZIP/FILE.TXT) lists `GXEFX-1.ZIP` on November 25, 1992 as Effects 2.02. These dates refer to listings. The [Effects](https://discmaster.textfiles.com/view/29626/ibm0080-0089/ibm0081.tar/ibm0081/GXFX1.ZIP/FXREAD.ME) and [Text](https://discmaster.textfiles.com/view/29626/ibm0080-0089/ibm0081.tar/ibm0081/GXTEXT1.ZIP/TXREAD.ME) 2.02 readmes on IBM 81 are dated April 15, 1992.

The [November 1992 issue of BYTE](https://vintageapple.org/byte/pdf/199211_Byte_Magazine_Vol_17-11_Penny_Pinching_PCs.pdf#page=130) advertises the **Genus GX Developer's Pak**. The Programmer's Shop listed the PCX Toolkit, GX Graphics, GX Effects and GX Text together. The ad gives FastFacts number 1265-013 for information about the bundle. The [April 1993 C Users Journal](https://jacobfilipp.com/DrDobbs/articles/CUJ/1993/9304/newprod/newprod.htm) also describes a GIF Toolkit that included the GX Kernel. These are leads for locating the libraries. Neither listing establishes the patch versions required by the games.

**Other names to search.** [Hollandia's DOS price list](https://discmaster.textfiles.com/view/34917/hollandia.zip/hollandia/DOS/DEMO/NR1/PRIJSLST) separates the PCX Developer's Pak (`G023 008 1 1`), its source edition (`G023 008 1 2`) and the GX Developers Toolkit (`G023 018 1 1`). These are the reseller's stock numbers. [KeSzo's catalog](https://discmaster.textfiles.com/view/23463/CHIP%201995%20majus/CHIP_9502.ISO/chip/hypertxt.arj/HIRD/SWG.CD), [dated April 1995](https://discmaster.textfiles.com/view/23463/CHIP%201995%20majus/CHIP_9502.ISO/chip/hypertxt.arj/HIRD/KESZO.MIX), also offers GX Effects and GX Text separately with source. Both entries say 2.0. Neither catalog gives the patch levels we need.

We searched the 4,568 directory listings again using those names and stock numbers. IBM tape 30 describes four disks as a PCX Dev Kit. [Disk 1](https://discmaster.textfiles.com/view/29621/ibm0030-0039/ibm0030.tar/ibm0030/PCX401-1.ZIP/DISK.ID) identifies PCX Programmer's Toolkit 4.01. No listed file size matched any of the three library or three source patches. That check only covers the sizes printed in the directories. None of the [31 BBS lists at Newroman](https://newroman.net/textfiles/bbs/FILELISTS/) names any of the six patches.

**Starting from the five libraries in our link trial.** The Kernel in `PCXT501C.ARJ` and the Effects and Text libraries on IBM tape 81 match the trial inputs byte for byte. Each is one revision behind the game. The Graphics and PCX versions already agree.

**Also look for a Genus bulletin board backup.** Genus called its board **GBBS**. The [Effects](https://discmaster.textfiles.com/file/18153/ftp.srk.fer.hr.tar/ftp.srk.fer.hr/pub/msdos/programming/reviews/gx_fx.zip/FX.TXT) and [Text](https://discmaster.textfiles.com/file/18153/ftp.srk.fer.hr.tar/ftp.srk.fer.hr/pub/msdos/programming/reviews/gx_tx.zip/TX.TXT) brochures say it carried the same files as the company's CompuServe library. To recognize a possible backup, look for the example programs `PCXEXE.ZIP` (762,253 bytes) and `FXEXE.ZIP` (731,204 bytes), then check the surrounding files for the updates.

For a CompuServe backup, search for both [`GRAPHVEN`](https://archive.computerhistory.org/resources/access/text/2024/06/102805893-05-01-acc.pdf#page=14) and [`GRAPHAVEN`](https://archive.computerhistory.org/resources/access/text/2024/06/102805893-05-02-acc.pdf#page=16). One directory lists Genus in the Graphics Vendor Forum. The directory that splits vendors into two groups puts Genus in group A. The [vendor entry](https://archive.computerhistory.org/resources/access/text/2024/06/102805893-05-02-acc.pdf#page=15) gives the shortcut `GENUS`. Neither forum name appears in the 4,568 directory listings.

On a backup organized by number, start with **library 6 of GRAPHVEN or GRAPHAVEN**. The [ACCIS forum directory](https://discmaster.textfiles.com/view/11019/_.img/winshare/wincomm/accis/sectns.lst) puts Genus in message section 6 and library 6. The [March 1994 directory descriptions](https://discmaster.textfiles.com/file/26859/PILOT1.BIN/_ccd/fultext/graphff.dun) confirm that Graphics Vendors A kept Genus in library 6. Look for `GVA06.CAT` or [`GVA06.ZIP`](https://discmaster.textfiles.com/file/28680/295W.BIN/_ccd/fultext/graphcat.txt) (10,591 bytes, `FGVEN2785`). Library 1 had the forum-wide `GVA.ZIP`. Those files list downloads.

None of the three catalog filenames or the three patch IDs below appeared in the 4,568 IBM, WBIZ, WGAM and XTRA directory files or the separate WBIZ 373 listing. The [DiscMaster filename search](https://discmaster.textfiles.com/search?q=GVA06%20%7C%20GVA.ZIP%20%7C%20GVA.CAT) turned up only unrelated `GVA06.Dxr` files.

The [August 1993 CICA disc](http://cd.textfiles.com/cica9308/CIS_LIBS/) shows how a CompuServe backup can be organized. Its [numbered folders](http://cd.textfiles.com/cica9308/CIS_LIBS/MSWIN32/6/) contain files. The matching [`.CAT`](http://cd.textfiles.com/cica9308/CIS_LIBS/MSWIN32.CAT) and [`.LIB`](http://cd.textfiles.com/cica9308/CIS_LIBS/MSWIN32.LIB) files are text listings. Its CompuServe section covers only MSWIN32 and WINNT. On a similarly organized archive, look for `CIS_LIBS/GRAPHVEN/6/`. DiscMaster indexed [MSWIN32.CAT](https://discmaster.textfiles.com/search?q=MSWIN32.CAT) but returned no filenames containing [GRAPHVEN](https://discmaster.textfiles.com/search?q=GRAPHVEN) or [GRAPHAVEN](https://discmaster.textfiles.com/search?q=GRAPHAVEN).

The [CompuServe graphics catalog](https://discmaster.textfiles.com/file/28680/295W.BIN/_ccd/fultext/graphcat.txt) lists these three updates in the `GRAPHVEN` forum. The dates are the catalog dates. The game had the updated libraries months earlier.

| Library update | File | Bytes | CompuServe ID | Listed |
| --- | --- | ---: | --- | --- |
| Kernel 2.01 to 2.02 | `GX202L.RTP` | 138,514 | `FGVEN1364` | June 11, 1993 |
| Effects 2.02 to 2.03 | `FX203L.RTP` | 25,777 | `FGVEN1383` | June 14, 1993 |
| Text 2.02 to 2.03 | `TX203L.RTP` | 68,501 | `FGVEN1391` | June 14, 1993 |

We searched DiscMaster for all 71 `.RTP` filenames listed under the same Genus account. The 27 names we found all occur in both the [FTP copy of GENPATCH.ZIP](https://discmaster.textfiles.com/browse/18153/ftp.srk.fer.hr.tar/ftp.srk.fer.hr/pub/msdos/programming/misc/genpatch.zip) and the [Games of Daze CD directory](https://discmaster.textfiles.com/browse/10609/Infomagic%20-%20Games%20of%20Daze%20%28Summer%201995%29%20%28Disc%201%20of%202%29.iso/x2ftp/msdos/misc/genpatch). They cover the 3.x libraries and GX Printer 1.51 and 1.52. Neither archive includes the three patches above.

The [CompuServe CD](https://discmaster.textfiles.com/browse/28680/295W.BIN/_ccd/fultext) holds a [searchable catalog](https://archive.computerhistory.org/resources/access/text/2024/06/102805898-05-06-acc.pdf#page=24). We still need the patch files themselves. For a repackaged disk, look for Genus's `PATCH.ZIP` (45,566 bytes), `READ20.ZIP` and `UPDA20.ZIP`. The [file descriptions](https://discmaster.textfiles.com/file/26859/PILOT1.BIN/_ccd/fultext/graphff.dun) also name `READ20.ME` and `UPDATE20.BAT`.

To check a renamed patch, use DiscMaster's RTPatch filter and set both size limits to the catalog size. The searches for [Kernel](https://discmaster.textfiles.com/search?format=rtPatchFile&sizeMin=138514&sizeMax=138514), [Effects](https://discmaster.textfiles.com/search?format=rtPatchFile&sizeMin=25777&sizeMax=25777) and [Text](https://discmaster.textfiles.com/search?format=rtPatchFile&sizeMin=68501&sizeMax=68501) found no indexed patch at those sizes. As a check, [386,126 bytes](https://discmaster.textfiles.com/search?format=rtPatchFile&sizeMin=386126&sizeMax=386126) found both copies of the later `GX302L.RTP`. This search can miss a patch inside an installer the indexer cannot unpack.

**Starting with only the IBM or WBIZ kits.** The catalog lists three more updates to reach the versions in the trial. Kernel needs `GX201L.RTP` before `GX202L.RTP`. With `PCXT501C.ARJ`, all three steps below are already covered.

| Library update | File | Bytes | CompuServe ID |
| --- | --- | ---: | --- |
| Kernel 2.00 to 2.01 | `GX201L.RTP` | 47,600 | `FGVEN1363` |
| Graphics 2.00 to 2.01 | `GR201L.RTP` | 53,840 | `FGVEN1369` |
| PCX 5.00 to 5.01 | `PCX51L.ZIP` | 71,475 | `FGVEN1935` |

**Later update disks.** The catalog lists `GX205L.RTP`, `FX205L.RTP` and `TX205L.RTP`. Each starts at the version the game needs and advances it to 2.05. Check the same disk for the earlier patches. The 2.05 files alone cannot update the trial libraries to the game's versions.

For a source kit, look for `GX202S.RTP` (36,557 bytes, `FGVEN1367`), `FX203S.RTP` (3,355 bytes, `FGVEN1387`) and `TX203S.RTP` (2,294 bytes, `FGVEN1395`). These update earlier sources. They cannot be applied to the compiled libraries.

**What if someone renamed a patch?** DiscMaster recognizes [later Genus updates](https://discmaster.textfiles.com/search?q=GX302L.RTP) as `rtPatchFile`. Searching that format by exact size across the index found no match for the [Kernel](https://discmaster.textfiles.com/search?format=rtPatchFile&sizeMin=138514&sizeMax=138514), [Effects](https://discmaster.textfiles.com/search?format=rtPatchFile&sizeMin=25777&sizeMax=25777) or [Text](https://discmaster.textfiles.com/search?format=rtPatchFile&sizeMin=68501&sizeMax=68501) library patches. Only the [3,355-byte source patch size](https://discmaster.textfiles.com/search?format=rtPatchFile&sizeMin=3355&sizeMax=3355) turned up any hits. [IBM 264](https://discmaster.textfiles.com/view/29644/ibm0260-0269/ibm0264.tar/ibm0264/MFCOU3.ZIP/DFHPSDFC.PXE) and [WBIZ 791](https://discmaster.textfiles.com/view/30063/wbiz0790-0799/wbiz0791.tar/wbiz0791/MFCOU3.ZIP/DFHPSDFC.PXE) contain identical copies of a patch for `DFHPSDFC.EXE`.

We also checked the 11 files of unknown format at the three library patch sizes on IBM, WBIZ, WGAM and XTRA. None contained any of the three library names. The later Kernel patch contains `GX_CL.LIB` as plain text. A patch could still be inside an archive the index could not unpack.

**How to recognize the right patch disk.** The [CompuServe catalog](https://discmaster.textfiles.com/file/28680/295W.BIN/_ccd/fultext/graphcat.txt) gives the same uploader ID, `75300,2051`, for all six updates, the instructions (`FGVEN1969`), batch files (`FGVEN1968`) and patch utility (`FGVEN658`). The utility by itself is insufficient. For example, the [45,566-byte PATCH.ZIP on Tech Arsenal 2](https://discmaster.textfiles.com/browse/232/Tech%20Arsenal%202%20%28Arsenal%20Computer%29.iso/casm/bc40pats.zip/PATCH.ZIP) matches the catalog name and size but contains only `PATCH.EXE` in a Borland C++ bundle.

The Genus instructions are `READ20.ZIP` (3,548 bytes, `FGVEN1969`). The accompanying batch file is in `UPDA20.ZIP` (2,351 bytes, `FGVEN1968`). Both entries are dated February 21, 1994. The [DiscMaster search for READ20.ZIP at the listed size](https://discmaster.textfiles.com/search?q=READ20.ZIP&sizeMin=3548&sizeMax=3548) found no match. We also checked the [UPDATE20.BAT in PATCH20.ZIP](https://discmaster.textfiles.com/view/6950/carousel.iso/001/patch20.zip/UPDATE20.BAT). All four indexed copies contain a 279-byte script for DOS 2.00.

**Could the tapes contain a backup of the Genus board?** We checked all 178 filenames listed under `75300,2051` in the [graphics catalog](https://discmaster.textfiles.com/file/28680/295W.BIN/_ccd/fultext/graphcat.txt) against the 4,568 [tape directory files](https://archive.org/details/ibm-wgam-wbiz-collection). Only four names appeared as complete filenames. In each case both the description and size differed. A backup inside a ZIP with an unrelated name could still be missing from these listings.

| Filename | Genus catalog | What the tapes list |
| --- | --- | --- |
| `PATCH.ZIP` | Patch utility, 45,566 bytes | Clarion on IBM 118 and WBIZ 408, Rise on [IBM 283](https://discmaster.textfiles.com/browse/29646/ibm0280-0289/ibm0283.tar/ibm0283/PATCH.ZIP) |
| `BIT5.ZIP` | *Bitwise* newsletter, 9,455 bytes | Bitstream fonts on [IBM 19](https://discmaster.textfiles.com/browse/33120/ibm0010-0019/ibm0019.tar/ibm0019/BIT5.ZIP) |
| `SWITCH.ZIP` | Dual monitor example, 8,253 bytes | Switching regulator design on IBM 42 and WBIZ 193 |
| `SBDEMO.ZIP` | SideBar demo, 653,192 bytes | Sound Blaster demo on IBM 10 |

Genus's [March 1993 demo](https://discmaster.textfiles.com/browse/2021/The%20640%20Meg%20Shareware%20Studio%20CD-ROM%20Volume%20III%20%28Data%20Express%29%281993%29.ISO/prog/gxdemo.zip) illustrates why the version in a sample can be misleading. A Pascal example in `GXDEMO.EXE` displays “GX Effects 2.03”. The program itself identifies Effects 2.04, Kernel and Text 2.10, Graphics 2.02 and PCX 5.10. The ZIP contains no linkable libraries.

Keep the libraries in a private folder and set [`DOS_GX_KIT`](../src/otdos/README.md#try-the-dos-linker) to that folder. A partial kit is enough to test which modules TLINK selects.

#### Linking with all five libraries

The [guided build](../BUILD.CMD) identified each installed EXE, prepared the private inputs and ran Borland C++ 3.1, Turbo Assembler 3.1 and TLINK 5.1. The linker resolved every symbol. Builds using previously prepared inputs produced identical files. REA and the [whole-file verifier](../tools/otmatch/dos/verify_dos.py) still find differences in all three. The verifier compares the bytes at their actual file positions, including any extra bytes at the end.

| Edition | Original bytes | Rebuilt bytes | Difference in size | Differing bytes |
| --- | ---: | ---: | ---: | ---: |
| Diskette 3.0 | 273,648 | 276,400 | +2,752 | 257,501 |
| CD 3.0.1 | 278,480 | 280,736 | +2,256 | 235,661 |
| Demo | 256,224 | 258,976 | +2,752 | 239,762 |

The first difference in every file is at offset 2 in the DOS size field. Each rebuilt EXE has 32 extra loader relocations. On diskette and in the demo the header grows by 512 bytes to hold them. The resident image grows by 2,240 bytes on diskette and in the demo and 2,256 bytes on CD. The appended overlays have the original total length in every edition. Moving the start of a section changes most of the byte comparisons that follow it.

We tested the order given in the *GX Games* example `MINER.C` with TLINK 5.1. It lists Kernel, Text, Effects, PCX and Graphics. We first repeated each link with the existing [build order](../tools/period/dos/link.bat) and reproduced all three rebuilt EXEs byte for byte. Changing only the order selected the same 80 modules and left the file sizes unchanged. With Graphics, PCX, Effects and Text after Kernel, 48 of the 54 remaining modules have the original length at their position in the directory. In the sample's order, none do. This held for all three editions.

As a separate check, we compared the module lengths in the map with the original directory for all 120 ways of ordering the five groups. We kept the order within each group fixed. The current order was the only one to put 49 of the 80 lengths in the right positions. The next best orders placed 35. This comparison measures the layout only. We ran TLINK for the two orders above.

The linker selected 80 Genus modules. The table groups them by library, using the original directory rows and the rebuilt map. The numbers are the same in all three editions.

| Resident code | Original version | Tested version | Original bytes | Rebuilt bytes | Change |
| --- | --- | --- | ---: | ---: | ---: |
| GX Kernel | 2.02 | 2.01 | 26,827 | 28,851 | +2,024 |
| GX Graphics | 2.01 | 2.01 | 26,657 | 26,657 | 0 |
| PCX | 5.01 | 5.01 | 5,268 | 5,268 | 0 |
| GX Effects | 2.03 | 2.02 | 6,501 | 6,432 | −69 |
| GX Text | 2.03 | 2.02 | 15,722 | 15,647 | −75 |
| **Total** | | | **80,975** | **82,855** | **+1,880** |

Kernel 2.02 is the most useful missing library. For example, the module containing `gxSetConvertPalette` occupies 4,150 bytes in the kit and 1,850 in the games. The Genus initialized data also grew from 14,336 to 14,702 bytes. The extra 366 bytes precede the Graphics, PCX, Effects and Text data. The kernel adds 30 code relocations and two data relocations. A matching kit might still leave differences in link order, addresses or game code.

The [object comparison](../tools/otmatch/dos/compare_objects.py) also checks the linked overlays at their own starting positions. These counts were made before [the list module matched](#how-we-found-the-missing-instruction). At 5,461 bytes instead of 5,463, it had 3,004 differing code bytes in each edition. The following counts exclude that module and the CD’s empty overlay. **Every differing byte in these rows is in a linker address field.** All entry offsets and relocation lists, including their order, agree. All differing bytes still count.

| Edition | Same-length overlays | Code bytes | Differing bytes | Entry offsets | Relocations |
| --- | ---: | ---: | ---: | ---: | ---: |
| Diskette 3.0 | 43 | 110,455 | 3,581 | 223 | 2,617 |
| CD 3.0.1 | 44 | 110,876 | 3,632 | 226 | 2,644 |
| Demo | 39 | 93,502 | 2,864 | 206 | 2,145 |

#### Why do the other overlays differ in 10,077 bytes?

We traced each changed address back to a reference in Borland's object file. A call uses four bytes to identify its destination. Often only one or two of them change. The table separates the number of references from the number of unequal bytes.

| Edition | Data references | Differing data address bytes | Genus calls | Differing call address bytes | Unexplained bytes |
| --- | ---: | ---: | ---: | ---: | ---: |
| Diskette 3.0 | 1,103 | 2,206 | 1,085 | 1,375 | 0 |
| CD 3.0.1 | 1,134 | 2,268 | 1,095 | 1,364 | 0 |
| Demo | 846 | 1,692 | 905 | 1,172 | 0 |

All 3,083 data references moved by the measured growth of the data group, 366 bytes. The [verifier](../tools/otmatch/dos/compare_objects.py) subtracts the field or array offset supplied by the compiler. It checks the resulting address against TLINK's map for a shared variable or the start of the module's private uninitialized storage. A private reference must also lie within that block.

Each of the 3,085 changed calls reaches the expected Genus library in both files. In the rebuild, the destination also agrees with the function named by the object and TLINK's map. A missing or ambiguous entry in a supplied map leaves the reference unexplained. With no map the verifier reports only address patterns.

These results cover 126 overlays with matching layouts. They do not establish that the original library routines have the same implementation, and they exclude the three list overlays. [Whole-file verification](../tools/otmatch/dos/verify_dos.py) still counts every difference.

#### Which parts of the Genus libraries differ?

The [object comparison](../tools/otmatch/dos/compare_objects.py) now reads the two version numbers each library returns. The original EXEs have known entry points. For the rebuilt EXEs the comparison finds each `GetVersion` function in TLINK's map. It checks the relocated data segment and all instructions around the two version numbers. If the symbol is missing or ambiguous, or the procedure has a different layout, it reports `unknown`. A matching version number alone cannot verify the library.

For an [unlinked library](../src/otdos/README.md#check-a-genus-library), the same comparison finds the public name in the object records and checks the instructions and linker references there. This avoids a trap in a plain text search. In Graphics 2.01, the printable checksum byte immediately after the version is the character `7`, so the file appears to say `2.017`. The routine returns 2 and 1. The checker reads only the version procedure. It does not establish that the rest of the library is complete or that TLINK will select the same modules.

We compared the 80 linked modules from the private kits with the original resident code. The Kernel modules appear in a different order. For example, the disk memory manager is in row 6 of the games and row 27 of the tested link. We paired the modules using their code, sizes and the functions other modules call. In the 65 pairs of equal length, all 539 external far calls and one far jump identified by four-byte external references reached the expected modules. The 88 distinct symbols had consistent destinations. This held for all three games.

| Modules per edition | Original bytes | Rebuilt bytes | What differs |
| --- | ---: | ---: | --- |
| 49 with differences confined to linker fields | 47,822 | 47,822 | Addresses for the linker to resolve |
| 16 with other changes at the same size | 18,498 | 18,498 | Instruction encodings, version values and text code |
| 15 with different sizes | 14,655 | 16,535 | Nine Kernel modules, one Effects module and five Text modules |

In the 65 equal-length pairs, the 895 loader relocations agree in position and order within their respective modules. Comparing from each module's start gives 4,024 differing bytes on diskette, 3,691 on CD and 3,620 in the demo. Each has **210 differences outside the 2,495 address fields**.

* In the Kernel, 181 bytes differ across 65 instructions on AX. The game sign-extends an eight-bit constant, and the kit uses the full 16-bit constant. Both decode to the same 52 comparisons, 12 bitwise AND operations and one subtraction. The encoding still matters for a byte match.
* Three bytes identify library revisions. One sets the image header's minor version. The other two occur in `fxGetVersion` and `txGetVersion`.
* Four bytes change the initialization of a ROM font. Another 22 change which stack slot the CGA text routines use.

These comparisons explain the differences. The [whole-file results](#linking-with-all-five-libraries) count every byte at its actual file position.

#### Do all five libraries use the same assembler settings?

The three original games show the same split. Consider arithmetic on AX where the constant fits in a signed byte. For these instructions the assembler can use a one-byte constant that the processor expands to a word, or a two-byte constant in an instruction specific to AX. Both instructions occupy three bytes.

| Linked code in each edition | One-byte constant | Two-byte constant |
| --- | ---: | ---: |
| Kernel 2.02 | 124 | 0 |
| Graphics 2.01 | 0 | 79 |
| PCX 5.01 | 0 | 8 |
| Effects 2.03 | 0 | 20 |
| Text 2.03 | 0 | 43 |
| Trial link with all five available libraries combined | 0 | 278 |

We checked `ADC`, `ADD`, `AND`, `CMP`, `OR`, `SBB`, `SUB` and `XOR` with constants from −128 through 127. In the equal-length Kernel pairs, the operations, operands and instruction positions agree at all 65 sites. Changing the choice of encoding accounts for all 181 differing bytes at those sites. Even the comparison with zero added in `fxCreateMask` at offset `009B` uses the two-byte constant.

[Microsoft’s MASM 6.0 guide, Appendix A.2.3](https://www.pcjs.org/documents/books/mspl13/masm/mpguide/) describes a change in the default encoding that predicts this split. MASM 6.0 remains a candidate for Kernel 2.02. The [6.1 guide, Appendix A](https://www.mikrocontroller.net/attachment/450367/MASM61PROGUIDE.pdf#page=291) limits the older behavior provided by `NOSIGNEXTEND` to `AND`, `OR` and `XOR`. That option alone is a poor test for the many comparisons. The [surviving object records](#identifying-genus-calls) do not identify the exact assembler.

We tested MASM 5.10 with each of the eight operations above and every constant from −128 through 127. All 2,048 instructions used the two-byte constant. That agrees with the earlier kit. It leaves the 124 Kernel instructions in each game unexplained by this assembler's default settings.

#### How can I recognize a later GX Kernel?

A kit labeled 2.0 may have received an update. Check the version returned by `gxGetVersion` and look at the module names in the library or the map. Two copies of the Genus header `GXLIB.H` explain which names to look for. The dates below are the file dates recorded by the archives.

| Header | Palette conversion | Dithering | Display palette |
| --- | --- | --- | --- |
| [July 1, 1992](https://discmaster.textfiles.com/view/20189/2015-02-12.fidonet.org.ua.tar/fidonet.org.ua/pub/sources/pcxt501c.arj/INCLUDE/GXLIB.H) | `gxVC.asm` | `gxVC.asm` | `gxDP.asm` |
| [November 15, 1992](https://discmaster.textfiles.com/view/2956/9-Digit%20Zip%20Code%20Directory%20%28American%20Business%20Information%29%20%28ABIZIP-12%29.ISO/z4src.zip/GXLIB.H) | `gxCP.asm` | `gxSM.asm` | `gxDP.asm` adds two border color routines |

In the July header, seven calls share `gxVC.asm`. Of those, only `gxSetConvertPalette` is used by the game. [The title screen](../src/otdos/splash.c) sets the 256-color and 16-color palettes. The three TLINK maps mark the other six calls idle. Linking a single function brings in that whole 4,150-byte module. In the November header only `gxVirtualConvert` remains in `gxVC.asm`. This split could explain why the original games need just 1,850 bytes in row 4. Both calls in each game reach offset `058A` measured from the first byte of that row.

There is a second way to check the header against the games. All three originals have two extra routines in resident row 7. The 34-byte getter at `05AB` reads a byte and the 39-byte setter at `05CD` writes it. At `03CD` and `0426`, the palette code loads the same byte into BH and calls the [BIOS border color service](https://fd.lod.bz/rbil/interrup/video/101001.html). The November header calls the routines `gxGetOverscanColor` and `gxSetOverscanColor`. Together with 34 additional bytes in the palette code, they account for the entire increase from 1,417 to 1,524 bytes.

These clues narrow the search. The November header does not specify the Kernel revision. Only a link and a full comparison can confirm a candidate.

**Can another program with Kernel 2.02 confirm the split?** The ClipFace viewer in [*aneCDote* volume 1, issue 3](https://archive.org/details/npp021b) identifies Kernel 2.02, Graphics 2.01 and PCX 5.01. In `CLIP/VIFACE.EXE`, the palette code starts at file offset `0xF626`. The next module starts at `0xFD60`, exactly 1,850 bytes later. All 858 instructions have the same positions, lengths and mnemonics as row 4 in each game. The 2,306 bytes of palette data also agree, starting at `0x1EAE8` in the viewer.

Each game differs from the viewer in 172 bytes of this code. DOS relocates 25 segment words at the same positions in both files. Another 41 words point into the palette data at the same relative offsets. That accounts for 132 bytes. The remaining 40 come from 14 comparisons of AX against values from zero to five. The viewer uses the AX instruction with a 16-bit constant. The games use a sign-extended 8-bit constant. Both encodings take three bytes. This supports the smaller palette module and shows why even the correct version number cannot establish an exact match.

In [issue 4](https://archive.org/details/anecdoteV1N4), the three copies of `DISP_NIP.EXE` are identical and identify Kernel 2.02 and Graphics 2.01. The new `CLIPFACE.EXE` identifies Kernel 2.05. Neither issue lists any Genus libraries, objects, installer archives or patches. The viewers serve only as comparison files.

**Why does the disk memory manager move?** TLINK's map lists the selected modules in the order they occur in each library. The [2.00 Kernel](https://discmaster.textfiles.com/view/29626/ibm0080-0089/ibm0081.tar/ibm0081/GXKERNEL.ZIP/GXLIB.LIF/GX_CL.LIB) and [2.01 Kernel](https://discmaster.textfiles.com/view/20189/2015-02-12.fidonet.org.ua.tar/fidonet.org.ua/pub/sources/pcxt501c.arj/LIB/GX_CL.LIB) contain the same 34 module names. Only the first 32 are in alphabetical order. Version 2.00 ends with `gxVR` and `gxSD`. Version 2.01 ends with `gxDM` and `gxXM`. An [earlier Genus makefile](https://discmaster.textfiles.com/view/20189/2015-02-12.fidonet.org.ua.tar/fidonet.org.ua/pub/sources/pcx4_00s.arj/GX/ASM/GXLIB) uses Microsoft LIB to remove and add back each object it assembles. This could explain why a few modules changed position between updates. The makefile dates from 1990. The 1992 build commands remain unknown.

We tested that update procedure with the 34 objects in Kernel 2.01. A fresh library in alphabetical order had the right size and different contents. With Microsoft's LIB 3.10, replacing `gxDM` and then `gxXM` with the same objects moved them to the end. All 62,295 bytes then matched the kit, including the library dictionary.

If Genus rebuilt the Kernel in alphabetical order with `gxCP` taking over palette conversion from `gxVC`, rows 4–7 would be `gxCP`, `gxCV`, `gxDM` and `gxDP`. With that change to the comparison, 65 of 80 module lengths agree across all five libraries in each game. The build keeps the libraries and their contents in their original order.

The DOS loader gives us a second check. Each relocation in code identifies a segment address that DOS adjusts at load time. Reading those addresses in order gives the same sequence of destination modules in 76 of the 80 pairs. The other four account for all 30 extra code relocations. Compared with the games, the 2.01 palette conversion module has 34 more references to `gxVR` and five more to data. The data references in `gxDP`, `gxPA` and `gxSB` fall by four, three and two respectively. This holds for all three editions.

#### What changed in the nine Kernel modules with different lengths?

The table compares the 2.01 kit with the code in all three DOS editions. The row numbers refer to the original EXEs. A row contains a whole library module, including functions that the game never calls.

| Row | Module | Kit bytes | Game bytes | What changed |
| ---: | --- | ---: | ---: | --- |
| 4 | `gxVC` → `gxCP` | 4,150 | 1,850 | Palette conversion can link separately from virtual image conversion. |
| 6 | `gxDM` | 1,308 | 1,347 | Disk pages keep track of unsaved changes and the original allocation address. |
| 7 | `gxDP` | 1,417 | 1,524 | The display palette also sets the border color. |
| 14 | `gxOL` | 1,917 | 1,922 | Closing a directory succeeds without asking DOS to close a file. |
| 15 | `gxPA` | 495 | 419 | Pixel calculations use fewer instructions and support space at the end of a screen row. |
| 19 | `gxSB` | 481 | 563 | Two new routines set and clear a flag for the shared buffer. |
| 20 | `gxSD` | 1,383 | 1,422 | Display setup reads the row length from the BIOS. The mode check can be disabled. |
| 23 | `gxSV` | 419 | 448 | The Trident display path changes a graphics controller setting. |
| 28 | `gxXM` | 1,010 | 1,061 | Extended memory gets the same page and allocation fixes as disk storage. |

We ran the individual 16-bit routines with simulated BIOS, DOS, memory and video hardware responses. These tests tell us what the instructions do for the inputs we supplied. Only a full link can establish a byte match.

**Why load both palettes?** [ShowSplash](../src/otdos/splash.c) supplies 256 colors from one picture and 16 from the other. The conversion routines find the closest entry in the requested table by adding the squares of the red, green and blue differences. Ties go to the first entry. The display routine programs the hardware with just the active table.

The kit and each game passed six palette round trips, 1,200 RGB searches and 192 EGA color searches. We used two sets of test colors with duplicates and an all-black set, including all 64 EGA colors for each set. This supports the module split above. The [library checker](../tools/otmatch/dos/compare_objects.py) reads the public definitions in both possible modules. It requires one definition of `gxSetConvertPalette` and checks the entry offset when the code otherwise agrees.

**What happens when two slots hold the same page?** Both memory managers cache four 16 KiB pages. We read a page into one slot, changed the same page in another slot, then read it through both slots. In 2.01 the first slot returned stale data whenever its slot number was higher. That happened in 12 of 24 tests across the two managers. The three games returned the updated page in all 72 tests, without rereading it from storage.

The games invalidate the stale copy and track unsaved changes separately from read or write access. In a second test we changed a page, requested it for reading, copied it to a second slot and replaced both slots in turn. The kit wrote the page back on the switch to reading. The games waited until the second slot was replaced. All 96 sequences preserved the full page.

The managers also keep the original four-byte allocation pointer for freeing the buffer. When the allocator returned `3000:0015`, the games used segment `3002` for the buffer and returned `3000:0015` to the allocator. The kit raised a divide error for every nonzero offset tested (1, 15, 16, 21 and 31). This helps explain the four extra bytes in each manager's [data area](#where-do-the-extra-366-data-bytes-come-from).

**Why would a 640-pixel row take 672 bytes?** Some video cards leave unused space between rows. In the 256-color mode preferred by [StartVideo](../src/otdos/video.c), pixel (13, 100) on such a card starts at byte `100 × 672 + 13 = 67,213`. The kit uses the visible width and gets 64,013. The games read the BIOS row length in `gxSetDisplay` and use it when locating the pixel.

Across four packed 256-color modes, four row lengths and 42 positions per combination, all 2,016 checks passed in the games. The kit missed 432 of 672. A 16-color mode tested separately kept its fixed calculation. All 14 pixel routines dropped their stack frames. Eight routines shrank by eight bytes each, three shrank by six each and the three that now load the row length grew by two each. Together these changes save 76 bytes.

**What do the smaller changes do?**

- `gxCloseLib` now accepts a directory (type zero). Types 1 and 2 still close the DOS handle. Other types return −12. The new test takes six bytes and a shorter jump elsewhere saves one.
- In row 19 the routine at `01DD` returns −999 if the flag is already one. Otherwise it sets the flag to one and succeeds. The routine at `020F` clears it. We found no direct game calls to either routine. Their names and intended callers remain unknown.
- With `gxModeCheck(0)` the games can skip the BIOS read after a mode change. The kit always reads back the mode. With checking enabled both return −6 if the BIOS reports a different mode.
- For a Trident card, row 23 reads sequencer register 11 and changes bits 3 and 2 of graphics controller register 6 to binary `01`, preserving the other bits. This held for all 256 initial values in each game.

#### Which Effects and Text modules changed size?

For the two add-ons, these are the code lengths to check in a trial link. We paired the names in TLINK’s 2.02 maps with the corresponding rows in all three games. Each row number below belongs to the original file.

| Library | Module in the tested kit | Row | Kit 2.02 bytes | Game 2.03 bytes |
| --- | --- | ---: | ---: | ---: |
| Effects | `fxCM.asm` | 52 | 529 | 598 |
| Text | `txBV.asm` | 59 | 520 | 518 |
| Text | `txLH.asm` | 63 | 188 | 180 |
| Text | `txPE.asm` | 66 | 761 | 790 |
| Text | `txPP.asm` | 70 | 754 | 787 |
| Text | `txPS.asm` | 71 | 1,203 | 1,226 |

These six changes account for the 69 bytes missing from Effects and the net 75 missing from Text. Other modules have [different instructions at the same length](#which-parts-of-the-genus-libraries-differ), so matching these sizes alone cannot establish a match.

#### Could we reconstruct the missing Genus revisions?

**Yes. All three games match with libraries built from [our assembly source](../src/genus/README.md).** It covers the 80 modules the games use. No Genus files go into the build.

* **31 modules changed after the older kit.** We disassembled them from the games, using the older modules as a guide to names and structure. The finished games are the check.
* **The other 49 match the older kit.** We compared each rebuilt object with Genus's own. The code, data, public names and linker references agree, and the far references are in the same order.
* **Both assemblers are needed.** Turbo Assembler gives `grDL`, `grEQ` and `grPP` the right code but writes the linker records in another order, which changes 419 bytes in the EXE header. Microsoft's assembler matches those too.
* **The assembly corrected our C.** The arguments of `gxPutImage` are image, operation, column, row and page. The last argument of `gxVirtualDisplay` is a page. We had two of these wrong. The game passes zero for each, so the bytes had always matched.

The rest of this section describes the work before the reconstruction.

All three games need the same 31 code modules investigated. The group contains 21 Kernel modules, two Effects modules and eight Text modules. The other 49 agree outside the address fields that TLINK fills. A reconstruction would also need the right data, module order and linker references. A linked module can include routines that the game never calls. The executables give us no code for modules TLINK left out.

**Can a reconstructed module pass the same checks as a vendor object?** We tried the two transparency routines in `fxSK` privately. The setter chooses the palette index to leave transparent. The getter returns it to the image and mask routines. Both use the same word declared by `fxSE`. The [Microsoft tools distributed with the MS-DOS 4.0 sources](https://github.com/microsoft/MS-DOS/tree/main/v4.0/src/TOOLS) reproduced the module in two steps.

1. MASM 5.10 assembled the two procedures in the large memory model with Pascal calling conventions. The 246-byte object included all 71 bytes of code, the two public entry points and four linker references.
2. LIB 3.10 added the [library module name record](https://www.os2site.com/sw/dev/openwatcom/docs/omf.pdf#page=25). All 257 bytes of the archived module matched, including all 12 record checksums. Combining it in the original order with the other 26 objects from the older kit reproduced all 36,625 bytes of Effects 2.02.

For the other four libraries we tested the librarian alone. Repacking the original members in their existing order reproduced all four files, including their indexes. LIB listed `grVP` but failed to extract it by name. We used LIB to remove the other 15 members from a temporary copy and included the resulting single-member library. These tests identify compatible tools. The vendor's exact tool versions remain unknown. `fxSK` already agreed with the games, so this experiment leaves all 31 differences open.

The two mask routines in `fxCM` show what we can learn from a linked copy. Together they grow from 529 bytes in Effects 2.02 to 598 in each game.

* `fxCreateMask` adds 39 bytes of setup and 28 bytes of cleanup. When both images use the same nonzero storage type, the source gets the first two of four slots and the mask gets the other two. The common exit restores access to all four slots for each image, including on error. We checked all 16 pairs of storage types 0 through 3 in each game.
* `fxCreateBitmapMask` adds one byte for a longer branch and one net byte in the loop for packed, two-bit pixels. In 2.02 the inner and outer loops both count down in CX. The game counts the four pixels in each byte in BL and uses CX for the number of bytes.

With transparent color 1 and the two input bytes `1B FF`, each game returned `30 00`. The older library wrote `B3`, wrapped its byte counter and had yet to return after 1,000 instructions. In a separate test, each game's routine processed all 256 byte patterns for each of the four transparent colors. All 3,072 output bytes agreed with a pixel-by-pixel calculation. We ran the routines in isolation. This does not establish whether the game displays two-bit images.

#### Which Text revision shipped in the Amazon Trail demo?

The 1995 CD includes another DOS game at `DOSDEMO/AMAZOND/AMAZON.EXE`. Its version routines report **GX Text 2.03 with GX Kernel 2.01**. The two libraries could be updated independently. The Text version routine in row 79 writes 2 and 3 to its caller's two words, just as row 75 does in Oregon.

The games share 24 Text modules covering 14,935 of Oregon's 15,722 bytes. These are Oregon rows 57–61, 62–79 and 81, corresponding to Amazon rows 60–64, 66–83 and 84. All 197 loader relocation positions agree. Comparing the modules directly gives 667 differing bytes on diskette, 609 on CD and 667 in the demo. The differences are in address fields. We checked the destinations of 107 far calls, one far jump and 17 callbacks.

All five Text modules that grew or shrank since 2.02 have the same lengths in the two games. For example, `txPutChar` starts at `0336` in both, up from `031F` in the older library. The extra 23 bytes precede it in the string drawing routine. The demo is useful for comparison. It supplies no input to the build.

#### How can I check a candidate Genus library before linking?

The [kit check](../src/otdos/README.md#check-a-genus-library) compares the assembler modules against the original EXE, even if the other libraries are missing. It pairs module names with resident segments and checks code length, DOS segment relocations and the bytes outside object-file references. A complete link is still needed to check the values of those references, data, library order and the rest of the file.

We tested this against three linked builds using the older kit. The TLINK maps located the same 80 modules in each build, with 82,855 bytes of code. Ten far jumps in the objects became near jumps with two leading padding instructions in the EXE. Nine belong to `grDL` and one to `fxIV`. Each target is inside its own segment, so DOS has no segment address to relocate. The checker verifies both the padding and the destination from the object's linker record. All 80 comparisons passed against each build made with those libraries. Against each original, [49 passed and 31 differed](#which-parts-of-the-genus-libraries-differ).

**What do the addresses tell us?** A library object names the routine a call should reach. The executable has the address instead. For a caller with the same length, relocation positions and local jumps, the checker follows each direct far call or jump with a matching opcode and an external symbol with no added offset. It compares the destination's row and offset within the row to the symbol definition in the kit. A routine can move even if every caller keeps its original instructions.

* With the older kit's own link maps supplying the module order, all 622 destinations agreed in each of the three trial builds.
* In each original, the 65 equal-length modules supplied 539 calls and one jump. The jump goes from `txPC` to `txVirtualChar`. All 540 reached the expected module. Of those, 414 reached the kit's entry offset too. The other 126 led to 19 moved routines in modules that changed size. Every occurrence of each name led to the same entry in all three games.

For example, 34 references to `gxBumpXGA` point to offset `0055` in row 23. The kit defines it at `0038`. The same 29-byte increase moves `gxResetXGA` from `017A` to `0197`. A proposed replacement can now be checked at both entry points. This test cannot establish how either function works or recover routines absent from the linked EXE.

#### What changed in GX Text 2.03?

The 2.02 kit and the three DOS games differ in eight of the 26 Text modules the games use. Five change length. The differences below are in the library, so changing the game's calls to [draw a label](../src/otdos/label.c) or [load a font](../src/otdos/startup.c) cannot reproduce them.

| Module | Change in the game |
| --- | --- |
| `txBV`, `txFF` | Initialize the [font](../src/otdos/genus.h)'s fixed spacing to the maximum character width. The ROM font gets 8 pixels. The buffer loader gets the width from the font file. Both still start with zero extra space between letters. |
| `txLH` | Read the same 84-byte font header with DOS function `3Fh`. The game omits eight bytes that saved, reloaded and restored the same data segment register. |
| `txPS`, `txPE` | The string routine saves the display's plane count. For a one-plane display the EGA routine turns each nonzero ink or paper color into 15 and leaves zero alone. |
| `txPG` | Both CGA routines now keep the distance to the next screen row in their own temporary word. The older routines reused the word that held the spacing between letters. |
| `txPP` | Keep the image pointer and pixel mask available when crossing a 64 KiB boundary in a 16-color image. |
| `txSD` | Report minor version 3. |

**Which details matter for a reconstruction?** We tested 256 widths in the font loader, all 256 values of the plane-count byte, and 1,536 combinations of plane count, ink and paper per game. The ten CGA loops also gave the right next-row addresses in 2,000 trials per game. Their step alternates between 8,192 bytes forward and 8,112 bytes back. This moves between the two sets of scan lines, advancing 80 bytes every two rows. Only the game's routines preserved the spacing word during those tests.

**The extra display check never reports an error.** In all three games, `txCPutString` skips the new comparison when the display number is zero or positive. The only numbers that reach it are negative. All of them pass the signed test for a number at most 40. The unreachable error is `gxERR_BADDISP` (−6). A separate, reachable check in `gxGetDispStruc` rejects out-of-range numbers. Removing the redundant test would lose 13 original bytes.

**Why preserve the image pointer?** In a 16-color image, each pixel has one bit in each of four planes. Together the bits give its color. When adding the stride wraps a 16-bit offset, `gxBumpVirtual` needs the image address in DX:AX. The older drawing routine leaves the operation and pixel bits there. The game's routine supplies the address and restores the mask after the call.

We ran the pixel loops with each executable’s own `gxBumpVirtual`, using conventional memory and an 80-byte stride. We started just after the address lookup and left unused emulator memory at zero. That matters when the old routine reads from the wrong pointer. The control drew a pixel with all four planes in one segment. We then put a segment boundary after the first, second or third plane. With eight bit positions, 16 colors, four initial byte patterns (`00`, `55`, `AA`, `FF` in hex) and four drawing operations, this gave **6,144 comparisons per executable**.

| Drawing operation | Different from control with the 2.02 kit | Different from control in each game |
| --- | ---: | ---: |
| Set | 1,344 | 0 |
| AND | 384 | 0 |
| OR | 192 | 0 |
| XOR | 384 | 0 |

For example, set the leftmost pixel to color zero in four bytes that each start at `55h`. The high bit in each is already clear. When the second plane starts at a segment boundary, the old code turns the last three bytes into zeros. All three games preserve all four bytes. These tests compare the same operation on either side of a boundary. They do not establish whether the game reaches that boundary during play.

#### How do the text alignment arguments work?

In `txSetAlign` the first argument goes in the high byte of the font's alignment word and the second in the low byte. For horizontal writing, `txPutString` subtracts half the string width from x when the high byte is 2. A low byte of 2 subtracts the font ascent from y. A low byte of 4 subtracts half the height. That distinction explains why [the loss report](../src/otdos/warning.c) uses `txBASE` to place each line on a baseline.

The DOS Graphics and Text kits label the alignment modes differently. The calls here use the names in `TXLIB.H` from GX Text 2.02. We tested the alignment instructions in each Oregon EXE and the Amazon demo with 768 combinations of anchors, coordinates, string widths and font measurements. All gave the expected coordinates for unrotated text. In the same 768 cases per Oregon edition, `txWrapString` temporarily selected top-left placement and restored the previous alignment and drawing operation. The tests exercised those sections of the original routines in isolation.

#### Where do the extra 366 data bytes come from?

TLINK places the first GX Graphics data 366 bytes later with Kernel 2.01. We can account for that shift by following the addresses the original functions use. The starting offsets in the data segment are `3A2A` for the diskette, `3A9E` for the CD and `3510` for the demo. Each original has the same distances from that point.

| Data identified by its use | Original start relative to Kernel data | Inferred original bytes | Kernel 2.01 map bytes |
| --- | ---: | ---: | ---: |
| Conversion tables | `0000` | 2,070 | 2,448 |
| Disk paths and slots, including alignment | `0816` | 108 | 104 |
| DOS directory search buffer | `0882` | 128 | 128 |
| Kernel identification and shared data | `0902` | 6,018 | 6,014 |
| Random seed | `2084` | 4 | 4 |
| Extended memory manager | `2088` | 60 | 56 |
| **Total** | | **8,388** | **8,754** |

The original palette routine points to its last 256-byte table at `0716`. The disk manager uses the next byte at `0816`. At `0902` we find the Kernel 2.02 identification text. The first graphics routine writes four pattern bytes starting at `20C4`. The 2.01 link places that graphics data at `2232`, and the first 374 bytes there match the original in all three editions.

The conversion area shrank by 378 bytes while three other areas grew by four bytes each. The table uses the original order for comparison. The rebuilt map orders the modules differently. The original boundaries are inferred from code and data, so the exact ownership of padding remains uncertain.

#### Why does the hunting bullet bring in two drawing modules?

The [hunting game](../src/otdos/hunt.c) draws a single filled circle for the bullet. None of the game modules calls the pie or polygon functions directly. Yet all three originals contain both functions. The two versions of GX Graphics explain why.

| Caller | What the original calls | Location in each original |
| --- | --- | --- |
| `LoadHuntSheets` | `grDrawCircle` | Overlay 100, offset `0B69` |
| Circle and ellipse module (`GRDE`) | `grDrawPieSlice` | Resident row 32, offset `0347` |
| Arc and pie module (`GRDA`) | `grDrawPoly` | Resident row 31, offset `08FC` |

GX Graphics 2.01 has the same three calls at those offsets. In 2.00, `GRDE` has no reference to `grDrawPieSlice`. TLINK can omit both `GRDA` and the polygon module `GRDP`. We checked the references in the library objects and the destinations of the relocated calls in the EXEs. This explains what TLINK includes even if the game never takes a particular branch.

IBM tapes 81 and 82 supply a complete earlier set. Two independent extractions agreed on the five large-model C libraries. All 2,036 object records in their 141 modules passed their checksums. The linked version routines identify Kernel and Graphics 2.00, PCX 5.00, Effects 2.02 and Text 2.02. The last two files are identical to the ones in the regular build.

We built all three games with that set, then repeated the link with the same game objects and different combinations of the libraries. Each row gives the result in all three editions. Only the first row uses the regular kit throughout.

| Libraries from the earlier set in place of the regular versions | Genus modules | Genus code bytes |
| --- | ---: | ---: |
| None | 80 | 82,855 |
| Kernel only | 80 | 82,427 |
| PCX only | 80 | 82,896 |
| Graphics only | 78 | 78,627 |
| Kernel and PCX | 80 | 82,468 |
| All five | 78 | 78,240 |

The older Kernel also changes the module order. For example, `GXDM` moves from row 27 to row 5. The games have it in row 6. With all five earlier libraries, the EXEs differed from the originals in 233,374 bytes on diskette, 234,755 on CD and 215,237 in the demo. The lower counts obscure the loss of two modules present in every original. Restoring the regular kit reproduced all three previous builds byte for byte.

#### DOS startup tests

We ran the installed and rebuilt EXEs separately with copies of the same game files in DOSBox-X. Both read the title animation, button graphics and high-score screens. We compared the archive name, seek positions, seek origins and requested read sizes in the emulator's file log. Each row covers one pair of runs. The numbers agree for both files, in the same order, including the archive open.

| Edition and display | Archive | Opens | Seeks | Reads |
| --- | --- | ---: | ---: | ---: |
| Diskette 3.0, 16 colors | `OREGON.GXL` | 1 | 1,219 | 1,198 |
| Diskette 3.0, 256 colors | `OREGON.GXL` | 1 | 1,025 | 1,004 |
| CD 3.0.1, 16 colors | `OREGON.GXL` | 1 | 1,278 | 1,258 |
| CD 3.0.1, 256 colors | `OREGON.GXL` | 1 | 1,085 | 1,065 |
| Demo, 16 colors | `DEMO.GXL` | 1 | 917 | 894 |

To repeat the test, use separate installation copies for the two EXEs. Start DOSBox-X with [the project's DOSBox settings](../tools/period/win16/dosbox.conf) and the options `-time-limit 13 -log-fileio -set "log files=debug"`. Capture the console output for each run and compare the `FILES:` lines for the GXL archive. After mounting and selecting the game directory, pass each of these lines as a separate `-c` command at launch so the timer includes no typing delay. The last line forces 16 colors.

```bat
config -set cpu cycles=32000
autotype -w 3 -p 1 space , space , space , space , space , space
oregon /16
```

For 256 colors, run `oregon` without the switch. With no `OT.CNF`, the diskette selected 256 colors and the CD selected 16. To test automatic color selection on CD, we gave each copy a separate 46-byte settings file with both drivers set to `NOSOUND`, travel speed 1, hunting time 60 and the last word zero. The demo always requests 16 colors. The title and score pictures had the extension `.PC4` for 16 colors or `.PC8` for 256.

In a separate CD run without `/16` or a settings file, the rebuilt program reached only the title assets within 13 seconds. Its first 1,224 archive operations agreed with the original. Repeating the pair produced all 2,537 operations in both. With no keystrokes and a 14-second limit, both stopped at the same 1,224 operations. The [splash screen](../src/otdos/splash.c) waits up to ten seconds for input. The shorter run is consistent with that timeout. The trace cannot establish whether the key was received.

The first overlay read covers the ten modules from startup through the high scores. Both programs then requested the product, journal, image, dialog, button and animation modules in the same order and sizes at their respective file locations. These checks do not compare the displayed pixels, sound, a complete journey or the whole EXE.

#### Testing three Genus libraries

In an earlier trial we built all three games from a clean checkout of the staged sources using private copies of GX Kernel 2.01, GX Graphics 2.01 and PCX 5.01. TLINK 5.1 selected 25 Kernel modules, 13 Graphics modules and eight PCX modules. Each partial link contains 59,648 bytes of Genus code. Six Effects and twelve Text functions were unresolved.

The table compares each linked Graphics and PCX module with its own original segment. All 21 have the original length and the same DOS relocation positions. The partial links put the first Graphics module one directory row earlier, so we compared by module name and offset within the segment. Each number in the last three columns counts **bytes that still differ**.

| Library | Code bytes | Bytes in address fields | Diskette | CD | Demo |
| --- | ---: | ---: | ---: | ---: | ---: |
| GX Graphics | 26,657 | 3,060 | 2,229 | 2,268 | 2,185 |
| PCX | 5,268 | 406 | 204 | 198 | 177 |

Every difference falls in an address field identified by the library's object records. All 28,459 bytes outside those fields match per game. The nine modules contributing Graphics and PCX data occupy 5,140 bytes plus one alignment byte. Their differences also fall in address fields. We still count the differing bytes. A complete link must reproduce the addresses as well.

**Kernel 2.01 resolves the calls but changes the code.** For example, `gxSetVirtualHeader` in the library writes 1 to the byte at offset 2 of the image header. The same routine in all three games writes 2. The game’s Kernel identifies itself as 2.02. A complete set of function names alone would miss this difference.

### Identifying Genus calls

The [game interfaces](../src/otdos/genus.h) and [archive declarations](../src/otdos/gxfile.h) use the names and calling conventions in the 1992 [Kernel](https://discmaster.textfiles.com/view/20189/2015-02-12.fidonet.org.ua.tar/fidonet.org.ua/pub/sources/pcxt501c.arj/INCLUDE/GXLIB.H), [Graphics](https://discmaster.textfiles.com/view/20189/2015-02-12.fidonet.org.ua.tar/fidonet.org.ua/pub/sources/pcxt501c.arj/INCLUDE/GRLIB.H), [PCX](https://discmaster.textfiles.com/view/20189/2015-02-12.fidonet.org.ua.tar/fidonet.org.ua/pub/sources/pcxt501c.arj/INCLUDE/PCXLIB.H), [Effects](https://discmaster.textfiles.com/view/29626/ibm0080-0089/ibm0081.tar/ibm0081/GXFX1.ZIP/INCLUDE.LIF/FXLIB.H) and [Text](https://discmaster.textfiles.com/view/29626/ibm0080-0089/ibm0081.tar/ibm0081/GXTEXT2.ZIP/INCLUDE.LIF/TXLIB.H) headers. Our own structures describe the fields the game uses. The original development headers remain outside this repository.

The 1994 summaries in the [X2FTP archive](https://archive.org/details/X2ftpArchive) describe newer interfaces. In particular the 1992 kits call the two text functions `txPutString` and `txWrapString`. Effects uses `fxPutImage` for the visible page and `fxImageVirtual` for an offscreen image. The earlier names are the closest documented choices. Matching the number of arguments alone cannot establish a spelling.

The `far pascal` declarations describe how callers pass arguments and who removes them from the stack. The 1992 kernel header groups the random-number functions under `gxSR.asm`, and the graphics header groups the drawing settings under `grGA.asm`. Every Genus entry point called directly by the game saves DS, ES, SI and DI in that order after making room for local variables.

**Which assembler did Genus use?** The [1989 Effects makefile](https://discmaster.textfiles.com/view/30126/07.iso/c/c011/1.ddi/MISC/FXLIB) names Microsoft Macro Assembler 5.1. Its [batch file](https://discmaster.textfiles.com/view/30126/07.iso/c/c011/1.ddi/MISC/FXMAKE.BAT) uses `CL` for the large memory model shared by Microsoft C and Turbo C. A [February 1993 catalog](https://discmaster.textfiles.com/view/14384/megacdrom_3.zip/megacdrom_3/BBS/DOORS/SOFTDB1.ZIP/PRODUCTS.DBF) lists MASM 5.x for source customers buying PCX, Graphics, Effects or Text (product IDs 577 and 581–583). [Genus's later catalog](https://discmaster.textfiles.com/view/18153/ftp.srk.fer.hr.tar/ftp.srk.fer.hr/pub/msdos/programming/reviews/gx_gr.zip/GR.TXT) specifies MASM 6.x. All 141 modules in the five trial libraries name an assembly file. None of their object comment records identifies the assembler version. The 1992 build tools remain uncertain.

The diskette uses 29 kernel routines, 23 graphics and input routines, 12 text routines, six effects routines and four PCX routines. The CD and demo omit `gxKeyCheck`. A check of the original relocated far calls found 1,264 calls on diskette, 1,275 on CD and 1,059 in the demo. We grouped destinations by directory row and offset within the row, allowing for paragraph alignment. All 74, 73 and 73 destinations respectively have a far return that removes the number of argument bytes expected from the period declarations. This includes the calls from overlays whose code sizes still differ. The examples below use the diskette offsets.

The diskette [startup code](../src/otdos/startup.c) calls `gxKeyCheck(gxTRUE)` immediately after enabling mouse tracking. We had mistaken this for a page selection. The library map places `GXKEYCHECK` at offset `024C` in the timer module, the exact target in the original. The function returns the previous setting and writes the flag read by `gxDelay`. Correcting the name also stops TLINK from including an extra page selection module on diskette.

**Which timer does the game use?** Both the [July](https://discmaster.textfiles.com/view/20189/2015-02-12.fidonet.org.ua.tar/fidonet.org.ua/pub/sources/pcxt501c.arj/INCLUDE/GXLIB.H) and [November](https://discmaster.textfiles.com/view/2956/9-Digit%20Zip%20Code%20Directory%20%28American%20Business%20Information%29%20%28ABIZIP-12%29.ISO/z4src.zip/GXLIB.H) headers call the zero setting `gxLOWRES`. All four calls to `gxBeginTimer` in each retail game and all three in the demo pass zero. In resident row 3, the routine starts at `002F` on diskette and demo and `0033` on CD. This path reads the BIOS tick count and times a delay loop over 18 ticks. The other path programs the timer through ports `43h` and `40h`.

The [recovered interface](../src/otdos/genus.h) follows the Graphics header's signed `int` declarations for the event mask, line pattern and mouse cursor words. Both the mask and the pattern can have the high bit set. Borland passes the same 16 bits either way. After these corrections and the timer and flag renames, all three linked executables and maps matched the previous builds byte for byte. In the 138 object files, the only differences were timestamps in Borland's source and dependency records and the associated checksums.

In 72 paired CPU tests per edition, the original and the linked timer routines agreed on the previous setting, keyboard requests and return value. We supplied BIOS keyboard replies and used a zero-length delay. With checking disabled there were no keyboard requests. With checking enabled, Escape returned −20 and other keys returned zero. Only the diskette game makes the startup call.

| Call in the recovered source | Resident row and hexadecimal offset | Argument bytes | Purpose |
| --- | --- | ---: | --- |
| `gxSetConvertPalette` | 4 at `0596` | 6 | Set the table used for color conversion |
| `gxSetUserMalloc` | 10 at `00DE` | 12 | Register three memory callbacks |
| `gxLibBuffer` | 12 at `000A` | 18 | Read part of an archived file into memory |
| `gxVirtualDisplay` | 24 at `000E` | 18 | Copy a rectangle from memory to the screen |
| `grTrackMouse` | 34 at `0734` | 2 | Enable cursor updates when the mouse moves |
| `grDisplayMouse` | 34 at `0789` | 2 | Show or hide the mouse pointer |
| `grGetEvent` | 37 at `0164` | 4 | Read an event into the caller's record |
| `pcxGetLibPalette` | 45 at `0348` | 14 | Read a PCX palette from an archive |
| `fxImageVirtual` | 53 at `0008` | 12 | Draw a transparent sprite into a buffer |
| `fxSetKeyColor` | 56 at `0006` | 2 | Select the transparent palette entry for new sprites |
| `txPutString` | 71 at `0050` | 8 | Draw a string at a given position |

The behavior distinguishes routines with similar names. For example, [splash.c](../src/otdos/splash.c) calls `gxSetConvertPalette` twice. With type 4 it copies 48 bytes and with type 5 it copies 768, then it builds color lookup tables. Only `gxSetDisplayPalette` sends the selected palette to the display. In [startup.c](../src/otdos/startup.c), `grTrackMouse` changes a flag tested by the mouse movement handler. A separate flag and rectangle control cursor protection.

The [river crossing](../src/otdos/cross.c) and [raft](../src/otdos/raft.c) both choose palette entry 23 in 256 colors and entry 2 in 16 colors. Row 56 contains the 39-byte setter and a 32-byte getter for the same word. Two other Genus routines, in rows 51 and 52, call the getter. The one in row 51 stores the result in the second word of the effects image, which identifies the `keyColor` field in [FXImage](../src/otdos/genus.h). The [hunting game](../src/otdos/hunt.c) uses separate masks.

Three other routines have particularly strong evidence.

* [Video setup](../src/otdos/video.c) checks for VESA before selecting chipset 7, as in the [1992 Genus example](https://discmaster.textfiles.com/view/15790/Pegasus_Graphics_Universe.iso/programm/sources/gifc.zip/GIFTEST.C). The target at row 17, offset `015D`, rejects higher numbers with error −34 and returns −39 if the VESA probe fails. These are Genus's bad-chipset and missing-VESA errors. Mode index 37 selects VESA 101h. Index 7 selects VGA 12h.
* [Shutdown](../src/otdos/startup.c) checks memory type 3. The memory manager in row 28 locates the XMS driver with interrupt `2Fh` functions `4300h` and `4310h`. Its cleanup routine at `012A` uses the same state as the installer. Genus calls it `gxRemoveXMM`. The disk manager is type 2. The game selects conventional memory on startup.
* `gxOpenLib` at row 14, offset `000E`, takes a directory buffer and its byte count as the last two arguments. It divides a nonzero count by 26 to obtain the number of entries. The game passes a null pointer and zero, selecting the six entries stored inside the [archive record](../src/otdos/gxfile.h).

After correcting the five external names and the storage declarations, all 135 game objects retained their code, initialized data and fixup positions. The external names in the fixups changed. REA found the same partial file for each edition as before, since the libraries that supply these names were still absent.

We also compared [the Genus listings in Dr. Dobb's Journal](https://jacobfilipp.com/DrDobbs/articles/DDJ/1995/9509/9509i/9509i.htm) and [the DOS graphics code in Appendix B of US 6,005,597](https://patentimages.storage.googleapis.com/b3/90/07/c06581584b5f33/US6005597.pdf#page=43). The later examples use other versions of the libraries. For instance, the Dr. Dobb's code passes a 32-bit transparency key where the game passes a word. We retained the game's argument widths.

#### How the game stores pictures and text

A `GXImage` is a 128-byte description of a picture. Its pixel storage is separate. A 23-pixel row in 16 colors uses three bytes per plane, rounded up to four. In 256 colors the same row uses 23 bytes, rounded up to 24. Code that advances to the next row must use this rounded length (`stride`). The fields at decimal offsets 14 and 16 describe the display size in pixels, even when the picture is much smaller.

The kernel stores the minor and major version in separate bytes at offsets 2 and 3. It tracks the memory pages used for banked images, the unpadded row length, two complementary masks for the last byte and the number of rows across all planes. The [header](../src/otdos/genus.h) leaves the remaining 74 bytes private.

The third argument to `grSetFillStyle` controls transparency. In 120 calls per original and per rebuilt EXE, the routine set the flag only for 1 and left all three settings alone for pattern numbers outside 0 through 11. The game's calls request a solid pattern and opaque drawing. Writing these options as C macros kept the earlier object code. With enum constants in the same full build, Borland used two extra bytes to select an item in the diskette store. We have no evidence for the authors' spelling.

We called the original initializer in row 5 with 16 widths, five heights and three display modes in each edition. All 720 calls agreed on dimensions, plane count, row length and pixel address. In the 480 tests using 256 colors, the effects library copied the source header into the sprite and marked the pixels as shared. Releasing the sprite left the source header intact. In 240 separate tests we supplied a four-plane source and a one-plane mask to the initializer in row 51. The release routine passed the embedded mask to the image destructor. We stopped at that call. These tests cover individual library routines, without running a game or a display driver.

The 172-byte font record contains an image of the characters. Row 61 sets two far pointers at offsets 164 and 168. Row 65 subtracts the first character code, looks up the character's offset and width through those pointers and draws from the image at offset 36. These names describe the observed uses of fields the public text header leaves private.

The two spacing fields have different jobs. In the original text library, `txROMFont` sets `spacing` to eight pixels and `txBufferVirtual` sets it to the font's maximum width. Text 2.02 initializes it to zero in both cases. The width routine tests bit `0x10` of `face` before using `spacing` for a fixed character width. The separate `letterSpacing` field starts at zero in both versions.

### Identifying the sound and music interfaces

The audio driver files installed with the game are separate from the routines linked into the EXE. The latter call interrupt `66h`. The [DigPak interface](https://github.com/jratcliff63367/digpak/blob/b6e96f3e1f7e7b184d0a2bff12aede5a22dd565b/DIGPLAY.H) and [assembler source](https://github.com/jratcliff63367/digpak/blob/b6e96f3e1f7e7b184d0a2bff12aede5a22dd565b/DIGPLAY.ASM) identify the digital audio calls in [sound.h](../src/otdos/sound.h) and the memory callbacks in [otalloc.h](../src/otdos/otalloc.h). For example, `MassageAudio` prepares a sample and `DigPlay2` plays it.

A separate TASM 3.1 trial assembled that published interface unchanged. It produced 730 bytes versus the 570 bytes at offsets `0295` through `04CE` in the first resident code segment. Twelve additional routines between `SetStereoPan` and `CheckIn` occupy 160 bytes. At equal offsets 313 of the first 570 bytes differ. Comparing the common routines by name leaves only call and relocation differences. This points to an earlier interface. We used the unmodified source in the [early link trial](#linking-without-the-sound-and-graphics-kits).

The real-mode files in the [1994 audio development kit](https://archive.org/details/digimidi34) give seven music calls their names in [sound.h](../src/otdos/sound.h). Turbo Assembler 3.1 reproduced the code in all three supplied interface objects. In `MIDPAK`, the first four routines and the 12 routines from `RemapChannel` through `RegisterXmidiFile` agree byte for byte with all three games. Those two spans total 223 bytes. The kit adds two clock calls between the spans and handles driver installation differently. Its `DIGPLAY` also differs, at 624 bytes. The guided build uses neither audio interface.

### Checking an audio development kit

The retail drivers identify themselves as DigPak 2.1 (`ADLIB.COM` and `IBMSND.COM`), DigPak 3.0 (`SBLASTER.COM`) and MIDPAK 2.0 (`MIDPAK.COM`). These versions help narrow the search. They do not establish which kit supplied the code linked into the game. In all three editions, `CheckIn` follows `SetStereoPan` immediately at offset `038D` in the first resident code segment. The `DIGPUB33.ZIP` interface lacks `SetStereoPan` altogether. The 1994 kit inserts `SetPlayMode` and other calls here even with `LOADABLE_DRIVERS` disabled.

The game stores driver state and the load and unload routines in two 232-byte blocks. The DigPak block spans `03E7` through `04CE` and the MIDPAK block spans `05AE` through `0695`. Both loaders take a filename. Only addresses and the driver identification strings differ between the blocks. A separate 33-byte `BootstrapMidPak` follows at `0696` through `06B6`. The 1994 kit combines this step with installation in `InitMP`. Neither kit reproduces the complete pair of interfaces.

### DOS file library

The [optional build](../src/otdos/README.md#optional-file-library) uses two unmodified SDK files from different releases. The older `DOSCALLS.ASM` includes the four path and directory routines at the end of the game's library. The later version drops those routines. The older `PROLOGUE.MAC` selects newer processor instructions. The later real-mode macros use 8086 instructions. This combination reproduces the observed code. The authors' particular SDK release is unknown.

| Private input | Source | SHA-256 |
| --- | --- | --- |
| `DOSCALLS.ASM` | `DIGPUB33.ZIP` on [Pegasus 3.0](https://archive.org/details/pegasus3_202505) | `7b513b691af23f40d6b2fd14572b9574c583923b6fc3a35cced1f56b937bdb1c` |
| `PROLOGUE.MAC` | `THEAUDIO/REAL` in [DIGIMIDI.ZIP](https://archive.org/details/digimidi34) | `0c2e98c2c423aac2c5e98ce97e7e4ce963ddf47a89a4bb09ebee1ce7c2e71f68` |

Turbo Assembler's `/ml` preserves C symbol case. Its pass limit affects how much space the assembler reserves for forward branches. With the inputs above, one pass gave 1,919 bytes, two gave 1,727, three gave 1,721 and an unrestricted multipass run gave 1,718. The last run shortened a branch in `tprint`. The [build](../tools/period/dos/compile.bat) uses `/ml /m3`.

The original library occupies offsets `06B7` through `0D6F` of the first resident segment, between MIDPAK and the Borland overlay manager. The distance between its two relocated calls identifies a unique location in each game's DOS relocation table. The [verifier](../tools/otmatch/dos/compare_objects.py) checks that location and counts every unequal byte. In all three editions, six of the 1,721 unlinked bytes differ. All six belong to far addresses in `fload` and `floadpara`. Both calls go to the fourth jump in the memory overlay, the one for [memalloc](../src/otdos/memory.c). The verifier checks that jump against the compiled public symbols and the original jump table.

### Linking without the sound and graphics kits

With the game objects, `C0L.OBJ`, `OVERLAY.LIB` and `CL.LIB`, diagnostic links reported 95 unresolved symbols on diskette and 94 on each later edition. Adding `DOSCALLS.OBJ` resolved both file loaders. That leaves 74 graphics calls on diskette and 73 on the later editions, plus 19 sound and music calls in each game.

TLINK 5.1 still wrote partial files containing the jump tables. In each file, the missing audio modules moved the file library to offset `0295`. Its two calls reached the correct jump, but the paragraph containing that jump was different. Four bytes of the library differed from the game after linking.

A second diagnostic link added the 730-byte DigPak and 421-byte MIDPAK interfaces described above. They resolved 16 of the 19 audio names. Together they occupied 93 more bytes than the two original modules. The remaining calls install MIDPAK, supply the driver and instrument bank, and remove MIDPAK. The kit's `MIDPKAPI.DOC` calls the middle service `BootstrapMidPak`. The game passes the two pointers in BX:CX and DX:SI to interrupt `66h` with AX set to `0710h`, exactly as the document describes. The later kit performs that step inside `InitMP`.

### Reconstructing the DOS sound interfaces

The [private source preparation](../tools/period/dos/audio.sh) uses the routine boundaries described above. DigPak goes directly from `SetStereoPan` to `CheckIn`. MIDPAK keeps the four opening calls and the twelve calls from `RemapChannel` to `RegisterXmidiFile`. Each driver gets a copy of the DigPak installation and removal code, checking its own six-letter name. A separate [33-byte routine](../src/otdos/midstart.inc) passes the two far pointers to the music driver. The call and its argument order are documented. The three C names in [sound.h](../src/otdos/sound.h) are our reconstruction.

The [DOS guide](../src/otdos/README.md#prepare-the-sound-interfaces) identifies the required sources. The preparation step checks their SHA-256 values after converting line endings to LF. The original 1994 kit supplies `MIDPAK.ASM` and `PROLOGUE.MAC`. The earlier file library and the published digital interface come from the other two sources listed in the guide. The tested Turbo Assembler 3.1 has SHA-256 `80534cd6a1e2c2b4376ae3f21954c6dbfa77a6998d5e0bf8b8bee6153f3174ea`.

Turbo Assembler 3.1 assembled both interfaces in one pass with `/ml /DLOADABLE_DRIVERS=1`. TLINK 5.1 then resolved all 19 sound and music symbols. Before adding the Genus libraries, each edition gave the following results in the first resident segment. The offsets are hexadecimal.

| Library | Original and rebuilt start | Length in bytes | Differing bytes | Relocated segment words |
| --- | --- | ---: | ---: | --- |
| DigPak | `0295` | 570 | 4 | `048D`, `04C2` |
| MIDPAK | `04CF` | 488 | 4 | `0654`, `0689` |
| DOSCALLS | `06B7` | 1,721 | 4 | `0846`, `08D4` |

We read far calls at the original and rebuilt relocation positions, including the modules with different lengths. All 117 sound calls on diskette, 117 on CD and 93 in the demo reached the same offsets in the same order within each game module. Each edition calls all 19 entry points used by the game.

The four calls from the sound loaders go to the fifth jump in the memory overlay, `memfree`. The two file calls go to the fourth, `memalloc`. The jump table moves when graphics libraries are missing or have different sizes. The [comparison](../tools/otmatch/dos/compare_objects.py) counts those differences and checks the jump targets in both partial and complete links. With the [C comparison versions](#dos-assembly-and-c-comparisons), a clean export with separately prepared SDK sources and no original EXE available to the linker reproduced all three earlier partial files byte for byte.

Without any Genus libraries TLINK reports 74 unresolved symbols on diskette and 73 on CD and in the demo. With the [first three libraries](#testing-three-genus-libraries) all three editions have 18 left. The [five-library build](#linking-with-all-five-libraries) resolves the remaining calls. Only a successful link produces an EXE for the whole-file verifier.

### What the partial links tell us

These baseline measurements use the sound and file interfaces with **no Genus libraries**. This isolates the Borland runtime and shows where Genus code and data belong. The [three-library trial](#testing-three-genus-libraries) measures the later progress separately.

The [response file](../tools/period/dos/link.bat) puts the sound interfaces and file library before the two resident game modules. It lists the game overlays in the order of the original segment directory. The Borland overlay error handler now starts at `0D70` in both files. With the later interfaces it started 93 bytes too late. The remaining 16,632 bytes in that segment on diskette, 19,264 on CD and 18,517 in the demo agree in length.

To check the Borland libraries we used the map to locate the contributions from `C0L.OBJ`, `OVERLAY.LIB` and `CL.LIB` in the partial file. We compared each with the corresponding bytes in the game, starting at the original segment or library boundary. Each number below counts **bytes that differ**. For example, the diskette C library and overlay error handler occupy 16,632 bytes, of which 226 differ.

| Borland code or data | Diskette | CD | Demo |
| --- | ---: | ---: | ---: |
| Startup code, 661 bytes | 14 | 14 | 14 |
| Rest of `_TEXT` after the file library | 226 | 273 | 256 |
| Overlay manager code, 2,371 bytes | 54 | 54 | 40 |
| Overlay data and stub, 177 bytes excluding gaps | 6 | 6 | 2 |
| Other initialized runtime data, excluding gaps | 12 | 18 | 16 |

Every difference above lies in an address field marked by the Borland object's `FIXUPP` records. The DOS loader also relocates the same words within those contributions in both files. These results support the choice of libraries. The addresses still have to agree in a completed link.

We tested the order of the Borland libraries by swapping only `OVERLAY` and `CL` in a second response file for each game. All three trials used the same objects and guest dates. TLINK selected the same modules and reported the same unresolved calls. With `OVERLAY` first, its 52-byte error handler starts at `0D70`, followed by a one-byte contribution from `OVRHP` and the C library's `ATEXIT` at `0DA5`. Reversing the libraries puts `ATEXIT` at `0D70` and moves the two overlay contributions to the end of `_TEXT`. The segment lengths stay the same. Differences from `0D70` onward increase to 16,213, 18,799 and 18,070 bytes respectively. The DOS relocation positions in `_TEXT` go from exact agreement to six differences per game. This supports the [current Borland library order](../tools/period/dos/link.bat). We also [tested two link orders with all five Genus libraries](#linking-with-all-five-libraries).

We compared 43 diskette overlays, 44 CD overlays and 39 demo overlays with the original lengths and entry positions. Respectively 6,231, 6,347 and 5,064 code bytes differ, all in linker operands. In these overlays TLINK wrote 1,439 of 2,617 relocation entries on diskette, 1,457 of 2,644 on CD and 1,164 of 2,145 in the demo. Each missing relocation refers to an unresolved symbol. The remaining entries appear in their original order. This comparison excludes only the [scroll-bar overlay](#how-we-found-the-missing-instruction).

The original contains 80 additional resident code segments in rows 3 through 82. They have the same lengths and the same 1,060 relocation positions across the three games. The [Genus calls](#identifying-genus-calls) reach the following rows. Their positions suggest a library order but do not establish the order on the original link line.

| Call family | Rows reached by the games |
| --- | --- |
| GX Kernel | 3–28 |
| GX Graphics | 32–40 |
| PCX | 45–48 |
| GX Effects | 51–56 |
| GX Text | 61–82 |

Rows reached directly by game code show only part of each library. Following the DOS segment relocations also identifies internal helpers. For instance, row 32 refers to 41, which refers to 29. The ranges below account for all 80 rows in each edition. Within the proposed kernel range, the only references outside it go to the data group. Each other group refers outside itself only to the kernel and the data group.

| Component | Inferred rows | Code bytes | DOS segment relocations | Version routine | Returned version |
| --- | ---: | ---: | ---: | --- | --- |
| Kernel | 3–28 | 26,827 | 298 | 20 + `020C` | 2.02 |
| Graphics | 29–41 | 26,657 | 403 | 40 + `0056` | 2.01 |
| PCX | 42–49 | 5,268 | 63 | 49 + `0000` | 5.01 |
| Effects | 50–56 | 6,501 | 90 | 55 + `0000` | 2.03 |
| Text | 57–82 | 15,722 | 206 | 75 + `0000` | 2.03 |

Offsets are hexadecimal from the first code byte of the indicated row. We ran the five 49-byte version routines in isolation in each original. All 15 calls wrote the expected major and minor numbers through two separate far pointers, returned zero and removed eight argument bytes. This independently confirms the five labels in the game data. A matching version number alone cannot establish which build of a library the developers linked.

Comparing the trial maps with the original data references also locates **14,336 bytes of missing initialized data**. The block begins after the last game data at offset `3A2A` in the diskette data group, `3A9E` on CD and `3510` in the demo. In the baseline links Borland's overlay data begins there instead. The original's 68 segment relocations in that block target code rows 15, 39 and 70 in 17, 45 and four cases respectively. The remaining two point into the data group. These positions give us another way to test candidate Genus kits.

The DOS loader uses a separate list of addresses in the EXE header. We traced the missing entries in that list too. The 80 Genus code segments account for 1,060 entries, their initialized data for 68, and their segment directory rows for 80. The CD has one more directory entry for its empty overlay. Calls to Genus from `main` and the error handler account for the rest. Comparing the positions within each surviving section, all remaining entries appear in the original order.

| Edition | Original loader entries | Partial link | Missing calls from resident game code |
| --- | ---: | ---: | ---: |
| Diskette | 1,635 | 406 | 21 |
| CD | 1,651 | 419 | 23 |
| Demo | 1,613 | 392 | 13 |

### Original DOS output names and dates

The FBOV header points to a table of eight-byte segment records in the resident image. Immediately after the table TLINK writes a 12-byte name field, a day, a month and a two-byte year. The [identification command](../tools/otmatch/dos/verify_dos.py) displays the name and date. The installed games all have the filename `OREGON.EXE`.

| Original | Record offset in file | Embedded name | Link date |
| --- | --- | --- | --- |
| Diskette 3.0 | `1BBC8` | `oregon.exe` | December 22, 1992 |
| CD 3.0.1 | `1C9A8` | `ot.exe` | April 15, 1993 |
| Demo | `1C1D8` | `oregon.exe` | August 3, 1993 |

The short CD name leaves three letters after the terminating zeros. With the same objects and `ot.exe` as output, changing only the map name from `ot.map` to `trail.map` changed exactly those three bytes from `ot.` to `tra`. Letting TLINK choose the map name also produced `ot.`. This explains the bytes without establishing the spelling of the original command.

The [preparation utility](../tools/period/dos/text.c) saves only the calendar date from this record. With that date on the DOSBox-X clock and the corresponding output name, TLINK 5.1 produced all 16 original bytes in all three complete links. The records still occupy different file offsets. The whole-file check counts every byte at its actual position.

## Macintosh

The [Macintosh Plus build](#using-the-macintosh-plus-resource-manager) now reproduces the order of every resource, directory entry and name. The [CD layout test](#where-was-the-cd-icon-before-distribution) also recreates the differences among the four CD copies. The [SE build with the IIci sound edit](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/README.md#save-the-cd-on-a-macintosh-iici) reproduces the complete CD forks. The single-pass figures below remain useful for anyone using only the standard MPW emulator.

### Where do the Mac files still differ?

The four CDs and diskette 1.0 match in full with the [simulated Mac on Windows](#simulating-the-mac-on-windows). Diskette 1.2 and the demo match there only with some saved handles copied from the originals. This section covers the emulated Macs, whose scripts were removed in December 2026. Links to them open the last version that had them.

The [read-only comparison](../tools/otmatch/verify_period.py) checks the original's digest and counts changes at the same byte positions. All seven builds below have the original length, an empty data fork and identical resource contents. The table counts **bytes**, including those left by the file system and the running application. A single differing byte fails verification.

| Original and release step | File record | Other reserved bytes | Next map pointer | File reference | Saved handles | Total |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [1995, 1996, 1997 and 1999 CDs](#how-did-the-cd-header-match), MPW Shell on the SE, earlier icon layout and Plus sound edit | 0 | 0 | 3 | 2 | 0 | 5 |
| Same four CDs, [IIci sound edit with the calibrated desktop](#opening-the-cd-on-a-macintosh-iici) | 0 | 0 | 0 | 0 | 0 | **0** |
| [Diskette 1.0](#what-changes-with-a-minimal-se-and-a-larger-system-heap), MPW Shell on the SE then registration on a minimal SE with AppleShare and a larger System heap | 0 | 0 | 0 | 0 | 3 | **3** |
| [Diskette 1.2](#how-did-finders-bytes-reach-both-applications), MPW Shell and SetVersion on the SE with the saved icon position | 0 | 0 | 3 | 2 | 119 | 124 |
| [Demo 1.3](#how-did-the-demo-get-its-complete-header), MPW Shell on the SE and final registration on the Plus | 0 | 0 | 4 | 2 | 160 | 166 |

The file record stores information such as the name and [icon position](#can-finder-recover-the-diskette-icon-position). The last three categories describe the state of the Resource Manager when the file was saved. The pointer links to another open file's resource map. The file reference identifies an open file, and handles let the system find loaded resources in memory.

Both diskettes and the demo retain all 162 unused bytes. Diskette 1.0 carries part of the [color artwork](#how-did-the-color-pictures-reach-the-10-header). Diskette 1.2 and the demo carry part of [Finder](#how-did-finders-bytes-reach-both-applications). The demo also matches the entire file record when the Plus installs its registration. Diskette 1.2 matches the file record with `MAC_ICONS=1` at preparation time.

### Single-pass builds

The [MPW table generator](recovery/mac-build.md#placing-tables-in-movable-resources) now takes its values from the C declarations. This removes the object reader that produced the assembler includes. It preserves all game object files, including the control artwork assembled from the two shared arrays.

The [single-pass builds](../tools/period/README.md#macintosh-files) made from each CD produce the same 499,083-byte resource fork and an empty data fork. The SHA-256 of the rebuilt resource fork is `aabbed6bdacff384b0528003fe7c28f241b88d8a7fe0550b01f6b7075a84c38e`. All 423 payloads, lengths, offsets, resource names and attributes agree. This includes the game code and controls.

The reference CD still differs from that output in 923 bytes. The 1995 disc differs in 926. The [comparator](../tools/otmatch/check_mac_comparison.py) counts the entire fork and reports differences separately when the data and map have matching boundaries.

- Rez leaves the reserved header clear in the standard emulator. The 1996 and 1997 copies contain 181 nonzero bytes there, and the 1995 copy contains 184. They include [a file record and fragments also found in MPW tools](recovery/mac-build.md). The [Plus build](#using-the-macintosh-plus-resource-manager) recreates the entire file record with the optional CD layout. The fragments remain unexplained by the build.
- The map differs in 742 bytes. Moving the picture type in the directory accounts for 540 differences. The different order of the program names accounts for 188 more. The remaining 14 bytes are in the duplicate header and saved Resource Manager state. They still count even though each resource can be found by its correct name and ID.

Fifteen CD packaging tests covered five Apple Rez kits and three build orders. The three best single runs produced the same fork. The CD lists the picture type before its first appearance in the data, and stores the segment names in order 1, 23, 22 down to 2 while the segments themselves are in ascending order. A single pass of the tested Rez versions follows input order for both. Appending resources in the standard emulator also changes their offsets because its Resource Manager groups and aligns them. The Plus firmware uses a different update procedure.

Tracing the option handlers in five Apple Rez executables showed that `Resource`, `Data`, `Read` and `Include` all feed the same writer. In a test with Rez 3.2.1, `-RO` changed the read-only attribute, `-RD` suppressed a warning and `-DEBUG` produced a warning that it was ignored. None changed the order.

In all five kits the fresh-file writer emits the length and contents and advances the data position before adding a new type or name. For example, in Rez 3.2.1, segment 11 writes the length at `0BAA` and the data at `0BEC`. It advances at `0C20`, then handles the type at `0C46` and the name at `0CA8`. The CD lists `PICT` before `cctb`, but the first picture, 2050, sits 32 records after `cctb` 0. Moving the picture earlier in the input also moves the data.

Nine further tests used Rez templates, resource selection and renaming. Six reproduced the exact data area with the same 923 differences. Including the picture group earlier gave all 41 type entries in the original order, but displaced 36 resources and changed 17,851 data bytes. Two tests included the program segments in the order of the CD’s name list. Both reproduced the names exactly and moved 22 resources, changing 155,999 data bytes. Selecting those segments individually in ascending order restored the data and lost the name order. Apple’s *Building Programs in MPW*, Appendix C, describes `Type` as a template and restricts `Change` and `Delete` to append mode.

Reading a whole resource file with `include` also loses the original separation between map order and storage order. In Rez 3.2.1, `CODE` 7 advances by eight bytes per type at `0x338` and by twelve bytes per reference at `0x39E`. It looks up the name through the reference at `0x3BA`. Reading the CD’s 395 nonprogram resources in this order puts 369 in the wrong position. The first 24 agree, then the reader would select `ICON` 129 where the file needs `HVof` 128. Selecting the IDs explicitly restores the data order but still leaves the first picture too late to put its type in the right place.

Apple ILink 1.0.2 and 1.1d4 duplicate the file header in the map, but place `CODE` 0 last, change the segment IDs and round each program resource up to a multiple of 512 bytes. A separate 1.1d4 test with `-compact -pad 0` removed the padding. The incremental IDs and extra `CHEZ` header remained. Both ILink and Link 3.2.3 ask the Resource Manager to compact the file.

Apple’s MPW release notes describe a separate resource writer inside ILink. We checked both copies on the ETO 13 developer disc. In the prerelease version, `CODE` 8 at `317C` clears the saved handle. Calls at `318C` and `31F6` append the directory entry and its name in the same loop. At `32AA` and `32B2` the writer clears the link to the next map and the file reference. This cannot reproduce the CD’s descending segment names or the two nonzero fields. The separate `-compact` request still depends on the host Resource Manager. Searching 15,251 forks from two Apple developer discs by symbol name found this writer in only those two tools. That search would miss a copy with the names removed.

We also ran Apple Link directly on files prepared by Rez. We tried adding the 24 program resources first, last and between two groups of assets. All three orders preserved all 423 payloads and attributes. The emulator’s Resource Manager aligns each length word to four bytes when it rewrites the map. That added 477 bytes of padding. The CD has 307 unaligned length words. In the split build the padding was already present when Link finished, before the last `Rez -a` step. Setting the application name and Finder information made no difference.

Changing the order of edits cannot remove this padding in the tested emulator. Its update routine aligns each record, clears the reserved header and writes zeros in the first 22 map bytes and the four handle bytes of each reference. With the original payloads, names and IDs, the total padding fixes the new map position regardless of resource order. We counted the extra length once, then counted original nonzero bytes under those cleared fields within the old file length. Even this minimum exceeds every fresh build’s difference count.

| Edition | Added length | Reserved header | Map prefix | Handles | Minimum differences after this update | Fresh build differences |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| CD 1996 and 1997 | 477 | 181 | 12 | 1,158 | 1,828 | 923 |
| Diskette 1.0 | 460 | 167 | 13 | 1,366 | 2,006 | 792 |
| Diskette 1.2 | 469 | 200 | 12 | 557 | 1,238 | 803 |
| Demo 1.3 | 469 | 198 | 12 | 583 | 1,262 | 879 |

This limit applies to the stock emulator’s compaction routine. A different Resource Manager may lay out the same resources differently.

The System 7.0.1 file on the diskette forwards `AddResource` to ROM. Eight System 7.1 variants have identical patches that still delegate `AddResource`, `WriteResource` and `UpdateResFile` to earlier handlers. This explains why testing the System software alone could not establish the update order. The CD copies agree from byte 256 through the entire map. Only the Finder icon coordinates vary between those copies.

In 71 Apple ROM listings the routines `CurResFile` and `ResError` follow `SetResLoad` by 10 and 18 bytes. We looked for the three routines accessing the corresponding system variables in that sequence. Neither developer disc nor the 1,300 distinct resources read from System 6.0.8, 7.0.1 and 7.1 yielded a match. This search could miss a different implementation or an archived ROM.

The CD application has 63 resources marked for preloading and no saved handles. The eight sound files have the opposite pattern. All 175 sound resources retain handles even though none is marked for preloading. Some sound files share a link to the same open resource map, but none shares the application’s link. This comparison gives us no evidence that the same tool last saved both kinds of file.

Apple’s *Inside Macintosh* help on the developer disc describes `CloseResFile` writing changes before releasing resources. `ReleaseResource` and `DetachResource` leave a changed resource in memory until it is written. A normal close by itself does not explain why the saved application map contains no handles.

We also tried MPW `SetFile` on a separate 2,070-byte resource file. It passed the requested file type, creator, flags and icon location to the catalog routine. The fork stayed identical. The emulator drops the last eight Finder bytes on disk and lacks the date conversion routine required by `SetFile`. The test leaves the behavior of an original Macintosh unresolved.

### Diskette and demo results

The single-pass diskette and demo builds reproduce every resource payload, name, attribute and data offset. The 1.0 fork differs in 792 bytes, the 1.2 fork in 803 and the demo in 879. All differences fall in the header and map. The [build measurements](../tools/period/README.md#macintosh-files) include both regions.

The [fork comparison](../tools/otmatch/check_mac_comparison.py) counts differing bytes at the same positions in each map. A moved reference can occupy the former position of a different resource. The handle column counts differing bytes in saved memory addresses.

| Edition | Header copy | Map state and offsets | Type table | Reference fields | Saved handles | Names | Total map |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| CD | 9 | 5 | 84 | 497 | 0 | 147 | 742 |
| Diskette 1.0 | 9 | 4 | 76 | 375 | 161 | 0 | 625 |
| Diskette 1.2 | 9 | 5 | 75 | 422 | 92 | 0 | 603 |
| Demo 1.3 | 9 | 6 | 76 | 432 | 158 | 0 | 681 |

Every diskette and demo directory lists `MECC` between `FOND` and `PICT`, well before the first physical `MECC` resource. A fresh Rez pass orders types by their first appearance. This accounts for 451 differing bytes in the 1.0 type table and references, 497 in 1.2 and 488 in the demo. On the demo, the order of two dialog types, `DLGX` and `ictb`, accounts for the other 20. Within each type the resource IDs are in the right order.

Across the four builds, all 1,648 resource records are contiguous and the name lists have no gaps. Word alignment would add 113 bytes to the CD, 112 to diskette 1.0 and 115 each to diskette 1.2 and the demo. Even the empty `MECC` 3 resource takes four bytes for its length. Moving it ahead of `PICT` 256 to establish type order would shift 44 intervening records in 1.0, 35 in 1.2 and 34 in the demo.

The 1.0 copy appears to have gone through the first-run registration dialog. The [personalization code](../src/otmac10/about.c) removes the old `MECC` 4 resource, appends a new one and calls `UpdateResFile` while the dialog is open. That resource is last in the supplied file. Its map contains 54 saved handles, including the dialog, its item list, the picture shown in item 9 and the registration itself. These are addresses from a running Macintosh. The direct build leaves them clear.

Fifty of those handles occupy 51 consecutive four-byte slots. Immediately below all 40 preloads, nine more slots follow the program’s launch sequence, from the A5 initializer through the seven segment loads in [main.c](../src/otmac10/main.c) to application initialization. The four dialog and registration handles sit on a different four-byte boundary. [InitializeToolbox](../src/otmac10/init.c) asks for ten more blocks of master pointers before registration. The addresses agree with this sequence, but do not identify a particular System release.

The saved link to another resource map, `$1714`, falls within the system heap region on a Macintosh Plus or SE according to Apple’s MPW 3.1 `HardwareEqu.a`. On the Mac II and SE/30 that address would be inside the Toolbox trap table. This makes the Plus and SE candidates for a launch test. The link could belong to any earlier open map.

The [Plus memory manager](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/plus/os/memory_mgr.s#L98-L114) starts an application with 64 master pointers. It [links the free slots in descending address order](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/plus/os/memory_mgr.s#L2495-L2552). Under that model, a 52-byte zone header and an eight-byte block header put the first 64 slots at offsets `$3C` through `$138`. If the 50 nearby handles all came from that first block, the lowest and highest addresses, `$2916C` and `$29234`, allow 14 possible zone bases from `$290FC` to `$29130` in steps of four. The handles alone cannot identify a base.

We tested this by starting an unregistered 1.0 build in a headless emulator. Apple Rez had created a blank owner record. We supplied the private name as keystrokes and clicked the form’s accept button. The rebuilt game wrote the same 100 bytes and the same 54 resources had handles in the saved map. The test stopped after the form closed. It used the Plus ROM for memory, resource and dialog management, with simulated input and a simplified display. It did not boot the full System or play the game.

Why does the About code have the highest of the initial handles when the game loads it so late? [Startup](../src/otmac10/init.c) calls `UnloadScrap` just before registration. With an empty clipboard in memory, the ROM saved it to disk and freed its handle. The next segment, `CODE` 2, reused that slot. With no clipboard in memory it took a slot near the dialog instead. This puts the clipboard allocation before the game opens its resources. Identifying the actual slot also requires counting the allocations that precede the clipboard.

In the clipboard trial, 47 handles had the same spacing as on the diskette, including `CODE` 2. The first three preloads appeared in another order. The dialog and its item list were 24 bytes closer to the initial group, and the picture and registration were 16 bytes closer. All 54 absolute addresses differed. The full fork had 286 differing bytes, including 119 in the header, five in the map link and file number, and 162 in handles. The regular Plus build with the volume catalog has 283 differing bytes.

The 1.0 image and the System 6.0.8 startup disk both specify `$20000` for the large-machine system heap in their boot blocks. Simply [adding that size to the system heap start](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/plus/boot/boot_load.s#L39-L49) would put the initial boundary at `$21400` on the Plus or `$21600` on the SE. Neither is in the inferred range. The [first-run build](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/README.md#register-the-10-diskette-copy) uses the Plus ROM and the System 6.0.8 boot blocks. Its initial application heap starts at `$21400`. No address from the original game goes into the build.

The [guest](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/first.go) follows the minimal Plus configuration in Apple’s Installer Script. Before the clipboard is created, the System patch and ROM reserve six additional handles. These account for the missing 24 bytes. The full Plus profile took one more slot. Using the System text editor and the original button control accounted for two more slots between the dialog item list and the picture. The ROM also reserves two open files for the volume’s directory and extent trees. With the System file open, the application now has the original file number, 284.

This reproduces the relative positions of **51 of the 54 handles**. Their addresses are all `$7D14` below the originals. The three exceptions are `CODE` 1, `MBAR` 1000 and `MENU` 1000. They occupy the same three slots in a different order relative to the others. No absolute address matches. The presence of the same pattern in this configuration does not establish which System release the owner used.

All 395 resource contents, their order, flags, names and offsets match. The 475,442-byte fork differs in **229 bytes**. Of those, 119 are reserved header bytes, two are in the link to the next resource map and 108 are in saved handles. The empty data fork matches.

#### Does booting System 6 reproduce the saved addresses?

We tested the blank 1.0 application separately in MAME. We used Apple's System 6.0.8 Installer to make minimal Plus and SE installations, booted each to Finder and opened the game from a second disk. These tests used the real System and Finder software in emulation. They are outside the build totals.

The System file took file reference 2. The HFS extents overflow and catalog files took 96 and 190. Finder used 284 and released it when launching the game. The game then got 284 even with a second disk mounted. This explains why the saved file number alone cannot tell us how many disks were present.

On both machines, System startup moved the start of application memory three times. The Plus went from `$21400` to `$22A3E`. The SE started at `$21600` and the game used a heap starting at `$23720`. Both machines loaded `CODE` 1, `MBAR` 1000 and `MENU` 1000 into consecutive slots in that order. On the diskette, `MENU` 1000 has the highest of the three addresses. Neither boot accounts for this ordering.

There was also a difference between a blank copy and the registered one. With the diskette’s **shared application** flag already set, the SE opened the game read-only and registration failed with error −61. Starting with the flag clear let [AddKeyResource](../src/otmac10/about.c) save the registration and set the flag itself. The [first-run build](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/personalize.sh) now verifies that the game restores the original Finder information. REA compared two clean build directories and a third build after naming the flag in the game source. All 102 entries agreed, including 38 object files.

On the SE, booting a 20 MiB SCSI disk with the driver from Apple HD SC Setup 2.0.3 put the System resource map at **`$1714`**, exactly the link in the original. We used the minimal installation’s System and Finder and the boot blocks from the SE floppy. We inserted the application floppy after Finder started. Both the link and the file number survived registration.

The utility that made the application floppy also mattered. It padded the 12-character filename with a zero in the HFS catalog. The File Manager copied that byte into offset 61 of the fork on save. We then had Finder copy an **empty file** with the same name to a new floppy. Its catalog key already had the space seen on the diskette. We supplied the first-use Finder information and transferred the unregistered application into that file. The fork still matched the Rez output byte for byte before launch.

| SE boot disk | Application floppy | Map link | Application heap start | Handles with the same relative positions | Differing bytes |
| --- | --- | --- | --- | ---: | ---: |
| Minimal System on floppy | Created by hfsutils | `$1718` | `$23720` | 51 | 229 |
| Minimal System on SCSI | Created by hfsutils | `$1714` | `$24E78` | 51 | 228 |
| Minimal System on SCSI | Created by Finder | `$1714` | `$24E78` | 51 | 227 |
| Full System file from System Startup on SCSI | Created by Finder | `$1714` | `$25EE4` | 47 | 227 |
| Minimal System with AppleShare on SCSI | Created by Finder | `$1714` | `$281C8` | 51 | 227 |

For each row we obtained identical forks on two independent boots. We excluded runs in which the emulator crashed during shutdown. All three Finder tests matched all 78 bytes of the file record and all 395 resource contents. **119 bytes in the reserved area and 108 bytes in the saved handles still differ.** With the minimal installation, 51 handles were exactly `$429C` below the originals. The full System file moved them closer but changed the spacing of the four dialog and registration handles by one slot.

Installing AppleShare workstation software on the minimal SE system with Apple’s Installer brought the 51 handles within `$F4C` (3,916 bytes) of the originals. The saved addresses still differ in two bytes each.

#### The full SE installation

The [optional SE build](https://github.com/emoluvjd2/oregontrail-win32-decomp/tree/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se) uses the **Macintosh SE** option in Apple’s System 6.0.8 Installer and **AppleShare (workstation software)**. We installed both on an empty 20 MiB SCSI volume, booted that disk and opened the rebuilt game from a writable floppy. The game saved the registration itself. The [automated Plus build](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/README.md#register-the-10-diskette-copy) remains a separate measurement.

We compared three ways to install AppleShare. In the first we added it to the System file on a copy of System Startup, then transferred that file, AppleShare and Finder to the hard disk. In the next two, Installer built the entire System Folder on the hard disk using files from System Startup and System Additions.

| System used with AppleShare | System map length | Game heap start | Difference for 47 handles | Differing handle bytes | Whole fork differences |
| --- | ---: | ---: | ---: | ---: | ---: |
| System Startup file | 5,584 | `$29190` | 120 bytes higher | 86 | 205 |
| System software for any Macintosh | 5,744 | `$292D0` | 440 bytes higher | 108 | 227 |
| System software for Macintosh SE | 5,551 | `$29150` | 56 bytes higher | 68 | **187** |

We verified each result on two successful boots. All 395 resources, both file lengths, the full 78-byte catalog record, the map link and the file reference matched. Each fork also has 119 differences in the reserved header space.

The [fork comparator](../tools/otmatch/check_mac_comparison.py) pairs addresses by resource type and ID. For the full SE installation it reports three groups. A positive change means the address in the rebuild is higher.

| Address change | Handles | Resources |
| ---: | ---: | --- |
| +56 bytes | 47 | Main group, including the second menu and About code |
| +60 bytes | 6 | `CODE` 1, `MBAR` 1000, `DLOG` 2001, `DITL` 2001, `PICT` 256, `MECC` 4 |
| +48 bytes | 1 | `MENU` 1000 |

The seven exceptions fall into two groups. The first code segment, menu bar and first menu occupy three slots in a different order. The dialog, item list, picture and registration each sit one slot higher relative to the main group. All 68 differing bytes still count.

#### Why one group moved by four bytes

A handle points to a slot that holds the address of a block of memory. The Mac can move the block while the slot stays put. Each slot occupies four bytes. On the SE we watched the free list as the Finder launched the game. Two minimal installations reserved six slots for System resources before the game opened. Two full installations reserved seven. The extra slot belonged to `PACK` 12. All seven slots were still empty when the first code segment loaded.

| System at launch | System resources with slots | File menu relative to heap start | Registration dialog relative to heap start |
| --- | --- | ---: | ---: |
| Minimal SE, with or without AppleShare | Two `proc` resources and `PACK` 0, 2, 3 and 6 | `+$10C` | `+$6B9A` |
| System Startup or full SE with AppleShare | The same six plus `PACK` 12 | `+$108` | `+$6B9A` |

The extra slot moves the early allocations down by four bytes. The later dialog and registration allocations keep their positions relative to the heap. That accounts for the change in spacing. It leaves a separate problem with the first three preloads. On the full SE, the free list gave `CODE` 1, `MBAR` 1000 and `MENU` 1000 the next three slots without a release between them. The diskette has the same three positions in another order.

We traced the blank application from a clean build on two minimal SE configurations, with and without AppleShare. Three successful launches used consecutive free slots for the first code segment, menu bar and first menu, in that order. The diskette has the same slots in the order 3, 4, 2 when the map occupies slot 1. No temporary allocation or release occurred between the menu bar and first menu. Four earlier completed registrations on the same configurations retained the launch addresses in the saved forks. The game releases the menu bar template after registration when it initializes the menus. That later release cannot explain the diskette order.

**Does running from a hard disk change the order?** We used Finder to copy the unregistered build onto the SCSI startup disk, shut down and booted without the floppy. On the minimal SE with AppleShare the interval between the first code read and the menu bar read fell from 742 to 212 milliseconds. The three slots still came out in order 2, 3, 4. With both minimal and full SE installations, each tested twice with AppleShare, all 54 saved handles matched the corresponding floppy launch. Only six bytes changed, all in the Finder file record. That increased the differences from 227 to 233 on the minimal installation and from 187 to 193 on the full one.

We compared the blank and registered 1.0 forks to see if saving the registration changed the order. Only `MECC` 4 moves to the end. Its 100 bytes and four-byte length leave 239 other records at their original offsets and move 155 earlier by 104 bytes. The relative order of those 394 records stays intact. Ordering the 40 preloads by file position explains 37 of the saved handle positions. Ordering them by the resource directory explains none. The first three preloads remain unexplained.

**Could the Mac have read the first two resources together?** The [SE ROM](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/se/toolbox/resource_mgr.s#L454-L551) checks the first four reserved bytes for a marker before it tries to [load several resources at once](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/se/toolbox/resource_mgr.s#L359-L417). A temporary buffer could occupy a slot and later free it. The original and rebuilt 1.0 files both have picture data in place of that marker.

On the full SE installation with AppleShare, the ROM read the first 36 bytes and disabled bulk loading for this file. It then [selected preloads in file order](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/se/toolbox/resource_mgr.s#L772-L841). For each of the first four it read a four-byte length, allocated a handle and read the contents separately. The table gives offsets in the blank fork and the addresses saved after registration on two SE installations.

| Resource | Length field offset | Content bytes | Diskette handle | Full SE 6.0.8 | SE 7.0.1 |
| --- | ---: | ---: | ---: | ---: | ---: |
| First code segment, `CODE` 1 | 3,700 | 24,474 | `$29228` | `$29264` | `$2A92C8` |
| Menu bar, `MBAR` 1000 | 413,128 | 12 | `$29224` | `$29260` | `$2A92C4` |
| First menu, `MENU` 1000 | 413,144 | 47 | `$2922C` | `$2925C` | `$2A92C0` |
| Second menu, `MENU` 1001 | 413,195 | 107 | `$29220` | `$29258` | `$2A92BC` |

Both traced registrations reproduced the previous registered fork byte for byte, checked against REA's digest. The ROM's temporary buffer cannot explain the order in this launch. The first menu would need the slot above the code segment. Moving the entire application would preserve their order.

**Does the System on the surviving image explain the order?** We booted the SE from a fresh disk with just System 7.0.1 and Finder 7.0 from the image. We opened a blank rebuild on a writable floppy and let the game register itself. Two boots produced identical forks. All 395 resource contents matched, but the map differed in 148 bytes. Two belong to the file reference (`$03AE` instead of `$011C`) and 146 to saved handles.

We watched the [ROM dispatch to SuperLoad and CheckLoad](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/se/toolbox/resource_mgr.s#L243-L274). Both systems called the ROM at `$40DAD6` to try loading resources in bulk. System 7 replaced the per-resource handler at `$40E746` with one at `$06AA5E`. In both cases the first six free slots were unchanged from entry to return of SuperLoad. The next four individual loads took consecutive slots.

Changing the heap start alone could never reproduce these addresses. The distance between `CODE` 2 and `DLOG` 2001 is `$6B42` on System 7.0.1, `$6A7E` on the full SE installation of 6.0.8 and `$6A7A` on the diskette.

On the System 6 boot we also watched the free list before the game opened. The Memory Manager rebuilt the list after Finder released its handles. The seven System slots, clipboard, game map and first four preloads then took successive slots without a release. The order in which Finder freed its own handles therefore cannot account for the diskette's first menu in this launch.

Two Apple sample applications on the E.T.O. disc, `PTEStyleSample` and `Password`, also have three consecutive slots with the first menu above the code and menu bar. In both, the second menu lies outside the next slot. On the Oregon diskette it takes that next slot, just below the menu bar. The samples show that this first group can arise in other programs. They do not tell us what saved it.

We also rebooted the SE from the hard disk it had just used, with another blank copy of the game. The System map stayed at 5,551 bytes. REA confirmed that the registered fork was identical to the one from the fresh installation. The surviving disk image contains System B1-7.0.1, dated September 16, 1991. The application was created on April 2, 1991 and last modified on June 9, 1992. The volume header dates the creation of the disk itself to April 2017. The bundled System tells us little about which machine registered the game in 1992.

We repeated the SE test from a clean build with `MPW_STARTUP`. REA compared the build folders. All 101 previous files were identical, including the 38 objects. The new `FirstUse` folder contains the two blank application forks and Finder information. Only the registration payload differs among the 395 resources. We verified both forks after transferring them to the floppy and before starting the game. Two more boots produced the same 187 differences as the first pair.

We then integrated the SE launch into the period build with `MPW_SE`. MAME 0.242 sometimes crashed at shutdown even with a one-line autoboot script. Switching to a [startup plugin](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/init.lua) gave 40 clean exits in 40 two-second tests. The build accepts only a clean exit after the game has saved and released the registration resource.

We built twice from clean source exports using the same prepared inputs. Both builds used placeholder paths for the original game and disk image so that accidentally reopening either would fail. REA compared their output directories. The only file that differed was `SE.log`, which recorded a different emulation speed. The 38 objects, blank and registered applications and all other files agreed. Only `MECC` 4 changed among the 395 resource payloads on first launch. Both registered resource forks reproduced the earlier SE result of **187 differences in 475,442 bytes**. Of those, 119 are in the reserved header and 68 are in the 54 saved handles. The data fork was empty in both runs. The whole-file check fails.

On the System 6.0.8 installations above with the Apple SCSI driver, we could predict the application heap start by rounding the System map length up to an even number, doubling it and adding `$235F0`, plus `$3000` with AppleShare. For example, 5,551 rounds to 5,552 and gives `$29150` with AppleShare. [Tests with the 800 KB disks](#how-much-can-the-system-file-tell-us-about-the-saved-addresses) show why this shortcut works only for some installations.

#### Which System installations fit the registration?

The distance from the saved handle for `CODE` 2 to the one for the registration dialog, `DLOG` 2001, lets us compare installations even when the application heap starts somewhere else. On the diskette it is `$6A7A`. The two minimal SE tests gave that distance. System Startup, the full SE installation and the installation for any Macintosh gave `$6A7E`. Moving the entire heap cannot make the latter spacing agree.

We traced the package lists in Apple's US System 6.0.8 Installer Script on the System Startup disk. All 13 full System selections include the installation instruction for `PACK` 12 (`inra` 14013). So do nine of the 13 minimal selections. The four without it are the minimal Plus, SE, Classic and Portable sets. For the SE, the full selection (`inpk` 30119) includes package 20016. The minimal one (30132) skips that package. The AppleShare selection (30109) adds no packages of type `PACK`.

The two installed System files with AppleShare show how much else changes. All 242 resource IDs and types from the minimal SE installation are present in the full installation. The only shared resource with different contents is the Geneva font family (`FOND` 3). The full installation adds 139 resources and 14 types. Their 1,668 bytes of references, 112 bytes of type entries and 208 bytes of names account for the entire difference between the 3,563- and 5,551-byte maps.

Package 20016 alone names 58 destinations. One, `PAT` 16, already exists on the minimal installation. The other 57 occupy 684 bytes of references in the full map. Eight types and a 25-byte driver name entry bring their contribution to 773 bytes. Omitting this package would change much more than one address slot.

On both six-slot SE boots, the clipboard slot later reused by `CODE` 2 lies `$120` above the start of the application heap. The diskette’s `$29234` would put the heap at `$29114` under those conditions. Our earlier estimate of a 5,521- or 5,522-byte System map assumed the same memory layout with AppleShare. Other layouts can give different addresses for the same map length, so we cannot use that estimate to rule out a System file.

#### Where the other 119 bytes occur

All 162 reserved bytes in the 1.0 application header match two ranges in the [Oregon Color](recovery/mac-diskette.md) resource fork. Each range occurs just once in that fork. The header produced by Rez on the Plus has zeros in both ranges, leaving 119 differences.

| Application offsets, inclusive | Oregon Color offsets, inclusive | Nonzero bytes | Contents |
| --- | --- | ---: | --- |
| 16–47 | 573,862–573,893 | 27 | Fourth rabbit frame in `Imag` 19163 |
| 126–211 | 573,972–574,057 | 81 | Remainder of that frame and two zeros |
| 212–255 | 574,058–574,101 | 11 | Length, frame count and start of the next squirrel image, `Imag` 19164 |

Subtracting the header offsets puts the start of this 256-byte window at 573,846, exactly where the fourth frame’s encoded pixels begin. It crosses a 512-byte boundary at header offset 106, inside the saved file record. A single aligned sector read from this copy cannot account for both pieces.

**An earlier artwork layout could explain the alignment.** The first two records in *Oregon Color* are the [title and legends images](../src/otmac10/attract.c), `Imag` 19000 and 19010. Together with their length words they occupy 123,798 bytes. Of the 218 frames in all 33 image resources, only the first frame of these two pictures carries its own 256-entry palette. The [frame reader](../src/otmac10/display.c) distinguishes an embedded color table from a reference to another palette.

We found a second example in *Graphics 1* on all four CD pressings examined. Its two unused header ranges match a different part of *Oregon Color*. The same calculation puts both examples on 512-byte boundaries if the earlier file began with the icons and had the usual 256-byte resource header.

| File with the surviving bytes | Position in *Oregon Color* | Image | Sector without the first two pictures | End of the image within that sector |
| --- | ---: | --- | ---: | ---: |
| Diskette 1.0 application | 573,846 | `Imag` 19163 | 879 | 212 |
| CD *Graphics 1* | 279,958 | `Imag` 15100 | 305 | 304 |

Starting with `cicn` 6052 is the only way to align both windows by leaving out a continuous group of records at the beginning. The CD keeps the two pictures together in *Graphics 2* and the next 24 icons together in *Graphics 1*. Both groups still have identical contents in the same order.

#### How did the color pictures reach the 1.0 header?

We tried building the two groups separately. [Preparation](../tools/period/mac/prepare.sh) takes the 62 resources in their physical order, with no header or resource map in the prepared artwork. The Disk 2 and CD demo copies have identical data after the first 256 bytes. Apple Rez compiled the two pictures into *Titles* and the remaining 60 resources into *Graphics*. In that 657,281-byte file, sectors 879 and 305 each matched both unused ranges in the respective headers above. We have yet to reproduce the write to the CD’s *Graphics 1* file.

We booted System 7.0.1 on the emulated SE with an empty project volume apart from the system, tools and new build inputs. The [MPW Shell project](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/shell.sh) ran Rez in append mode to combine both collections into *Oregon Color*. In a separate test, all 780,033 bytes in the resulting resource data area matched Disk 2. We selected the MPW folder contents in Finder, inspected the volume with **Get Info**, returned to MPW and started the application build from its menu. The build leaves the information window open.

In a diagnostic run, System 7 fetched sector 879 of *Graphics* into cache slot 54. Its next use was the first block of the new application. Rez and the File Manager left all 162 unused bytes intact. Selecting the volume directly instead let Finder reuse that slot first. The application then inherited sector 881. The [build controller](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/shell.lua) only drives the desktop. No sector number, cache slot, image fragment or trace is supplied to the build.

We then opened the blank application under System 6.0.8 on the SE. Saving the registration refreshed the entire file record, including the byte after the filename. The registered copy matches the full 256-byte header. Compared with the earlier Plus and SE build, exactly 119 bytes changed, all in the unused ranges. The **68 remaining differences** are in the same 54 saved handles.

Two clean builds gave the same 38 objects and the same blank and registered applications. REA confirmed the resource fork digests from the second build. Both data forks are empty. The [whole-file check](../tools/otmatch/verify_period.py) fails, with the first difference at offset `0x72EC5`. Of the 54 saved addresses, 47 are 56 bytes higher in the build, six are 60 bytes higher and one is 48 bytes higher.

The creation times in the surviving records put *Oregon Color* 1 hour 29 minutes and 29 seconds after the game on April 2, 1991. The experiment explains how the pictures can survive without establishing MECC's actual working files or build sequence.

#### How much can the System file tell us about the saved addresses?

We registered the [same blank 1.0 build](#how-did-the-color-pictures-reach-the-10-header) on the SE with several startup disks. For the 800 KB sets we copied System and Finder from either *System Tools* or *Utilities 1* to an empty 20 MiB SCSI volume. For the AppleShare trials on *Utilities 1* we also copied its AppleShare file. We used the [US System 6 disks](https://ftpmirror.your.org/pub/misc/apple/Apple_Software_Updates/English-North_American/Macintosh/System/Older_System/System_6.0.x/) and checked the archive files against [Gryphel’s checksums](https://www.gryphel.com/c/sw/system/sys60/).

The two distances below are between saved handles. The first runs from the About code (`CODE` 2) up to the registration dialog (`DLOG` 2001). The second runs from the dialog down to its picture (`PICT` 256). Measuring both lets us compare the spacing even if the entire game moved in memory.

| System on the SE | System map bytes | Game heap start | Code to dialog | Dialog to picture | Differing bytes in the whole fork |
| --- | ---: | ---: | ---: | ---: | ---: |
| Original diskette | Unknown | Unknown | `$6A7A` | `$48` | — |
| 6.0.5 System Tools | 3,712 | `$21870` | `$6A76` | `$44` | 108 |
| 6.0.5 Utilities 1 with AppleShare | 3,792 | `$24C00` | `$6A76` | `$44` | 108 |
| 6.0.8 System Tools | 4,225 | `$2572C` | `$6A7E` | `$48` | 108 |
| 6.0.8 Utilities 1 | 4,062 | `$259E4` | `$6A7E` | `$48` | 108 |
| 6.0.8 Utilities 1 with AppleShare | 4,062 | `$289E4` | `$6A7E` | `$48` | 108 |
| 6.0.8 minimal SE | 3,140 | `$24E78` | `$6A7A` | `$48` | 108 |
| 6.0.8 minimal SE with AppleShare | 3,563 | `$281C8` | `$6A7A` | `$48` | 108 |
| 6.0.8 System Startup | 5,241 | `$25EE4` | `$6A7E` | `$48` | 108 |
| 6.0.8 full SE with AppleShare | 5,551 | `$29150` | `$6A7E` | `$48` | **68** |

All nine runs matched the 256-byte header and all 395 resource contents. Every difference was in one of the 54 saved handles. The two 6.0.5 systems reserved five slots for packages before launch. Neither reserved the two additional `proc` handles seen on 6.0.8. The two minimal SE installations reproduced both distances and the relative positions of 51 handles. Every launch still assigned the first three preload slots to the code, menu bar and menu in that order.

**Where did the extra four bytes come from?** Each handle occupies a four-byte slot. On both minimal and full SE installations, the first six slots held two system procedures and packages 0, 2, 3 and 6. On the full installation, package 12 took the next slot. The game reused the clipboard slot for its About code. We measured these offsets from the start of the game's heap with AppleShare installed.

| Resource | Minimal SE | Full SE |
| --- | ---: | ---: |
| About code (`CODE` 2) | `$120` | `$11C` |
| Registration dialog (`DLOG` 2001) | `$6B9A` | `$6B9A` |
| Dialog picture (`PICT` 256) | `$6B52` | `$6B52` |

The dialog and its picture used a later block of slots. Only the About code moved among these three, which explains the four-byte change in distance. If the original used the minimal layout, the About code and dialog independently place the heap start at `$29114` (`$29234 − $120` and `$2FCAE − $6B9A`). The minimal installation started 3,916 bytes lower. Moving the heap alone would still leave the first three preloads in a different order.

**Why map length alone misses the address.** The 6.0.8 *Utilities 1* map is 163 bytes shorter than the *System Tools* map, yet application memory starts 696 bytes higher. Both disks have the same 1,024 boot bytes. We watched the [Memory Manager](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/se/os/memory_mgr.s#L200-L220) while the System file’s startup routine `INIT` 31 ran. It asks for 16 KiB of contiguous free space. If the largest block after compaction falls short, the routine adds the shortfall and 128 bytes to the heap limit and calls `SetApplBase`.

| 6.0.8 System file | Start before the call | Contiguous bytes available | Start after the call |
| --- | ---: | ---: | ---: |
| System Tools | `$23E60` | `$27AA` | `$2572C` |
| Utilities 1 | `$23DBC` | `$244E` | `$259E4` |
| Full SE | `$2438C` | `$22B2` | `$26150` |

*Utilities 1* starts 164 bytes lower but has 860 fewer contiguous bytes. The extra growth explains the 696-byte reversal. To check the calculation on *System Tools*, the system heap limit was 12 bytes below `$23E60`, at `$23E54`. The request was `$23E54 + ($4000 − $27AA) + $80`, or `$2572A`. The [SE ROM](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/se/os/memory_mgr.s#L50-L62) rounded that up to `$2572C`.

**Why can the same increase in map size count twice?** At the 16 KiB request we found two copies of the keyboard layout (`KCHR` 0), one on each side of the System map. We compared all 1,422 bytes of each copy. The first was locked in place, leaving a gap below it that the Memory Manager could not combine with the free space above the second copy.

Comparing *System Startup* with the full SE installation, the map grew by 310 bytes and the gap grew from 1,134 to 1,444 bytes. The start of application memory rose by 620 bytes before the separate AppleShare request. The same comparison between the two minimal installations gave 424 bytes of extra map space after rounding, 424 more bytes in the gap and an 848-byte rise. Those figures describe these installations only.

We booted four 6.0.8 systems twice each, once with the separate AppleShare file and once without it. We used *System Tools*, *Utilities 1* and the minimal and full SE installations prepared with AppleShare. The System file stayed the same within each pair. With AppleShare the startup request rose from 16 to 28 KiB. **All 54 addresses rose by exactly 12,288 bytes.** The order and spacing stayed the same. Copying just System, Finder and AppleShare from the full installation to a fresh volume reproduced the 68-difference result byte for byte. The emulator received no target addresses.

Adding Apple's Responder extension to the minimal SE installation with AppleShare moved the System resource map from `$2213E` to `$24238`. Its handle stayed at `$1714` and the application heap still began at `$281C8`. The two saved files were identical, with 108 bytes different from the diskette.

**Does activating AppleTalk change the result?** On the full SE installation with AppleShare we used Chooser to switch AppleTalk on. All 53 game resource handles at the registration dialog matched the inactive run. We confirmed that Chooser still showed Active after restarting with the saved parameter RAM. Separate restarts with AppleTalk active and inactive produced identical registered applications, including the 54th handle for `MECC` 4. Both differed from the diskette in the same 68 bytes. The emulated SE had no network peers.

**What about System 6.0.7?** We tested the [800 KB disks on Apple's May 1991 developer CD](https://discmaster.textfiles.com/browse/10927/ETO%20Development%20Tools%204.iso/Essentials/Developer%20Essentials%20May91/U.S.%20System%20Software/System%206.0.7/System%206.0.7%20%28800k.images%29) on the SE. With System Tools, 6.0.7 and 6.0.8 produced identical registered forks. The two Utilities 1 disks with AppleShare also produced identical forks. All four differed from the original in 108 bytes. On the separate 1.4 MB System Startup disks, 349 of the 355 System resource payloads matched across versions. Both maps were 5,241 bytes.

We also ran [Apple's 1.4 MB 6.0.7 Installer](https://discmaster.textfiles.com/browse/10927/ETO%20Development%20Tools%204.iso/Essentials/Developer%20Essentials%20May91/U.S.%20System%20Software/System%206.0.7/System%206.0.7%20%281440k.images%29) on the emulated SE. We selected **System software for Macintosh SE** and **AppleShare (workstation software)** together on a blank SCSI disk. The installed 6.0.7 and 6.0.8 System files each had 381 resources including package 12. Six resources differed in content. Both maps were 5,551 bytes, both game heaps began at `$29150`, and REA confirmed identical registered forks. Both still differ from the diskette in 68 bytes.

#### Was the diskette registered on a Plus or an SE?

The saved map link favors the **Macintosh SE with a SCSI disk attached**. On diskette 1.0 it points to `$1714`. We tested five SCSI startup disks on both models. The SE always put the System resource map handle at `$1714` and the Plus always put it at `$1494`. The game linked directly to that handle on all ten launches. Both machines gave the game file reference `$011C`. This distinguishes the tested setups. Another open file could have occupied that address on the original machine.

We booted each machine with 4 MiB of memory in MAME 0.242 and opened the same blank application from a floppy. We stopped when the registration dialog had loaded, before entering a name. The resource map then held the same 53 resources in each run. The last handle in the saved file belongs to the registration itself. On the full SE with AppleShare, each of the 53 live addresses matched the [registered build](#the-full-se-installation).

Changing models moved the application heap. After subtracting the heap start, all 53 addresses agreed between models on four System 6.0.8 disks. We tested System Tools, System Startup and both the full SE and universal installations with AppleShare. On 6.0.5 System Tools only the dialog picture differed, by one slot. Neither machine reproduced the first three preload positions.

We also opened the same blank application on the Plus using System and Finder from the 800 KB System Tools disks for [6.0.3](https://www.gryphel.com/c/sw/system/sys60/) and [6.0.4](https://discmaster.textfiles.com/browse/31868/bincue/Gorillas%20in%20the%20Disc.bin/Developer%20Essentials%20Jan91/U.S.%20System%20Software/System%206.0.4). All 53 live addresses at the dialog agreed between those two releases. Both gave the game a heap starting at `$21400`, a System map at `$1494` and the same first three slots in file order. The distance from `CODE` 2 to the dialog was `$6A76`, four bytes short of the original. Both SE boots reached Finder but the cursor stayed still during mouse input. We have no game addresses from those two SE boots.

#### What changes on an SE FDHD?

**Registration on the SE FDHD with the [ImageWriter preference](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/README.md#set-the-default-printer-on-the-se-fdhd) leaves seven differences in 475,442 bytes.** All 395 resource contents, the [256-byte header](#how-did-the-color-pictures-reach-the-10-header) and 47 of 54 saved handles match. The game writes those addresses to the resource map when it saves the registration.

First we kept the same blank game, floppy and fresh System 6.0.8 installation with AppleShare. We changed the [Mac model and ROM in MAME 0.242](https://github.com/mamedev/mame/blob/mame0242/src/mame/drivers/mac128.cpp#L1440-L1442) for registration only. The [MPW Shell build](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/README.md#build-the-color-file-and-register-diskette-10) still runs on the original SE.

| Registration machine | Application heap start | System map handle | File reference | Differing bytes |
| --- | --- | --- | --- | ---: |
| SE | `$29150` | `$1714` | `$011C` | 68 |
| SE FDHD | `$29100` | `$1714` | `$011C` | 60 |
| Classic | `$29150` | `$1710` | `$011C` | 69 |
| SE FDHD after opening Control Panel and restarting | `$29128` | `$1714` | `$011C` | 58 |
| SE FDHD with the ImageWriter preference only | `$29118` | `$1714` | `$011C` | **7** |

On the fresh installation every FDHD handle moved down by 80 bytes compared with the SE. Relative to the original diskette, 47 are 24 bytes lower, six are 20 bytes lower and the first menu is 32 bytes lower. The [preload order](#which-system-installations-fit-the-registration) still differs. The Classic kept every SE address in the game but moved the System map handle by one slot. The diskette alone cannot distinguish the two SE models by that handle.

**How can opening a window change the file?** In Finder we [opened Control Panel, closed it and shut down](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/README.md#prepare-the-emulator-once). The System file gained a list of six control panels (`clst` −15904). Its map grew from 5,551 to 5,571 bytes. On the next boot all 54 addresses rose by 40 bytes. Now 47 are 16 bytes higher than the diskette, six are 20 bytes higher and the first menu is 8 bytes higher. Choosing a different alert sound in a separate trial produced the same registered application. We have no record of which settings the original owner used.

We also tried a common change to the startup disk. We copied Apple's ImageWriter driver from System Additions and selected the printer port in Chooser. After shutdown the System file contained two additional resources, the printer name (`STR ` −8192) and a list (`clst` −15936). Its map grew from 5,551 to 5,583 bytes. On the next FDHD boot all 54 game addresses rose by 64 bytes, leaving 64 differences.

For the fresh and Control Panel FDHD setups, the makefile build and a separate clean build agreed on all 38 objects, both blank forks, the Finder information and both registered forks. REA confirmed the registered resource fork digests below. The data forks are empty. The [whole-file verifier](../tools/otmatch/verify_period.py) rejects both results starting at `0x72EC5`. A clean build with the original SE ROM reproduced the earlier 68-difference file exactly.

| SE FDHD startup disk | Registered resource fork SHA-256 |
| --- | --- |
| Fresh installation | `c7de9c8f6de3dc02da33977c6c9033145120e9e9c8c8e93d9aab817ad9a791fa` |
| After opening Control Panel | `fbc02636ede550930941f65f32a47a89e36a066b5100f46a4b5969b768bd7c71` |
| With the ImageWriter preference only | `3871f16052d9b4e75ee28039f6a51c71d8327487233aff3895acab5418a9df47` |

**Why did a printer preference help?** On a fresh SE FDHD, 47 addresses were 24 bytes too low. The [two copies of the System map](#how-much-can-the-system-file-tell-us-about-the-saved-addresses) suggested trying a 12-byte increase. Adding a resource without a name to an existing type costs one 12-byte entry. Apple's Chooser saves the selected printer name in just such an entry.

We installed the ImageWriter driver on two copies of the startup disk. The driver alone left the game heap at `$29100` and reproduced the fresh installation's 60 differences. On the other copy, Apple Rez imported just the printer preference (`STR ` −8192) from a System file where we had selected ImageWriter. All 381 existing resources kept their contents, names and attributes. The System data fork was unchanged. The resource map grew from 5,551 to 5,563 bytes. The game heap began at `$29118`, exactly 24 bytes higher. All 54 saved addresses rose by 24 bytes.

The clean makefile build used the same 38 object files by content as the fresh installation. Both blank forks and the Finder information also matched. A separate registration with the heap trace enabled produced the same file as the clean build. The read-only verifier still fails at `0x72EC5`. Each remaining difference is the low byte of a handle.

| Resource | Diskette | SE FDHD with printer |
| --- | ---: | ---: |
| First segment, `CODE` 1 | `$29228` | `$2922C` |
| Menu bar, `MBAR` 1000 | `$29224` | `$29228` |
| First menu, `MENU` 1000 | `$2922C` | `$29224` |
| Registration dialog, `DLOG` 2001 | `$2FCAE` | `$2FCB2` |
| Dialog items, `DITL` 2001 | `$2FCAA` | `$2FCAE` |
| Dialog picture, `PICT` 256 | `$2FC66` | `$2FC6A` |
| Registration, `MECC` 4 | `$2FC3A` | `$2FC3E` |

The [first three preloads](#why-one-group-moved-by-four-bytes) use the right slots in a different order. The other four handles are one slot too high. The [minimal SE installation](#which-system-installations-fit-the-registration) reproduced the spacing of this second group relative to the About code, but it started the heap lower. Changing a single address for the entire game would break the 47 matching handles.

#### What changes with a minimal SE and a larger System heap?

**Three bytes remain in 475,442.** The [minimal SE with AppleShare](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/README.md#prepare-a-minimal-se-startup-disk) reserves six slots before launching an application. The full installation reserves seven, including one for [Apple's Color Picker](https://vintageapple.org/inside_r/pdf/More_Macintosh_TB_1993.pdf#page=158) (`PACK` 12). The minimal installation had already reproduced the [spacing between the About code, dialog and picture](#how-much-can-the-system-file-tell-us-about-the-saved-addresses). We tested whether changing just the initial size of the System heap would also reproduce their absolute addresses.

Apple documents the startup disk's [`bbSysHeapSize` setting](https://developer.apple.com/library/archive/documentation/mac/pdf/Files/File_Manager.pdf#page=55). On this SE the System heap starts at `$1600`. At 160 KiB the game heap began at `$29600`, exactly the sum of the start and the requested size. The saved About code and registration dialog independently predicted a game heap at `$29114`. Subtracting `$1600` gave a trial setting of **162,580 bytes**. At smaller settings the System can request more space during startup.

| Initial System heap | Observed game heap start | Differing bytes |
| ---: | ---: | ---: |
| 131,072 bytes (default) | `$281C8` | 108 |
| 155,648 bytes | `$281D8` | 108 |
| 163,840 bytes | `$29600` | 112 |
| 162,580 bytes | `$29114` | **3** |

We compared the two decompressed startup disks. Only the low two bytes of the four-byte setting at offset 134 in the HFS boot header changed. The [utility](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/heap.sh) prepares the disk before the game is inserted. The saved addresses come from System 6 and the game. The requested size is a calibration against the original file. We cannot infer that the original owner changed this setting.

The clean makefile build and separate registration test produced an identical resource fork. All 395 resource contents, names, attributes and offsets match. So do the 256-byte header, the map link, file reference, 51 of 54 saved handles and the empty data fork. The remaining bytes are at `0x72EC5`, `0x73C39` and `0x73C45`. They are the low bytes of `CODE` 1, `MBAR` 1000 and `MENU` 1000 in the [table above](#what-changes-on-an-se-fdhd). Changing the initial size cannot exchange these three slots.

**When do the last three differences appear?** We watched the ROM's file reads and the head of the free handle list during registration on the SE and SE FDHD. When the Resource Manager read the first code segment's length at byte 3,700, the application map already held `$29230`. The next slot was `$2922C`. It went to the code segment. The menu bar and first menu took `$29228` and `$29224` in turn, without a release between them. By the time the ROM read the second menu at byte 413,195, the next slot was `$29220`, exactly as on the diskette. Both machines produced the same registered file as the unobserved SE build.

**Could reserving memory for the first code segment account for the rotation?** We checked the free list at the end of the SE ROM’s map setup (`$40DCD2`), at the bulk loader (`$40DAD6`) and on both sides of `_ResrvMem` (`$40E784`). The [Resource Manager](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/se/toolbox/resource_mgr.s#L544-L551) requires the signature `$20B7A185` for bulk loading. The blank application contains `$31333936` there, so the ROM loads each resource separately. Reserving space for the 24,474-byte locked segment raised the heap end from `$2A908` to `$31D08`. At all four checks, the next five slots were still `$2922C`, `$29228`, `$29224`, `$29220` and `$2921C`, in that order. The first three calls to `_NewHandle` at `$40E772` used the first three of those slots. The trace produced the same registered file as the clean build.

**Could Finder have left three slots out of order?** The [SE launch routine](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/se/os/segment_loader.s#L201-L225) resets the application heap. We watched the ROM add each slot to the free list at `$40B096` and take one off at `$40B056`. The higher addresses went on last and came off first.

| Order after the reset on the minimal SE | Slots assigned |
| --- | --- |
| Two System procedures and four packages | `$2924C` down to `$29238` |
| Clipboard, copied into one handle | `$29234` |
| Application resource map | `$29230` |
| Code, menu bar and first menu | `$2922C`, `$29228`, `$29224` |

On both the SE and SE FDHD, the three System entries for bulk loading, opening the map and checking a resource still pointed to the ROM at `$40DAD6`, `$40DC18` and `$40E746` respectively. The [normal loader](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/se/toolbox/resource_mgr.s#L242-L254) selects preloads by increasing file offset. Rearranging entries in the resource directory alone cannot change that order.

**Does the AppleShare extension matter at the calibrated heap size?** We moved AppleShare out of the System Folder on a temporary startup disk and verified that the System file and boot blocks were unchanged. With 162,580 bytes reserved, the heap still began at `$29114`. All 475,442 bytes of the registered application agreed with the run that loaded AppleShare. Both differ from the diskette in the same three places. We kept the AppleShare installation in the instructions because the installer also changes the System file.

**Could the blank owner record push the menus into different slots?** The other 394 resources have the same physical order before and after registration. We tested all 395 possible insertion points for the owner record in the stock loader's allocation sequence, both with and without a slot for that record. Even allowing the starting address to vary, at most 37 of the 40 preload addresses matched. The first menu needs a higher address than both entries loaded before it. Adding one allocation to a descending sequence cannot reverse that order.

**What happens if the slots start in the other order?** An [optional step](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/README.md#optional-prepare-the-memory-state-for-diskette-10) relinks the three empty slots to `$29228`, `$29224`, `$2922C` as the game's resource map takes `$29230`. The game then registers itself as before. **All 475,442 bytes match the diskette**, and a second run gave the same file. The same run without the relinking reproduced the ordinary result, with three bytes different. This confirms that the order of those slots is the only thing missing. The order came from the original file, so the counts for the ordinary build stay at three.

An allocation that held `$2922C` through the menu bar load and released it just before the first menu would explain the diskette's order. We have yet to observe one. The [game itself](../src/otmac10/init.c) calls `Personalize` before `InstallMenus`. By then the three slots are already assigned.

**Did the disk cache change the order?** On the minimal SE with the same 162,580-byte setting, we used the General control panel to turn on the RAM cache at 32 KiB and 128 KiB. The emulator saved the preferences in parameter RAM. We confirmed the larger setting after a fresh boot. Each registration used a fresh copy of the same startup disk so opening the control panel could not enlarge its System file.

At both sizes the game still assigned the first three slots to the code, menu bar and first menu in that order. All three differing bytes stayed in the same places with the same values. With the memory observations turned off, the 128 KiB run also produced the exact same 475,442-byte fork as the default run with the cache off.

#### Does the SE need to start from the hard disk?

The game saved the same file from either startup disk as long as the SCSI disk was attached. We copied System, Finder and AppleShare from the full SE installation of 6.0.8 to an 800 KB startup floppy with the same boot blocks. In each run we opened the [same blank game](#how-did-the-color-pictures-reach-the-10-header) from a second floppy and let it save the registration.

| Startup disk | 20 MiB SCSI disk attached | System map handle | Game heap start | Bytes different from diskette 1.0 |
| --- | --- | ---: | ---: | ---: |
| Hard disk | Yes | `$1714` | `$29150` | 68 |
| Floppy | Yes | `$1714` | `$29150` | 68 |
| Floppy | No | `$1718` | `$279F8` | 109 |

REA and a byte comparison confirmed that the first two registered forks were identical. Without the SCSI disk, **all 54 game handles moved down by 5,976 bytes**. The only other change was the link to the System map. The game still had file reference `$011C`. The [minimal SE installation](#does-booting-system-6-reproduce-the-saved-addresses) showed the same shift in the heap start from `$24E78` to `$23720`.

We compared the System heap after the 16 KiB request and before the 28 KiB request. With the disk attached, three extra blocks appeared in sequence. The block containing the disk driver occupied 4,910 bytes including its header. Its device control entry occupied 58 bytes and pointed into a 1,008-byte storage block. Together they account for the entire shift. The other 95 blocks kept their sizes and order. The device control entry used handle `$1718`, the slot the System map took without the disk.

Apple HD SC Setup 2.0.1 and 2.0.3 on the 6.0.5 and 6.0.8 *Utilities 1* disks both contain the same 4,902 driver bytes as the tested disk. Neither changing the startup disk nor choosing between those two drivers explains the remaining 68 bytes.

#### Can a smaller driver move the game down by 56 bytes?

We kept the same full 6.0.8 installation, AppleShare and blank game. For each boot disk we used the driver supplied by Apple and calculated its partition checksum with [Apple's published algorithm](https://leopard-adc.pepas.com/technotes/dv/dv_12.html). With the existing driver this reproduced the entire 20 MiB startup disk byte for byte. The game wrote its own registration on the floppy.

| Apple HD SC Setup | Driver bytes on disk | Driver storage in memory, including block header | Game heap start | Differing bytes |
| --- | ---: | ---: | ---: | ---: |
| 2.0 from [6.0.3](https://ftpmirror.your.org/pub/misc/apple/Apple_Software_Updates/English-North_American/Macintosh/System/Older_System/System_6.0.x/) and [6.0.4](https://discmaster.textfiles.com/browse/31865/bincue/Discy%20Business.bin/Jul%2090%20Developer%20Essentials/U.S.%20System%EF%80%A2HyperCard/U.S.%20System%20Software/System%206.0.4/6.0.4%20Utilities%20%231) | 4,898 | 1,012 | `$29150` | 68 |
| 2.0.1 and 2.0.3 from 6.0.5, [6.0.7](https://discmaster.textfiles.com/browse/31868/bincue/Gorillas%20in%20the%20Disc.bin/Developer%20Essentials%20Jan91/U.S.%20System%20Software/System%206.0.7/System%206.0.7%20%281440k.images%29/6.0.7%20System%20Startup) and 6.0.8 | 4,902 | 1,008 | `$29150` | 68 |
| [7.0](https://discmaster.textfiles.com/browse/31870/bincue/Desperately%20Seeking%20Seven.bin/Developer%20Essentials/Int%27l%20System%20Software/International%207.0/System%20Software%20Z-7.0%20%28800k%29/Disk%20Tools.image) and [7.0.1](https://discmaster.textfiles.com/browse/31905/bincue/20000%20Leagues%20Under%20the%20CD.bin/Developer%20Essentials/Int%27l%20System%20Software/International%207.0.1/Disk%20Tools.image) | 5,022 | 978 | `$291A8` | 92 |

With Setup 2.0 the driver shrank by four bytes and its storage grew by four. The other 96 blocks kept their sizes. REA confirmed that the 2.x drivers produced identical registered forks. The two 7.x drivers differ on disk. Both produced the same registered fork, with all 54 handles **88 bytes higher** than with the 2.x drivers. None of these drivers changed the order of the first three preloads.

We also tested two earlier drivers on the SE with the same blank game, System 6.0.8 and AppleShare. Each driver gave identical registered files with and without the memory trace.

| Startup disk | Driver bytes | Game heap start | System map handle | Differing bytes |
| --- | ---: | --- | --- | ---: |
| Apple HD SC Setup 1.4 from [Utilities 1](https://www.earlymacintosh.org/disk_images.html) | 5,088 | `$2924C` | `$1714` | 108 |
| [MacLand Smart Format](https://www.vintageapple.org/macdrivers/disk.shtml), driver 3.02 | 4,160 | `$28DD0` | `$1710` | 109 |

Apple’s 1.4 driver expects a different partition map. The SE waited for a floppy with the later map. We ran Setup 1.4 on a blank virtual disk and used its original map and driver. Setup put the driver at sector 4 and the volume at sector 16. With the System Folder copied to that volume, the SE booted and all 54 saved addresses moved up by 252 bytes compared with Setup 2.0.3.

Smart Format’s driver moved the addresses down by 896 bytes and changed the System map handle by one slot. All 395 resource contents still matched. Both drivers preserved the order of the first three preloads. Neither explains why the diskette puts the first menu above the code and menu bar.

#### Did Finder open the game automatically?

The position of the About code (`CODE` 2) points to a normal Finder launch. On the diskette its handle is the highest in the first group. When Finder opened the game automatically at startup, the handle was **eight bytes above the registration dialog** instead. That is the pattern from the [earlier clipboard test](#diskette-and-demo-results) when there was no clipboard handle to reuse.

On the SE we copied the blank game to the startup disk in Finder, selected it, chose **Special → Set Startup** and restarted. The game registered itself after we entered the name. All three tests used System 6.0.8 with AppleShare. In every case the game wrote all 395 original resource contents. The totals include the six changed file record bytes from the hard disk copy.

| Startup choice | File reference | Handles saved | Different bytes in the whole fork |
| --- | ---: | ---: | ---: |
| Finder, minimal SE | `$011C` | 54 | 114 |
| Finder, full SE | `$011C` | 54 | 76 |
| MultiFinder, full SE | `$0294` | 55 | 173 |

MultiFinder kept a handle for the jump table (`CODE` 0) that the diskette lacks. Two runs produced identical forks. In all three configurations the game saved every handle seen in its map at the dialog, plus one for `MECC` 4. The order of the first three preloads stayed the same.

#### Does the amount of RAM change the saved addresses?

On the full SE installation with AppleShare, 2 MiB and 4 MiB produced identical files. All 68 differing bytes are in the 54 saved handles.

The 2.5 MiB setting in MAME 0.242 gave the guest only 512 KiB. The Mac reported `$80000` in `MemTop`, and reads repeated at 512 KiB intervals. The emulator [forms a mask from the number of words](https://github.com/mamedev/mame/blob/mame0242/src/mame/drivers/mac128.cpp#L256-L258) and [applies it to RAM addresses](https://github.com/mamedev/mame/blob/mame0242/src/mame/drivers/mac128.cpp#L313-L334). At 2.5 MiB the mask drops two address bits.

This left a 298,584-byte application heap. [Startup](../src/otmac10/init.c) checks for 307,200 bytes **after** the game registers. The game displayed error `-108` for `HeapSize`. While that dialog was open, the first and last sectors of the fork still held their old contents and the shared flag was clear. Dismissing the error in a separate test let the game exit. The file then matched the 4 MiB run exactly. The [SE controller](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/register.lua) now checks the heap before entering the name.

#### What changed in the later diskettes and demo?

The 1.2 diskette has 31 saved handles, all for resources marked for preloading. Eight preloads lack handles, including dialogs, item lists, an alert, a window and code. The demo has 40, covering all 39 preloads and `MECC` 4. On the 1995 CD, 19 MECC titles share the demo’s pattern. Six demos modified in alphabetical order over 79 seconds share both the next-map pointer and file control block slot 52. This suggests a common preparation tool. We have not identified it.

The MPW Shell builds preserve all 415 resource contents in each edition. Their saved addresses vary more than in 1.0. On diskette 1.2 the build records 40 handles. The 31 it shares with the original have 19 distinct address changes. In the demo build with the final registration on the Plus, each of the 40 shared handles has a different change. Moving the whole application in memory would leave their relative positions unchanged.

The seven window resources without handles in diskette 1.2 form one group. ResEdit 2.1.1 routes the two alerts, the dialog and the window through its alert editor. Their three linked item lists account for the other three resources. In the editor’s `RSSC` 180, the close path at `5C38` can release the item list at `292E` and then the parent at `5C46`. This does not explain the missing `CODE` 1 handle. ResEdit’s usual file picker also disables automatic loading before opening a file. We tested [the version change in the complete editor](#could-resedit-have-finished-diskette-12).

A comparison of other demos gives another clue to the order of the allocations. We subtracted each file’s next-map address from the addresses of its preloaded resources and compared the sequences, ending with `MECC` 4. For *DinoPark Tycoon* and *Odell Down Under*, ten of ten relative addresses agree in physical order, compared with one in directory order. The respective counts for *SnapDragon* and *BodyScope* were 15 and two out of 16. For *Dr. Quandary* and *Canada GeoGraph II*, they were 19 and one out of 21. Each pair had different absolute map addresses.

Two other applications on the same CD give a control for repeated saves. *USA GeoGraph II* and *World GeoGraph II* have the same map length, next-map link, file reference and 24 saved resource IDs and types in the same order. They reuse 22 of the same addresses, yet no resource has the same address in both. This is consistent with slots returning to a free list. In the Oregon demo's physical order, 15 of 39 steps between consecutive saved addresses go up and 14 steps are exactly four bytes apart. In the Plus Rez trial all 39 go up and none are four bytes apart. Moving the whole heap cannot reproduce that order.

The diskette 1.2 addresses remain in the `$F7xxxx` and `$F8xxxx` ranges even after dropping the high byte. That is outside the normal 24-bit application and NuBus memory regions. A 32-bit system is a better candidate for that edition. The demo’s map link and all 40 handles start with `$01`. A 24-bit system can ignore that byte, so the demo is less conclusive.

The Oregon and Amazon Trail demos share the first 128 registration bytes, the same next-map pointer and three handle addresses. The final four registration bytes identify each application. The modification times are three seconds apart, but nearby times also include documents, sound and image files. The dates may reflect copying the files to the disc directory.

#### Which other demo has the closest sequence of handles?

**Canada GeoGraph II** gives the closest comparison if we allow for a single extra slot. We listed saved handles in order of their resources on disk and measured each address from that file’s next-map pointer. Only five of Canada’s 24 offsets initially agree with Oregon’s. Its eighth entry, the menu bar, is at `+$2478`. Leaving out that entry and closing the four-byte gap by adding four to the lower offsets gives all 23 of Oregon’s first 23 offsets in order.

We tested every possible single omission in the shorter sequence across the 19 demos, trying both directions for equal lengths. Of 2,995 comparisons across 181 ordered pairs, only this one matched the whole remaining sequence. The same comparison with *Dr. Quandary* agrees in 18 of 20 positions. Its seventh and ninth positions trade places. This is evidence for a common way of preparing demos. It does not identify the tool. These calculations compare the original files only.

#### Do the 1.2 diskette and 1.3 demo share a pattern of saved addresses?

A handle identifies a four-byte slot in memory. To compare different machines, we read the resources in physical order, skipped the ones without saved handles and measured each step to the next slot. A step of −1 moves down four bytes.

Starting at string list 1504 in demo 1.3, the steps follow a six-step cycle for the last 16 steps in the file. The sequence is **−1, −1, −2, +1, +4, −7**. It runs twice, then the first four steps repeat, ending at the registration. Each full cycle moves down six slots. A program allocating consecutive slots would give a series of −1s instead.

We checked every rotation of this cycle in the available Macintosh resource folders for 1991 through 1999. We included files with a 256-byte header, a resource map ending at the end of the file, a type list at map offset 28 and at least six saved handles. The 100 qualifying forks gave 61 distinct step sequences. Only three sequences contained five or more successive steps from the cycle.

| Application | Longest run | Resources at the two ends |
| --- | ---: | --- |
| Oregon Trail diskette 1.2 | 5 steps | String lists 1500 and 1523 |
| Oregon Trail demo 1.3 | 16 steps | String list 1504 and registration `MECC` 4 |
| Troggle Trouble Math demo | 7 steps | String list 501 and registration `MECC` 4 |

Both copies of *Troggle Trouble Math* on the 1995 CD have the same sequence. Its run includes three item lists and three dialogs. The Oregon demo's run includes string lists and a code segment. This gives us a test for how a period editor used and freed memory across different files. It does not identify the editor. The build never sets the slot addresses.

#### Did the demo register itself?

The [game's registration routine](../src/otmac12/about.c) updates the resource file while the code that performs the save is still loaded. After a successful save it sets the Finder's shared application flag. We located the equivalent routine in all 19 demo titles by following the calls to add, update and release the registration, then checking the file information calls on either side of the flag change.

In 18 titles the resource map has **no saved handle for the code that performs the update**. The exception, *Easy Color Paint*, already preloads that code. All 19 lack the shared flag in their saved file records. The registered 1.0 diskette retains both the code handle and the flag. In Oregon both writers are in `CODE` 2. This favors a separate preparation utility for the demo. A subsequent save or Finder copy could also change this evidence.

#### Which demo was saved first?

The [Plus Resource Manager](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/plus/toolbox/resource_mgr.s#L1331-L1345) disposes resource handles in reference-table order on close. If their slots go back on a stack, the last one released is the first available. We numbered the saved handles in reverse reference order, starting at zero. For each possible pair of files with the same next-map pointer, we looked up the second file’s first three handles in physical resource order among the first file’s numbered slots.

For the six April 1993 demos, exactly five of the 30 possible directions gave slots 4, 2, 3 or 4, 3, 2. They were the five consecutive saves by modification time. The same test picked *Canada GeoGraph II* before *USA GeoGraph II Spanish*. It found no such pair among the four titles from October 1993. The pattern is specific to some groups.

Three titles share the Oregon demo’s next-map pointer and first 128 registration bytes. Of six possible directions, three have this pattern. The only sequence visiting all three once is **Oregon Trail → Amazon Trail → Word Munchers**. The first three handles of Oregon, Dr. Quandary and Canada GeoGraph II also have identical offsets from their respective next-map pointers. These observations favor testing Oregon as the first file opened in a fresh session. The catalog timestamps put the three titles in the opposite order, so this remains a hypothesis.

A simple stack alone predicts none of the ten comparable handle positions across those two transitions. The first three addresses of each successor reappear, but the other 17 addresses have no counterpart in the immediately preceding file. A test of the editor needs to account for temporary allocations between closing one application and opening the next. The build uses no addresses or allocation sequence from this comparison.

The first three matching slots correspond to different resources. Oregon starts with a menu bar and two menus. Dr. Quandary starts with a code segment, an item list and an alert. Canada GeoGraph II starts with an item list, a dialog and another item list. That makes file-opening behavior a better explanation than anything specific to the Oregon menus. All 19 demos in this comparison put the registration resource last on disk.

#### How does an external save compare?

We built the demo from the prepared inputs with MPW and kept a copy immediately before the last Rez pass. The copy still had a blank registration. We also compiled a separate test application with MPW C, Link and Rez. It carried only the prepared registration as input. It opened each of three disposable copies of the same draft, removed the blank record, added the protected replacement, updated the file and closed it. The test ran on a Macintosh SE in MAME with System 7.0.1. We checked all three transfers byte for byte before booting.

All three saves reproduced the contents, attributes, names and positions of **all 415 resources**. The map retained exactly the 39 preloads and the replacement registration. The table compares the addresses of these 40 handles in physical resource order. There are 39 steps between them. Adjacent slots are four bytes apart.

| Program and input method | Steps to a higher address | Steps between adjacent slots |
| --- | ---: | ---: |
| Original demo | 15 | 14 |
| Plus build with Rez | 39 | 0 |
| SE, three consecutive saves by filename | 0, 34, 7 | 39, 28, 19 |
| SE, three saves using System 7 `StandardGetFile` | 6, 24, 16 | 27, 14, 8 |

Opening by filename reused slots 0, 1 and 2 first on both later saves. With the System 7 file dialog, the first slot was absent from the preceding file, followed by slots 0, 1, 4, 3 and 2. On a separate boot we selected the same files with the older `SFGetFile` interface. REA and a direct comparison confirmed that all three files were byte-identical to their respective `StandardGetFile` results. Choosing a file changes the pattern, but neither opening sequence reproduces the transitions between the MECC demos.

The first copy kept the original application name. With the prepared Finder information and creation date, it differed in 323 bytes in all three experiments. Offset 61, the byte after the filename, contained zero instead of a space. The other differences were 156 reserved bytes and 166 bytes of Resource Manager state. The two other copies had different filenames. Their whole files differed by 332 and 350 bytes. The [Plus build with the volume catalog](#using-the-original-volume-catalog) remains at 322 differences. These experiments are separate from the build.

#### Did the System 7 file chooser produce the repeating steps?

Yes, on a Macintosh IIci under System 7.1. An MPW C test utility used the standard file chooser to select three copies of the same demo draft, one after another. The first save produced the six-step cycle seen near the end of the Oregon demo. **The sequence starts on different resources.** The experiment helps identify how the demo was prepared. It leaves the file unmatched.

We booted a 16 MiB IIci in 32-bit mode. Before the test we checked that MPW C, Link and Rez rebuilt the original test utility exactly. We used the same copy of System and Finder for three trials. Each trial started from a fresh disk with the same three input files. All nine saves preserved the original 415 resource contents, names, attributes and data positions. All kept the same set of 40 nonzero handles.

| First save on the IIci | Steps to higher addresses | Steps between adjacent slots | Differing bytes in the fork |
| --- | ---: | ---: | ---: |
| Open by filename after Toolbox initialization | 1 | 38 | 323 |
| Select with `StandardGetFile` | 13 | 20 | 323 |
| Select with `StandardGetFile` after the game's 25 calls to `MoreMasters` | 13 | 20 | 321 |

The filename trial kept the same Toolbox initialization as the picker trial. It opened the three known names directly. Its first 23 slots descended in order, followed by a jump to a second block and another 17 descending slots. On the next two saves, the first 35 handles came from the previous file in reverse release order. With the chooser, the first two were absent from the previous file and the next three came from positions 21, 2 and 4, counting from zero. That still differs from the order observed between the original demos.

For the third trial we used the [diskette game's initialization loop](../src/otmac12/init.c). Each [MoreMasters call](https://dev.os9.ca/techpubs/mac/Memory/Memory-65.html) reserves space for 64 more handles. The test utility used the loop before displaying its first file dialog. We did not change the game or supply addresses to the utility.

On a second boot with the same initialization loop, all three saves reproduced their respective 40 addresses and difference counts. The external utility used a Rez draft with a different reserved header from the [normal demo build](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/README.md#finish-the-demo-registration-on-a-plus). The latter remains closer at 166 differing bytes.

**When did the sequence form?** We sampled the IIci application heap's list of available handle slots once per screen refresh during the first file selection. While the dialog was open, none of the first 41 available slots appeared among the 40 saved handles. As it closed, the first 40 available slots predicted all 40 saved addresses in order. At that instant the utility's own map was still at the top of the chain. Once the draft's map was on top, successive samples showed the last 29, 18, nine, two and finally one of those slots still available.

After the save, the first available slot belonged to the closed map. The next 39 followed the resource directory in reverse, excluding the registration. The utility explicitly released the registration before closing the file, so its slot came last. This accounts for all 41 slots at close. The chooser on the next pass changed their order again. The result makes the file selection and memory use before loading the draft worth testing on other period configurations. It does not identify MECC's program.

Two comparisons help distinguish identical spacing from identical addresses.

* **Oregon Trail** has 18 consecutive steps from string list 1503 to the registration that agree with the trial from menu 1001 to string list 1522. Measured from each file's next-map pointer, each of those 19 trial addresses is 272 bytes higher. At the same resource IDs only six of the 39 steps agree. None of the 40 addresses relative to the next map agree at the same position.
* **Troggle Trouble Math** has 15 handles. Nine positions, including the last eight, have the same offset from the next map as the corresponding positions in the trial. Both copies on the CD agree. These are different games with different resources.

The [comparison tool](../tools/otmatch/check_mac_comparison.py) now reports the longest common sequence of address steps in physical file order. It compares corresponding steps separately when both files have the same handle owners in the same order. Both measurements are diagnostic. The whole-file check still counts every difference.

#### Why does the six-step cycle repeat?

The file chooser releases memory when it closes its window. On the IIci, QuickDraw uses three pixel patterns to draw a color window. Each pattern owns six handles. The Resource Manager reuses those slots when it opens the game.

We read the front window’s drawing record (`CGrafPort`) while the System 7.1 chooser was open. After the save we compared those addresses with the 40 handles in the file, in physical resource order. **All 22 handles below reappeared in sequence, at their exact addresses.** Positions here start at one.

| Positions in the test save | What owned the slots while the window was open |
| --- | --- |
| 3–4 | Drawing settings (`grafVars`) and pixel map (`portPixMap`) |
| 5–10 | Background pattern (`bkPixPat`) |
| 11–16 | Pen pattern (`pnPixPat`) |
| 17–22 | Fill pattern (`fillPixPat`) |
| 23–24 | Visible and clipping regions (`visRgn`, `clipRgn`) |

For each pattern the order was the pattern itself, its pixel map, color table, expanded data, original data and expansion map. Relative to the first slot, those six positions were **0, −1, −2, −4, −3, +1**. The next pattern began at −6. Subtracting consecutive positions gives the [six observed steps](#do-the-12-diskette-and-13-demo-share-a-pattern-of-saved-addresses).

In the original demo, positions 22–40 have the spacing of the first 19 window handles. The file ends there. On diskette 1.2, positions 11–16 have the spacing of one complete pixel pattern. This identifies a way to produce the spacing. Other color windows can produce it too, so the addresses alone cannot identify the original utility.

**What changes where the sequence starts?** We repeated the first save on fresh disks with the same IIci and checked all 415 resources. Each trial preserved their contents, names, attributes and positions.

* With `StandardGetFile`, System 7.0.1 put the window handles at positions 2–23. Its first 39 slots followed exactly the spacing of positions 2–40 on System 7.1. We verified the 22 live window addresses on both systems.
* On 7.1, switching from `StandardGetFile` to `SFGetFile` or reducing the folder from four applications to two left all 40 addresses unchanged. Using `FSpOpenResFile` to open a file in a subfolder changed only the first address compared with opening it alongside the utility.
* On the same 16-color IIci, `SFPGetFile` with the classic `getDlgID` template and a hook to label the button “Register” opened a monochrome window. Its visible and clipping regions reappeared at positions 3 and 4. The 20 color-specific handles were absent. The longest run of steps in common with the original fell from 18 to four.
* A startup sequence seen in other MECC demos requested a mount for drives 1 and 2, checked for events three times, unloaded the clipboard, called `MaxApplZone` once and `MoreMasters` ten times, then initialized the cursor. In the test utility this shifted all 40 addresses by the same amount. All 39 steps stayed the same.

The window sequence still starts **19 positions earlier** on 7.1 than in the demo. Changing the memory base cannot move the sequence to later resources. The build supplies no saved addresses to the guest.

#### What changed in the demo dialog resources?

The final 12 resources in the demo occupy 1,684 bytes. They contain three groups of dialog items, extensions and dialogs, then `ORGN` 0, `vers` 1 and `MECC` 4. The other 403 resources are identical to 1.2 in content and relative order. All three dialogs and their extensions moved unchanged. Only the version digit in item 4 changed in each item list. Individual replacements could preserve the position of the `DLGX` type while moving the records. The order alone cannot identify the editor.

In the direct build, [about.r](../src/otmac12/about.r) describes all 35 items and the [related dialog records](file-formats.md#dialog-boxes-on-macintosh). The [asset reader](../tools/period/disk/assets.awk) takes eight labels from the owner’s copy. Apple Rez reproduced all 1,648 payload bytes and the flags of the 12 resources in each edition.

| Resource | What the source describes | Bytes per edition |
| --- | --- | ---: |
| `DITL` | Buttons, text, pictures and rectangles for the three dialogs | 698 |
| `dctb` | Five colors per dialog for the content, frame, text, highlight and title bar | 144 |
| `ictb` | One standard appearance entry per item, in the same order as its list | 140 |
| `DLGX` | Font settings, editing grid and the category of each dialog item | 666 |

The five color numbers follow Apple’s MPW 3.2.3 `Types.r`. Each [item color entry](https://macrewind.com/techpubs/mac-toolbox/the-item-color-table-resource/) has a flags word and an offset. Both are zero throughout these three tables. The dialogs use 14, 11 and 10 entries respectively.

We prepared fresh inputs and built both applications with the original forks unavailable. REA compared the output folders before and after moving the six color tables and three dialog extensions into source. Only the intermediate `AboutItems.rsrc` changed. The finished forks were identical to the earlier builds.

#### Which editor understands the dialog extensions?

[Resorcerer 1.1](https://discmaster.textfiles.com/browse/9303/Cream%20of%20the%20Crop%204.iso/utility/exctr12c.zip/executor/exdemos2.hfv/demos/Resorcerer%201.1%20Demo/Demo%20Resorcerer%C2%AE%201.1/Demo%20Resorcerer%C3%86%201.1.rsrc) identifies uppercase `DLGX` as its own dialog extension in `TYP#` 128. Its dialog editor associates the extension with the same ID as the dialog. The [format](file-formats.md#dialog-boxes-on-macintosh) explains all 666 bytes across the three dialogs in each edition. The build uses Rez for these records. Resorcerer is optional for research.

The two fours in [about.r](../src/otmac12/about.r) set the editing grid. We tested this with the Resorcerer demo under System 6.0.8. We opened About, selected its OK button and pressed the right and down arrows once each. We then repeated the test with a private build that set the Rez point to `{3, 5}`. Only six bytes of resource content changed, two per extension.

| Words at bytes 72 and 74 | Movement to the right | Movement down |
| --- | ---: | ---: |
| 4, 4 | 4 pixels | 4 pixels |
| 3, 5 | 5 pixels | 3 pixels |

The **Set Grid** window displayed 4 × 4 in both trials. The selected button showed which values took effect. All 963 dark pixels moved together. In the second trial we also observed `CODE` 10 reading the two words at `68CA`–`68E0`. The editor uses the vertical spacing first in the file and the horizontal spacing first in memory. The demo cannot save changes. Both files were unchanged after the test.

Offsets in the editor code are hexadecimal. The same segment calculates the extension size at `37B8` as 82 bytes plus 12 for each item. It writes the grid when enabled, the count at byte 80 and the item categories in list order. Its defaults in `GRID` 128 agree with the original spacing. Clean MPW builds with the revised description of these fields produced the same complete forks as before for 1.2 and 1.3.

**Was this the last editor to save the game?** The diskette retains 31 handles, covering a menu bar, six menus, 23 string lists and one palette. We observed Resorcerer open a draft from our build with all 39 preloads in memory. As it scanned the types, the count fell to zero. We cannot infer what the commercial edition would have saved. The format identifies a dialog editing tool, but the final save remains unexplained.

#### Does SetVersion leave fewer handles on a 32-bit Mac?

No. We repeated the two Rez passes and the SetVersion command from the [diskette build](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/shell.sh) on an emulated Macintosh IIci. It used System 7.1, 16 MiB, 32-bit addressing and the same compiled MPW inputs and Finder information as the SE test. We started the build in the Shell without first switching to Finder for Get Info. This tests the saved resources. The header also depends on the Finder session.

The data fork was empty. In the 482,262-byte resource fork we counted 160 differing header bytes, 120 in handles and five in the next-map link and file number. Every other byte agreed, including all 415 resources. The [SE build with the original icon position](#how-did-finders-bytes-reach-both-applications) remains closer with 124 differences.

Both machines retained the same 40 handles. The diskette has 31. Six of the nine extras have exactly the same resource attributes as all 31 retained on the diskette.

| Extra handles | Resource attributes |
| --- | --- |
| Item lists 1000, 1001 and 2003, dialog 1000, alerts 1001 and 2003 | Preload |
| Window 1000 | Preload and purgeable |
| Code segment 1 | Preload and locked |
| Version 1 | Purgeable |

The next test needs to explain which resources the last writer released before saving. Moving the application in memory alone would leave all nine extras in place.

#### Could ResEdit have finished diskette 1.2?

**ResEdit reproduced the version change, but lost every handle the original kept.** We compiled and linked a fresh copy with MPW and stopped after the two Rez passes, just before SetVersion. The only resource content that differed was `vers` 1. Its numeric revision and two labels still indicated 1.1.

We transferred the draft unchanged to an emulated Macintosh SE running System 6.0.8 and another running the System 7.1 developer seed. On each we used ResEdit 2.1.1 to change those three fields to 1.2. On separate boots we chose **File → Save** with the version window open, after closing it and after also closing the version list. Each time we quit to Finder and read both forks.

REA found identical outputs for all three choices within each system. The data forks were empty. The two systems differed in eight bytes of the resource map. Both reproduced all 415 resources with their names, attributes and positions. Each had **105 differing bytes** against the original, five in the header and 100 in the map.

Only `vers` 1 had a saved handle. The original lacks that handle and retains 31 others. The [SetVersion build](#how-did-finders-bytes-reach-both-applications) has more byte differences, but preserves all 31 of those entries along with nine extras. We kept that build. Neither method recovers the original addresses.

### Testing updates to older Mac editions

The directory and the resource data can have different orders if an editor changes an existing file. We tested that explanation with Apple Link 3.2.3 and Rez 3.2.1, starting from fresh builds of all four applications. The tests used assets from earlier editions and private registration resources as well as an experimental version of the MPW emulator. **These results are separate from the direct builds.**

The standard emulator stops at the `SetResInfo` call in Rez’s `Change` operation. We first rebuilt the emulator and verified it against the installed executable, then implemented the missing call and tested how the Resource Manager writes updates. Apple describes [reserving space when adding a resource](https://macrewind.com/techpubs/mac-more-toolbox/addresource/), [changing a name in memory](https://macrewind.com/techpubs/mac-more-toolbox/setresinfo/) and [compacting a file when writing changes](https://macrewind.com/techpubs/mac-more-toolbox/updateresfile/). The emulator kept existing data in physical order, appended revised names and saved its own open file information. The documentation does not settle the exact ordering rules or how a pending addition acquires write protection. We later [tested the directory order with the Plus firmware](#using-the-macintosh-plus-resource-manager).

- For the CD, Rez replaced the diskette About picture with the CD artwork. It then locked and preloaded the program segments, starting with segment 0 and working down from 23 to 2. The names came from Link. Applying the same changes in ascending order left 188 more bytes different.
- For 1.0, Rez replaced a blank registration with the saved one. This tested file order only. We did not run the registration dialog.
- For 1.2, Rez replaced the earlier `MECC` 2 and added the remaining resources. For the demo, it then replaced the last 12 resources described above. We checked that both builds produced identical program and control resources before testing this update.

All 1,648 resources matched the original content, names, flags and data offsets. The order of the type, reference and name lists also matched in all four applications. The data forks were empty. Only the reserved header, the next map pointer, file reference and saved handles differed. The table counts **all differing bytes** in each resource fork. No saved addresses or header fragments were supplied to the tools.

| Edition | Direct build | Update trial | Update with preloading | Original / trial resources with saved handles after preloading |
| --- | ---: | ---: | ---: | ---: |
| CD, 1996 and 1997 | 923 | 255 | 375 | 0 / 63 |
| Diskette 1.0 | 792 | 332 | 332 | 54 / 41 |
| Diskette 1.2 | 803 | 396 | 421 | 31 / 72 |
| Demo 1.3 | 879 | 395 | 395 | 40 / 51 |

The 1995 CD adds three header differences to each CD result. The first update trial inherited the emulator’s missing preload behavior. The second followed Apple’s [OpenResFile](https://macrewind.com/techpubs/mac-more-toolbox/openresfile/) and [SetResLoad](https://macrewind.com/techpubs/mac-more-toolbox/setresload/) rules. Applying all 12 demo changes together kept handles for 11 resources that have none in the demo.

Applying the demo registration in a separate final step left handles for exactly the same 39 preloads and registration resource as the demo. **None of their addresses matched.** The fork differed in 363 positions. With the same separate step but no preloading, just one resource retained its handle and the fork differed in 362 positions. This illustrates why a smaller difference alone cannot establish that an emulator is more faithful.

Rez 3.2.1 opens the file with preloading enabled. In the CD trial, changing the segment flags left all 63 preloaded resources with handles. The CD has none. Apple’s prerelease ILink 1.1d4 disables preloading before final compaction. Running it with only `-compact -o` and the newly built application name left the file untouched.

### Could a resource editor explain the CD name order?

ResEdit 2.1.1 disables preloading when opening a file. Its Get Resource Info dialog passes the name back to `SetResInfo` even when the ID is unchanged. That suggested a test of how editing only the flags could change the order of names. A private MPW C program opened the newly built CD application with preloading off. It worked through the segments in descending order, reused their names from Apple Link, changed the purgeable segments to locked and preloaded, released the handles and requested compaction.

Two runs reproduced all 423 resource references, with no saved handles. The 1996 and 1997 comparisons still had **186 different bytes**. Of those, 181 were in the reserved header, three in the next-map pointer and two in the file reference. The 1995 count was 189. Ascending order gave 374 differences for the later CDs. Keeping the handles gave 258. **This helper releases the segments earlier than ResEdit does.** Its output cannot establish what the editor would have saved.

Two copies of ResEdit 2.1.1 on Apple’s developer disc have identical code. For this CD test we traced selected 68000 routines from one copy, simulating the list, dialog controls and system calls. The [diskette test](#could-resedit-have-finished-diskette-12) used the complete editor.

1. Segment 6 opens the selected rows in list order. Segment 12 places each new information window in front. With rows sorted by ID, closing the front window each time visits the highest ID first.
2. We left Main alone and changed the other 23 segments from purgeable to locked and preloaded. On closing those windows the editor supplied the existing names in descending ID order from 23 through 2, followed by the unnamed segment 0. In the [Plus name routine](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/plus/toolbox/resource_mgr.s#L2986-L3005), supplying a name again moves it to the end. This leaves Main first.
3. On every CD this predicts all 23 name positions and all 24 segment flags. Visiting the windows in opening order predicts one name position. Sorting by increasing size and working from the front predicts two.

The save trace explains the remaining problem. A checkbox click calls segment 1 at `384A` and marks the resource changed. With only the 23 edited resources loaded, segment 2 called `ChangedResource` for all 23 and released the other 400 before `UpdateResFile` at `1714`. It released the edited handles **after** the update. With no pending changes, neither Save nor Close requested a second update. The [Plus release routine](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/plus/toolbox/resource_mgr.s#L2684-L2698) also leaves changed resources attached. This sequence alone does not explain the CD’s empty handle fields.

In a separate test Apple Rez applied the edits in both orders on the experimental emulator. The [fork checker](../tools/otmatch/check_mac_comparison.py) found all 41 types in position in both cases. Both kept 63 handles. The table counts all differing bytes in each fork.

| Order of edits | Segment names in position | 1995 CD | 1996 CD | 1997 CD |
| --- | ---: | ---: | ---: | ---: |
| Front to back (descending ID) | 23 of 23 | 378 | 375 | 375 |
| Opening order (ascending ID) | 1 of 23 | 566 | 563 | 563 |

These experiments identify a possible editing sequence. They do not identify MECC’s editor or change the direct build results.

### What could have caused a second save?

On diskette, the application contains six sound effects between the window color table and the script. The CD application still [requests sounds by ID](../src/otmac/helpers.c) but has no sound resources of its own. On all four CDs, *Oregon Sound 5* contains all six IDs. Effects 9002, 9004 and 9007 match the diskette byte for byte. Effects 9001, 9003 and 9006 changed. The CD file has 29 sounds in a different order, so copying those six alone would not reproduce it.

This gave us a reason to test a second edit. We traced **Edit → Clear** on the entire sound type in ResEdit 2.1.1. With the file open for writing and no sound editors open, segment 2 selected the first remaining sound six times, switching off loading for each lookup at `1F06`. Segment 4 called `RmveResource` at `0422` and disposed of the removed handle. In the separate save trace with no preloaded resources, the editor released all 423 remaining handles before the update. With the same selection in a locked file it removed nothing. These traces simulate the Toolbox, the list window and its refresh.

We also tried the conversion on private copies built with Apple Link and Rez. We kept the earlier block of color tables, sounds and script together. The surrounding tables and script already match the CD. The earlier block came from the bundled demo for 1995 and the 1.2 diskette for the other trials. After the picture and segment edits, we closed and reopened each test file. A private MPW C program tested the removal calls on the experimental Resource Manager. Apple Rez provided an independent deletion test.

| Last operation | Handles saved | 1995 differences | 1996 differences | 1997 differences |
| --- | ---: | ---: | ---: | ---: |
| Reopen a file that already lacks sounds, then close | 63 | 378 | 375 | 375 |
| Ask Rez to delete the six sounds | 63 | 378 | 375 | 375 |
| Remove the sound type with preloading on | 63 | 378 | 375 | 375 |
| Remove the sound type with preloading off | 0 | 189 | 186 | 186 |

The last test reproduced every byte from the start of the type and name offsets through the end of the file. The only remaining differences were in the reserved header, the link to the next map and the file reference. REA found identical results for 1996 and 1997. For 1995 only the initial forks differed, before replacing the About picture.

Removing a whole resource type after reopening the file could explain the empty handle fields. Other changes could have had the same effect. We have no record of MECC’s last edit. The steps above are experiments. A separate [optional build](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/README.md#reproduce-the-cd-sound-change) uses an unmodified Apple editor.

Apple’s 1991 DTS sample 24 on ETO 13 provides an independent test. The Pascal source for *PSoundApp* 1.1b3 disables preloading before opening the file. Its `ClearSnd` procedure removes a selected sound and calls `UpdateResFile`. We ran the corresponding 68000 handlers with simulated list controls and file selection. The emulator supplied the hierarchical open and resource lookup calls. The Plus firmware handled the edits and updates.

Using each CD’s own six effects from *Oregon Sound 5*, the six saves left five, four, three, two, one and finally zero handles. All three resulting forks matched from byte 22 of the map to its end. Five map bytes and the reserved header still differed, giving 189 differences on the 1995 CD and 186 on each later CD. Opening and closing the application without the sounds left all 63 saved handles intact. These were isolated tests of the Apple handlers. They did not run the complete editor, and the results are excluded from the build totals.

### Opening the CD draft in Apple’s sound editor

We first checked whether a final Rez command could do the job. Five Apple Rez versions and 32 combinations of options all kept both preloaded resources in a small test file when deleting an ordinary resource. Each combination made four saves. REA found identical results across two runs of 128 saves. Apple’s SetVersion also kept the preloaded resources in a version update.

The optional [CD packaging step](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/sound.sh) uses the six matching IDs in the same CD’s sound bank. Rez includes them between the color table and script. After the last Rez pass, the [headless desktop](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/desktop.go) starts *PSoundApp* at its regular entry point and supplies a Finder open request for the new application. The editor selects the first sound. Six Delete keys and Command-Q run through its event loop and its own menu. The editor calls the Resource Manager to remove the sounds and save the changes.

The emulator supplies desktop services for this workflow, including a single-column list, windows, controls and menu shortcuts. It translates the editor’s hierarchical open to the Plus ROM’s `OpenRFPerm`. The firmware handles opening, updating and closing the document. The emulator has no screen or audio output and does not boot a complete Mac system. The separate desktop runner keeps extra room for expandable handles but drops the spare block that the standard emulator reserves after every allocation. The editor otherwise runs out of space in the 24-bit heap. The MPW runner is unchanged.

A control with only Command-Q preserved the complete draft, including all 63 stored handles. Five Delete keys left sound 9007 and one saved handle. Six removed the sound type and left no saved handles. A trace recorded six calls to `RmveResource`, seven to `UpdateResFile` including the close, and a normal exit.

Using the default Finder information, clean builds from the four CD pressings produced identical 499,083-byte forks. All **423 entries** and every byte from offset 22 in the resource map to the end agree with each CD. The remaining differences are 142 reserved header bytes for 1995 or 139 for the three later pressings, plus three bytes of the link to the next map and two of the file reference. This gives **147** differences for 1995 and **144** for each later disc. All data forks are empty. REA found no change to the compiler, assembler or linker products compared with the earlier Plus build. This is a possible release workflow. The surviving files do not identify MECC’s last editor.

#### Opening the CD draft on a booted Mac

We tested whether opening the game through the editor's **File → Open** dialog explains the five remaining map bytes. We kept the 1,134,495-byte Rez draft from a fresh 1997 CD build with the [earlier icon layout](#where-was-the-cd-icon-before-distribution). REA found all 65 existing files unchanged from the previous build. The only additional file was the copy of the draft.

We verified the draft after transferring it to a temporary hard disk with its creation date and Finder information. MAME booted a 4 MB Macintosh SE into Finder. We opened the file in *PSoundApp* 1.1b3, used **Edit → Clear** six times, quit and read back the file after returning to Finder. We repeated the test with the dialog's sound filter enabled. A run with a failed edit or incomplete exit did not count.

On the System 7.1 developer seed from ETO 13, clearing the first sound produced [error −108, insufficient memory](https://vintageapple.org/inside_r/pdf/X-Ref_-_Result_Codes_1994.pdf#page=59). That sound occupies 606,534 bytes. The editor requested 300 KB. We changed the **editor's** preferred memory to 1,024 KB through Finder's Get Info window on the test disk. System 6.0.8 completed the edits with its single-application Finder and the original editor settings.

| Environment | Next map pointer | File reference | Bytes different from the 1997 CD |
| --- | --- | --- | ---: |
| Standard Plus runner with icon layout | `$00100210` | `$00BE` | 141 |
| Booted SE with System 6.0.8 | `$00029268` | `$017A` | 141 |
| Booted SE with System 7.1 seed | `$002A3210` | `$02F2` | 141 |
| All four original CDs | `$00D79150` | `$189C` | — |

The filter opens candidate files briefly. On System 7 it moved the document's own map handle from `$002A724C` to `$002A72BC`. The pointer saved in the document leads to the **next** map, which belonged to the editor. That pointer and the file reference stayed the same. REA confirmed byte-identical results with the filter on and off within each system.

Each of the four booted runs matched the CD's 78-byte file record and all 423 resources. The data fork was empty and the resource map contained no saved handles. All 141 differences still count, including 136 other reserved bytes, three pointer bytes and two file reference bytes. The CD pointer is outside the SE's RAM. These results rule out the tested opening method as a fix on this machine. They do not identify the system or editor MECC used.

### Checking the Mac experiments against Apple software

Apple’s *Password* sample on ETO 13 includes the source, makefile and application. Its makefile calls Link and then appends resources twice with Rez. The second addition includes dialog IDs 200, 300, 201 and 202 in that order. Its dialogs come before their item lists in the file, even though the directory lists the item lists first. This distinguishes the order in which resources are added from the order in which the system reads the directory.

We compiled the sample from its own sources. Each of four emulator configurations produced the same result twice. All four preserved the 21 nonprogram payloads. Only the version that reserves space on addition, retains insertion order and preloads resources on open reproduced their full 1,457-byte stream, all 25 reference positions in directory order and the set of 17 resources with saved handles. The stock emulator added 25 bytes of padding. Delaying allocation until the data was written put the item lists first. Sorting by ID also moved dialog 300 to the end.

The sample itself still differed. Its four program resources occupied 98 more bytes, an empty name took one extra byte and no saved address matched. The resource stream started at 6,586 instead of 6,488. Agreement on resource order does not establish that the emulator reproduces a specific Macintosh ROM.

A second check used pairs of Apple developer files. On private copies, Rez replaced the version resources in *ResEqual*, *Get* and *IOCtl*. For *Installer* it appended two size records and then a version record in a separate step. The experimental emulator reproduced the entire data area, directory order, names, attributes and positions of live handles for all 209 resources. The four files still differed in 210, 90, 210 and 412 bytes respectively, all in the reserved header or saved system state. These are packaging tests. They give no match credit to the game.

Apple’s *Compressed PICT Info* artwork provides a separate check on name order. Its five pictures appear in numerical order in both the data and the directory. The name list puts pictures 129, 130 and 131 before 128 and 132. On a fresh Rez copy, asking Rez to set the existing names again for 128 and then 132 reproduced the name list and all seven resource positions, contents and flags. The remaining 170 differences were 138 reserved bytes, three link bytes, two file reference bytes and 27 handle bytes. Three experimental hosts agreed, but all share the same name handling code. The stock emulator stops at `SetResInfo`. This shows one possible sequence of edits. It cannot identify the original editor or establish what a period ROM would do.

Repeating the game update trials with the same resource rules reproduced the earlier results. Delaying allocation changed 179,386 bytes of the CD data area and 2,807 bytes of diskette 1.2 data even though all their individual payloads matched. This is why the comparisons check offsets as well as content.

### Checking the Resource Manager against the ROM listings

Apple’s 30 MPW 3.2.3 ROM maps give the same distance between several pairs of entry points. For example, `SetResInfo` precedes `AddResource` by 74 bytes, and `WriteResource` precedes `HomeResFile` by 58. Both distances agree with the [independently reconstructed Macintosh Plus routines](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/plus/toolbox/resource_mgr.s#L2886-L2939). Those comparisons established the spacing. The subsequent firmware tests used a reconstructed Plus ROM. We have not identified the Mac that saved any particular copy.

The [name change routine](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/plus/toolbox/resource_mgr.s#L3140-L3173) treats a null pointer and an empty string differently. A null pointer leaves the name alone. A supplied name removes the previous entry, and a nonempty replacement goes at the end of the list. This explains how an editor could move an unchanged name without moving the data. In an Apple Rez test we cleared the second of three names and set the first name to its existing value. The corrected experimental emulator put the third name first, the first name last and removed the second. The earlier emulator had retained all three.

We also corrected the byte that holds the [map flags](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/plus/toolbox/resource_mgr.s#L748-L755), the allocation of space for growing records and the handling of pending writes. The [compaction routine](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/plus/toolbox/resource_mgr.s#L936-L1045) closes gaps in physical order. It saves the live map and writes only the first 16 bytes of the file header. Repeating the four Apple tests above preserved the old reserved area of each input file. All 209 resource entries still agreed, including which ones had handles. The remaining differences in *ResEqual*, *Get*, *IOCtl* and *Installer* were 17, 19, 15 and 293 bytes respectively. These tests started from earlier Apple files. No original game fork was used as a starting file.

The [preload routine](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/plus/toolbox/resource_mgr.s#L237-L252) can use a fast path for [specially marked files](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/plus/toolbox/resource_mgr.s#L476-L553). None of the four game forks has that marker. The ordinary path follows the positions in the file. On diskette 1.0, sorting the 40 preload handles by descending address puts 37 in their physical positions and none in their directory positions. The first three are permuted.

With this preload order, the experimental Rez updates still reproduced the data and directory order for all 1,648 resources. The 1996 and 1997 CD forks each differed in 375 bytes, diskette 1.0 in 333, diskette 1.2 in 420 and the demo in 364 after separate registration. No saved handle address matched. The tests model only part of the operating system. They do not change the direct build totals.

#### Does the update require another edition?

We repeated the experiment using only assets available on each release. These trials still used the experimental emulator. **Several different histories produce the same directory order.** The order alone cannot tell us which steps MECC took.

- The 1995 CD includes the earlier monochrome picture in its bundled demo. On the later CDs we used each disc’s own monochrome picture, initially without the `purgeable` flag, as on diskette. Rez then installed the monochrome and color pictures together with the CD settings. [SetupDialog](../src/otmac/helpers.c) uses the color picture when available. REA found different initial forks but identical final forks with the earlier and later artwork.
- For diskette 1.2 and the demo we tried an empty first-use form based on [Personalize and AddKeyResource](../src/otmac12/about.c). Rez replaced it with the edition’s own registration resource. We found no blank Oregon form on the CDs, so this step is an inference. The demo trial also rebuilt the 1.2 dialogs from the demo’s own labels with the earlier version number. All nine dialog resources matched 1.2 in a separate comparison.

The directory entries, names and data matched in all four applications. The full forks still differed in 378 bytes on the 1995 CD, 375 on each later CD, 333 on diskette 1.0, 419 on diskette 1.2 and 364 in the demo. All remaining differences were in the reserved header, the link to another resource map, the file reference and saved memory addresses. No address of a live resource matched.

### Using the Macintosh Plus Resource Manager

The [optional period build](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/README.md#reproduce-the-mac-resource-directory-order) uses MPW Link and Rez with a separate emulator for Rez file updates. We tested the 1995–1997 CDs, both diskettes and the demo from a clean checkout with the original application paths disabled. We tested the 1999 disc separately using its own prepared assets. All seven data forks were empty and exact.

| Edition | Single-pass differences | Plus differences | Reserved header | Map link and file reference | Saved handles |
| --- | ---: | ---: | ---: | ---: | ---: |
| CD 1995 | 926 | 336 | 142 | 5 | 189 |
| CD 1996, 1997 and 1999, each | 923 | 333 | 139 | 5 | 189 |
| Diskette 1.0 | 792 | 289 | 125 | 4 | 160 |
| Diskette 1.2 | 803 | 380 | 161 | 5 | 214 |
| Demo 1.3 | 879 | 324 | 158 | 6 | 160 |

The final three columns count differing **bytes** in the Plus build using the default Finder information and Rez alone. The [optional sound editor](#opening-the-cd-draft-in-apples-sound-editor) resolves all 189 bytes in the last column for each CD. The [volume catalog comparison](#using-the-original-volume-catalog) measures the effect of preserving the full file properties. The complete resource data, type lists, reference order, names, flags and offsets agree across all 1,648 resources when counting the four CD pressings once. Each map also has the correct copy of the 16-byte file header. REA confirmed that the change of packaging left all compiler and assembler objects unchanged. The CD link listing changed because Link now starts with the diskette settings. Rez then marks the remaining segments resident.

#### How the firmware test works

For the private test environment we assembled the [Macintosh Plus revision 3 reconstruction](https://github.com/jonathanschilling/mac_rom/tree/a1fbb34b630fcec00d4afe460a7eb1669bc3a195) separately. Its 131,072-byte image has the published MD5 `8a41e0754ffd1bb00d8183875c55164c`. REA identified the same SHA-256 as the [emulator check](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/rom.go). The checkout contains no firmware.

The emulator reads the [compressed dispatch table](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/plus/boot/vectors.s#L811-L868) to locate system services. The addresses of `UpdateResFile`, `SetResInfo`, `AddResource` and `RmveResource` agree with Apple’s `MacPlusROM.lst` on ETO 13. Four operating system entries also supply the internal preload, compaction, map creation and resource loading routines. A 24-bit guest address space matters because the Plus checks bit 29 of a filename pointer for the resource flag. Ordinary stack pointers in the stock emulator can have that bit set.

The guest executes the firmware’s resource open, update, editing and close routines. The [File Manager adapter](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/catalog.go) also runs the firmware’s `HCreate` and `FlushFile` services. The emulator provides the volume storage, allocator, tool loading and resource lookups. We did not boot a complete System release. In a separate check, we used Rez to update older copies of four Apple files to later versions. All 209 entries had the correct data, positions, names, flags and pattern of live handles. The whole files differed in 42 bytes for *ResEqual*, 38 for *Get*, 49 for *IOCtl* and 325 for *Installer*. The File Manager stored the temporary names used for these controls. In the previous test without the File Manager those counts were 17, 19, 15 and 291. Two independent setups produced identical emulator executables.

#### Using the original volume catalog

The [preparation script](../tools/period/mac/prepare.sh) records the application type, creator, Finder flags and creation date established from the distribution catalogs. A raw resource fork lacks the original filesystem directory. With the image available, the [optional reader](../tools/period/mac/catalog.sh) follows the HFS catalog leaves and saves both 16-byte Finder fields. The reader never follows application extents. In both cases the build reads the temporary file’s modification time as a local clock reading. Moving that time forward one day changed only bytes 115, 116 and 117 of the CD fork. Its creation date advanced exactly 86,400 seconds.

The emulator mounts a temporary volume for each invocation. It imports writable files on demand, using the same clock for each pass. It resolves the parent directory and supplies a catalog entry and one disk block at a time. The firmware builds the filename key and file record. When Rez closes a modified fork, the firmware updates the lengths and saves the recovery information before the emulator writes the file. The original game and its saved memory addresses are unavailable to the guest. The comparison below uses the Plus firmware and Rez alone.

| Original image | Differences in the 78-byte record | Differences in the complete fork | Fields that still differ in the record |
| --- | ---: | ---: | --- |
| CD 1995 | 6 | 336 | Earlier Finder icon position |
| Diskette 1.0 | 0 | 283 | None |
| Diskette 1.2 | 5 | 380 | Filename padding and earlier icon position |
| Demo 1.3 | 0 | 322 | None |

The File Manager reuses its working memory when it looks up a name and then creates the missing file. In the Plus firmware the second key begins six bytes before the first. For a 12-character filename, the byte after the name still holds the seventh character of the earlier lookup. This explains the space after the name on diskette 1.0 and in the demo. It also accounts for the alignment byte in 450 of 450 eligible records on an independent MPW 3.1 volume. Diskette 1.2 instead has a value of 2 in both its live and saved key. Its icon position also changed between the last resource update and distribution. The [System 7 test](#why-is-the-byte-after-the-diskette-filename-different) explains the alignment byte. The earlier icon position remains unresolved.

The catalog test leaves every byte outside the 78-byte record unchanged. The other 162 reserved bytes include remnants from unrelated files. Supplying those fragments to a build would defeat the comparison.

#### Why is the byte after the diskette filename different?

Apple’s System 7.0.1 and 7.1 change the catalog setup routine at low-memory address `$0770`. When the caller creates a file, the new routine saves two extra values, the volume’s modification time and a return address. On the way back it checks whether the volume needs updating. A filename lookup takes the original path. The extra eight bytes on the creation path move the new catalog key 14 bytes below the previous one, compared with six on the bare Plus.

A catalog key starts with six bytes followed by the length and characters of the name. A 12-character name therefore leaves its alignment byte at offset 19. Starting the second key 14 bytes lower puts that byte at offset 5 of the earlier key, the low byte of the parent folder number. The root folder is number 2. For a 14-character name the first character survives instead.

In 90 isolated 68000 trials we tested every even filename length from 2 through 30 with three parent numbers, on both the bare Plus and the Plus with the System 7.0.1 routine. All positions agreed with the stack calculation. In a separate Rez test the same length of 12 gave 2 in the root and 10 inside folder 10. A 14-letter name beginning with A left an A. The 14-byte calculation also explains 1,674 of 1,691 eligible saved records on ETO 13. It accounts for the two 12-character names on the 1.2 disks, *Oregon Trail* and *Oregon Color*.

The optional [System runner](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/system.go) reads three resources from an independently supplied System file. Apple’s `dcmp` 2 unpacks `lpch` 31. Parts of `boot` 2 identify the ROM, construct the loader tables, resolve the catalog routine and install it in the guest. Its table selects entry 377 for the catalog vector. The handler at `9084` recognizes the return to Plus ROM offset `604E`. Its completion routine starts at `74EE`. The emulator runs only these parts of System startup. It reserves 4 KiB for the loader, which installs 1,164 bytes of code. The Mac creates the catalog key without any supplied padding. We cannot identify the actual Mac model or System version used by MECC from this byte.

#### How did the diskette version change?

The surviving 1.1 and 1.2 versions have a 35-byte `vers` 1 resource. They differ at just three positions, the revision byte and the final digit in each of the two labels. The [diskette recipe](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/version.awk) recreates the 1.1 label with the owner’s 1.2 attribution. The draft record matched the earlier copy in a separate comparison. After the dialog update, the [last step](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/package.sh) runs Apple’s SetVersion 3.2.1 with `-t vers -i 1 -sr 2`. It changes all three bytes and preserves the position at file offset 241,520 and the purgeable flag.

| Diskette 1.2 build | Header outside file record | File record | Map link and file number | Saved handles | Total differing bytes |
| --- | ---: | ---: | ---: | ---: | ---: |
| Plus and Rez | 156 | 5 | 5 | 214 | 380 |
| Plus, Rez and System 7 catalog | 156 | 4 | 5 | 215 | 380 |
| Plus and SetVersion | 156 | 5 | 5 | 118 | 284 |
| Plus, SetVersion and System 7 catalog | 156 | 4 | 5 | 119 | 284 |

All 415 entries agree in name, attributes, position and content. All 31 resources with saved handles on the diskette also have handles in the last two builds. Those builds have nine extra handles, compared with 41 extra after Rez alone. No loaded address agrees in full. Running the catalog extension changes the guest’s memory use. One byte in a handle that happened to agree in the first SetVersion build differs in the second. REA found only the resource fork changed between the two build directories.

We also tried repeating the long version label on the SetVersion command line. That produced the same content, but 285 bytes differed. A final `Rez -a -ov` replacement moved the version to 474,808 and left 226,402 differences. For demo 1.3 an in-place revision also gives the right label, but the original demo moved the record to 474,672 immediately before `MECC` 4 and left no handle on it. The demo keeps its separate Rez passes. The tests establish a possible workflow for 1.2. They do not identify the original editor.

#### Can Finder recover the diskette icon position?

The diskette's file record contains the same icon position twice, at byte offsets 76 and 92. Each position is a pair of 16-bit numbers, vertical first. The build with the default Finder information writes (0, 0) in both places. Four bytes differ, at offsets 77, 79, 93 and 95. The original record holds (73, 186), while the disk's directory gives (104, 192). Moving the game back by the distance the AppleTalk icon moved would give (73, 187).

With `MAC_ICONS=1`, [preparation](../tools/period/mac/prepare.sh) reads both pairs as signed coordinates from the owner's verified fork. It checks that the pairs agree and puts the position in `Finder.dat`. MPW Shell runs `SetFile` before Rez writes the application. The Mac File Manager creates both copies of the position when it saves the file. The original header stays outside the guest.

We built the game twice from clean inputs on System 7.0.1, with and without this option. The two 482,262-byte forks differ only at the four offsets above. With the saved position, all 256 header bytes and all 415 resources match. The 124 differences start at `0x73EF0` in the resource map. The experiments below ask whether the distribution disk alone would let us infer the same coordinates.

To test whether Finder could distinguish those last two horizontal positions, we gave four empty text documents the names and earlier positions of the visible files on Disk 1. We opened their folder on a Macintosh SE running the System 7.1 developer seed in MAME. We closed the windows, shut down from Finder and read the positions back from the disk. In the control run, all four positions stayed put. Using **Special → Clean Up Window** before closing the folder gave these results.

| Document | Starting position | After cleanup | Disk 1 directory |
| --- | --- | --- | --- |
| Installer | (7, 131) | (0, 128) | (0, 128) |
| Install | (104, 64) | (104, 64) | (104, 64) |
| AppleTalk | (73, 123) | (52, 128) | (104, 128) |
| Oregon Trail | (73, 186) | (52, 192) | (104, 192) |

Repeating the experiment with the game document one pixel to the right at (73, 187) produced the same four positions. Finder rounded both values to 192. It also placed the last two icons one row above their final locations. This command alone cannot explain the directory layout or tell us what the earlier horizontal position was.

We checked folders on Apple's ETO 13 disc with the same Finder view as Disk 1. We counted visible files with the Finder initialization flag set and nonnegative icon positions. Of 1,669 files, 1,536 sit on a grid of 52 pixels vertically and 64 horizontally. Among neighboring positions in the same folder and row, 439 pairs were 64 pixels apart and none were 63 apart. These experiments supply no coordinates to the game build.

We checked a second copy of the game's catalog record in unused space on Disk 1. Both 102-byte records give (104, 192). The old and current Desktop maps identify the application by creator, parent folder and name. Neither supplies the older coordinates. Two folders on Apple's MPW disc show why the earlier gap is uncertain. In MPW 3.0 the saved positions of *Suspend* and *Quit* are 64 pixels apart horizontally. In MPW 3.1 they are 63 pixels apart. Both pairs end at the same catalog positions. Their view and flags differ from the diskette's. We have no independent basis for adjusting the game icon by one pixel.

We also searched Disk 1 with the game's resource fork excluded. The installer describes the source and destination files but gives no coordinates. We found four candidate positions on row 73 with horizontal coordinates from −5 through 449. Two belong to AppleTalk at (73, 123). The other two, at (73, 107), are pixels in the same small icon (`ics#` 1313) in the old and current Desktop files.

#### Where was the CD icon before distribution?

A file can retain an older Finder position in its recovery record after someone moves its icon. This happens on all four CDs. The [optional layout calculation](../tools/period/mac/icons.sh) estimates that earlier position from other files on the same CD. Coordinates below are vertical first. The calculation never reads the game’s saved position. We check it separately against the result.

| Pressing | Guide | License | Reader Help | Predicted game | Saved in game | Final catalog |
| --- | --- | --- | --- | --- | --- | --- |
| 1995 | Unplaced | Unplaced | Unplaced | Unplaced | Unplaced | (3, 83) |
| 1996 | (57, 24) | (109, 24) | (213, 24) | (5, 88) | (5, 88) | (0, 64) |
| 1997 | (58, 42) | (110, 42) | (162, 42) | (6, 106) | (6, 106) | (1, 169) |
| 1999 | (60, 76) | (112, 76) | (164, 76) | (8, 204) | (8, 204) | (8, 162) |

On the 1995 CD the four other visible files in the root with readable positions all have (−1, −1). On the 1996 and 1997 CDs the guide and license occupy the same column one row apart. Reader Help occupies a lower row in that column. The seven applications in *MECC Demos* form a centered title above three paired rows. The first two rows confirm a spacing of 52 pixels vertically and 128 horizontally. Moving this arrangement so the guide occupies the top left position in the first pair places the game one row up and half a column to the right.

As a separate check, we grouped all the visible root files with saved positions, excluding the game, by their alignment on the grid measured in *MECC Demos*. Three of five in 1996 and five of six in 1997 agree. Taking the first position in the majority group as the top left member of the pair led to the same answer. The other icons do not all follow the pattern. This is an inference about the layout. It does not establish a particular Finder command or the order in which MECC moved the files.

The 1999 disc has no *MECC Demos* folder. Instead, *Installer* at (8, 76) heads a column of four icons, each 52 pixels below the previous one. In *Ereg/Mac*, three utilities occupy one row and two more sit immediately under the first two. Their positions give the same row height and a column spacing of 128 pixels. We assumed the game sat one column to the right of *Installer*. That predicts (8, 204), even though the final volume catalog places the game 42 pixels farther left.

We also ran the calculation on isolated headers of the companion files with no game present. Changing the origin and spacing in synthetic copies of both layouts moved the predicted position accordingly. The script rejected an inconsistent grid and a file of the wrong type. It supplies the position to the private Finder information before building. The File Manager writes the recovery record when the application is saved.

With both the layout and sound editor options, each clean CD build matches **all 78 bytes** of the file record and all 423 entries. REA found that only the resource fork changed from the sound editor build. Six bytes changed on the 1995 disc and three on each later disc. Comparing all six pairs of builds gives exactly the same byte offsets and values as comparing the corresponding originals. Each fork still has **141 differing bytes**. Of these, 136 lie in the unused space around the record, three in the pointer to another map and two in the file reference. Nothing supplies those bytes to the build.

#### What the build reconstructs

- On the CD, the [first Rez pass](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/package.sh) uses the disc’s own monochrome About picture with the diskette attributes. A separate pass adds the messages. The next pass supplies both pictures and the program. The last pass applies the CD flags from the last segment back to the first, using [names from Link](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/resident.awk). This puts the picture type earlier in the directory and the segment names in the correct order. Rez leaves 63 handles in the map. The optional editor step leaves none, as on the CD.
- The diskette versions begin with a [blank registration](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/registration.r) based on the game’s first-use check. The blank fields are inferred. By default, Rez replaces this resource with the owner’s own version. On 1.0 this gives 41 handles in common with the 54 on disk. The [optional first launch](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/README.md#register-the-10-diskette-copy) runs the registration dialog and reproduces the set of 54. On 1.2, Rez leaves all 31 and 41 additional handles. The optional version update reduces the extra count to nine.
- The demo builds the earlier dialog lists using the retail version number, then updates them from the demo’s private labels. Installing the registration separately leaves handles on the same 40 resources as the demo. None of the saved addresses match on any diskette or demo.

These steps establish one way to reproduce the layout. They do not establish MECC’s production sequence. The comparison counts all remaining bytes, including data left in the reserved header by the file system.

### Who wrote the saved file record?

Apple’s March 1988 technical note FL 19, preserved on the ETO 13 disc, says the File Manager saves information for file recovery when accessing resource forks. We compared bytes 48 through 125 with the original HFS catalogs on two Apple developer discs. Of 7,156 forks with matching filenames and a saved record, 6,684 matched the entire record. For all 1,101 names short enough to expose the file ID in the unused name space, all four ID bytes matched.

The [reconstructed Plus File Manager](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/plus/os/file_mgr_io.s#L475-L515) gives an independent explanation for this exact layout. When updating the catalog for a resource fork at least 128 bytes long, it retrieves block zero and copies 32 bytes starting at the filename, 18 bytes of file flags and Finder information, 16 bytes of extended Finder information and three four-byte values. Those values are the creation date and the logical lengths of the data and resource forks. The [resource creation routine](https://github.com/jonathanschilling/mac_rom/blob/a1fbb34b630fcec00d4afe460a7eb1669bc3a195/plus/toolbox/resource_mgr.s#L649-L678) writes 16 bytes at the start and an empty map at byte 256. Neither routine initializes the other 162 bytes between them.

The first 32 bytes start at the catalog’s length-prefixed filename. The other 46 hold flags, Finder information, the creation date and the two fork lengths. The installation copies on the 1995 and 1996 CDs and the demo agree with their catalog records. The root CD copies and diskette 1.2 preserve earlier Finder positions. The 1.0 disk image also preserves information from an older volume. Reproducing a timestamp alone cannot recover these records. The [comparator](../tools/otmatch/check_mac_comparison.py) reports differences within those 78 bytes as part of the full header count.

A useful check is to compare the 1996 and 1997 CDs directly. Their root applications differ at just three byte positions, 79, 93 and 95. The Finder icon coordinates change at 93 and 95. The 15-character filename leaves room for part of the catalog record, so bytes 78 and 79 repeat the vertical coordinate at 92 and 93. The two installation copies match in full. The direct build differs from both root applications by the same count of 923 in a single Rez pass. The optional layout reproduces those three differences.

The January 1999 CD provides another check. Its four Windows game files match the 1997 copies byte for byte. The Macintosh installation copy also matches. The application at the root of the disc differs only at the same three offsets, where the saved vertical and horizontal positions change from 6 and 106 to 8 and 204. The [1999 layout calculation](#where-was-the-cd-icon-before-distribution) reproduces all three differences from the installer and registration files.

#### How the application fork is created

We traced MPW Rez 3.2.1 while creating a small file with one resource. In direct mode Rez writes all 256 header bytes. With `-a` and an empty fork, Rez asks the Macintosh Resource Manager to create the file. The Plus ROM writes the 16-byte header at zero and the 30-byte empty map at 256. After adding the resource, Rez rewrites only the first 16 bytes of the header. This leaves the gap available for the File Manager's recovery record and any earlier contents of the disk buffer.

The earlier emulator handled `CreateResFile` by supplying its own empty map. Switching to the ROM exposed an error in the emulated File Manager. It refused to write the map beyond the 16-byte end of file and returned `eofErr` (−39). The [setup script](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/setup.sh) now allows a write to extend a file past its old end. A fresh volume supplies zeroes for the unwritten gap. Reads still report end of file. The [new runner](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/rom.go) dispatches `CreateResFile` to the ROM. The [first Rez pass](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/package.sh) uses append mode with this runner. The previous kit keeps direct creation.

The CD's artwork and messages together exhausted the 24-bit guest's memory in append mode. We put the messages in their own Rez pass, preserving the resource order. REA confirmed that two independent setups produced the same four runners. We then rebuilt from a clean export using prepared inputs with no access to the original applications. The new path reproduced the previous data and resource forks exactly for the 1995–1997 CD pressings, both diskettes and the demo. This includes a first launch on the emulated SE for 1.0. The differences in that earlier test were 141 bytes on each CD, 187 on 1.0, 284 on 1.2 and 322 on the demo.

The unregistered 1.0 file in `FirstUse` did change. All 395 resources have the same contents, positions and attributes as before. The first pass now saves the duplicate header, the map link, the file reference and 395 distinct handles. The previous direct writer left all handles clear. All 1,198 differences occur in the resource map. The surviving 1.1 application also has one distinct handle per resource, 406 in total. This is consistent with saving a whole file in one pass. It cannot identify the program that saved 1.1. Opening the new 1.0 file and registering it on the SE replaces the first pass’s handles with the 54 saved by the game.

#### How unused bytes can survive a save

The 162 bytes at offsets 16–47 and 126–255 in the surviving 1.1 application, diskette 1.2 and demo 1.3 match the same positions in sector 368 of Finder 7.0’s resource fork. The three applications may have inherited them from one earlier file. That sector contains **compressed** `CODE` 112. Its expanded instructions lack the matching sequence. Several CD companion files preserve fragments of other Finder sectors.

We searched two Finder versions at every byte offset. Among 846 Apple developer files with at least 64 different byte values in these ranges, 199 matched and 197 had a match at a 512-byte sector boundary. Six 341-byte files even matched all 171 bytes beyond their logical end in the same sector. Those tail bytes played no part in selecting the files. This points to partial writes over earlier disk contents or a reused buffer. The test cannot distinguish the two or explain every game edition. No such fragments are supplied to the build.

Eight tests with synthetic files confirmed that the Plus ROM can leave these bytes behind in the disk cache. On an empty fork, `CreateResFile` writes 16 bytes at the start and 30 at offset 256. The File Manager skips the disk read when reusing a buffer for that new block. It later writes the catalog information at offsets 48–125. With two cache buffers, two partial reads of different sectors before creation left all 162 reserved bytes from the earlier sector. A cold cache left zeros. An aligned whole-sector read bypassed the cache. This explains a possible source of the bytes. The exact reads before the original builds remain unknown.

Sector 368 contains the last 422 bytes of Finder 7.0's compressed `CODE` 112, then the length and start of `CODE` 113. The System 7.0.1 resource loader (`PTCH` 0) checks the first 22 bytes of each record, then reads the remaining compressed data. For 113 the two requests start at offsets 188,838 and 188,860 and read 22 and 1,753 bytes.

We replayed those request sizes and positions on a **synthetic file** with a distinct pattern in each sector. The unmodified Plus ROM with two buffers kept sectors 368 and 372, passing the three complete intervening sectors directly to the caller. Creating an empty resource file immediately afterward left all 162 unused header bytes and the 226 bytes after the end of the new file from sector 368. Reading 112 alone left sector 367 instead. Reading 112 then 113 left 368. Reversing the order left 367.

System 7 changes the result. We ran the cache routines from `ptch` 41 of System 7.0.1 and 7.1 with simulated storage. A 32 KiB cache kept only the first and last sectors of the 113 read. A 64 KiB cache kept all five, even though the device received the same three read requests. In both cases a new file on a cold volume retained zeroes. Separate trials with 63 or 127 consecutive single-sector reads filled enough of the respective caches for creation to reuse the first sector. These tests explain why whole sectors can survive. They do not establish the historical cache size, program or sequence of reads. The game builds supply no Finder fragments.

#### What Finder actually read at startup

We booted a Macintosh SE in MAME with the unmodified System 7.0.1 and Finder 7.0 from the 1.0 disk image. We transferred just those two system files to a fresh 20 MiB SCSI volume. We observed file reads and cache entries without changing the guest's memory. The 32 KiB cache held 64 sectors. Finder's own resource fork occupied file reference 284.

| Finder segment | First offset in the fork | Bytes in the two reads | Sectors seen in the cache |
| --- | ---: | --- | --- |
| `CODE` 111 | 186,882 | 22 and 1,240 | 365, 366, 367 |
| `CODE` 113 | 188,838 | 22 and 1,753 | 368, 372 |
| `CODE` 112 | 188,144 | 22 and 672 | 367, 368 |
| `CODE` 123 | 196,821 | 22 and 387 | 384, 385 |

Finder loaded 113 before 112. The later read of 112 reused sector 368. In three clean boots, buffer 2 held sector 368 at frame 2,981. By frame 3,153 the same buffer held sector 385 from `CODE` 123. Opening the disk window after startup did not bring sector 368 back during the observation. We confirmed the sector numbers both from the cache descriptors and by comparing checksums with the Finder fork.

This gives a way for the right sector to reach the cache during an ordinary boot. In this configuration it had already been replaced by the time a user could start an editor from the disk window. A later read, a different cache history or a different source for the bytes would still be needed.

We then created three folders on a fresh test volume. In Finder we selected all three and chose **File → Make Alias**, then shut down through the Special menu. Selecting all three had released `CODE` 112. Finder loaded it again just after creating the aliases. This brought sector 368 back into the cache during ordinary use, too late to supply any of those three headers.

The first alias inherited all 162 unused header bytes from Finder sector 393. We saw the same cache buffer pass from that sector to the first block of the new file. The next two aliases had different remnants. All three saved the same next map pointer, file reference and resource handle. On Apple's developer disc, nine folder aliases dated November 16, 1993 share the same three values with each other. Seven of those nine preserve seven different sectors of Finder 7.1. The alias experiment shows how the saved addresses can repeat even when the header bytes change. It does not establish which program created the game file.

In a second experiment we released `CODE` 112 by selecting all the items in a folder, then opened Get Info on the volume before making aliases. Finder reloaded that resource and put sector 368 in cache slot 39. While making 32 folder aliases, the File Manager first reused that slot for the second sector of alias seven, then for the first sector of alias eight. After shutdown none of those 32 headers contained the target sequence.

#### Can Finder leave the exact bytes found in the game?

**Yes, in a new file.** We repeated the 32-folder experiment with shorter pathnames. On a volume named *HD*, the folders ran from `HD:A:B:F01` to `HD:A:B:F32`. Each alias now fit in 506 bytes. The cache trace showed slot 39 passing directly from Finder sector 368 to the first block of the 25th alias. After shutdown, aliases 25 and 26 had the same 162 unused header bytes as diskette 1.2 and demo 1.3. Even the six bytes beyond the end of each file matched the end of that Finder sector. A second clean boot reproduced both results.

The file can also span two sectors. On volume *Work*, files for `Work:Art:Box:F01` and its siblings took 514 bytes. The second block of alias 21 retained the last 510 bytes from Finder sector 368. Aliases 22, 24 and 25 contained the full 162-byte sequence in their first blocks. For 521-byte aliases with folder names starting at `File01`, only alias 10 matched. Trials with 528- and 530-byte aliases produced no matches. Pathnames affect both the amount written and the order of cache use.

Only the System and Finder files went onto the blank boot volume from the original disk. No game files were present in these tests. The experiment establishes how ordinary System 7 file creation can leave exactly the observed bytes. It does not identify the original build steps. The build uses neither these aliases nor their contents, and the 156 nonzero bytes still count as differences.

Of the 197 aligned matches on the developer disc, 86 came from sectors entirely inside a Finder resource. This includes all six examples with matching bytes beyond the end of the file. The bare Plus would bypass the cache for such sectors in a single read of the resource. System 7 can keep them. This makes System 7 a better candidate for testing the effect of ordinary file copying. The 1.0 picture fragments cross a sector boundary in the distributed file, but [building the two sets separately](#how-did-the-color-pictures-reach-the-10-header) explains the alignment.

#### Can we identify the tool that left bytes in the CD header?

All four CD applications agree at offsets 16–47 and 126–255. We compared all 162 bytes, including 26 zeros. The fragments overlap the MPW runtime routines `read`, `write` and `ioctl`. Many tools contain the same code. On ETO 13, 70 distinct resource forks share 744 consecutive bytes around these fragments. Measured from the position corresponding to the start of the game header, the shared range runs from 274 bytes before it through offset 469. Only the last 42 bytes of a 512-byte sector extend beyond that range. The game preserves none of those 42 bytes.

We searched the complete [Apple ETO disc images](https://archive.org/download/E.T.O.10Feb93.toast/), counting duplicate copies and space outside files. For the cache behavior above, the two ranges must start at offsets 16 and 126 in the **same 512-byte sector**.

| Apple developer CD | Matches at any position | Matches at a sector boundary | Aligned matches within a file |
| --- | ---: | ---: | ---: |
| ETO 10, February 1993 | 114 | 2 | 0 |
| ETO 13, December 1993 | 105 | 0 | 0 |
| ETO 15, July 1994 | 37 | 0 | 0 |

On ETO 10, the two matching sectors start at disc offsets 485,229,056 and 519,278,080. The first lies 7,168 bytes into the space allocated to the 541-byte data fork of `FStubs.a`. The second lies 18,432 bytes into the space allocated to the 17,141-byte resource fork of `WhereIs`. Both lie past the end of the file. An ordinary read of either file would miss them.

The two sectors agree for all 512 bytes. Of the 70 ETO 13 forks, only StreamEdit in MPW 3.2.3 and in MPW for 68000 contains the full sequence. In both it starts at offset 29,186, two bytes into sector 57. The two readable copies of StreamEdit on ETO 10 also have it at 29,186.

We compared the bytes on either side with StreamEdit from MPW for 68000. Both disc images contain six copies of the 512-byte sequence. In each image two are in StreamEdit files and the other four start in unused file space. Only these two on ETO 10 are sector-aligned.

| ETO 10 file whose allocation contains the sector | Matching bytes before the sector | Matching bytes from the sector start | Total consecutive bytes |
| --- | ---: | ---: | ---: |
| `FStubs.a` | 1,300 | 2,048 | 3,348 |
| `WhereIs` | 1,241 | 2,048 | 3,289 |

Each aligned copy starts exactly 122,366 bytes after another copy. For `FStubs.a`, the preceding copy lies beyond the end of `Count.r`. For `WhereIs`, it is inside StreamEdit itself. This points to repeated fragments on Apple's disc. It does not establish that MECC used StreamEdit or that reading a file would supply the same bytes to the game. The build still differs in all 136 nonzero bytes in these ranges.

#### Can a whole sector from an MPW tool survive in a header?

On ETO 13, **StreamEdit in Latest MPW** has a different clue in its own header. All 162 unused bytes agree with two sectors from MPW 3.2.3, sector 32 of Entab and sector 57 of SetVersion. Both start 42 bytes farther into the shared runtime than the window in the game. The two older StreamEdit copies discussed above contain the game's sequence two bytes past a sector boundary.

All 70 matching ETO 13 windows begin at least 350 bytes after the length field of a `CODE` resource and have at least 2,116 bytes left from the window's start to the end of that resource. If the window were sector-aligned, a full load would span at least four complete sectors starting there. The [32 KiB cache](#how-unused-bytes-can-survive-a-save) bypasses those sectors.

We tested the System 7.0.1 and 7.1 cache routines with synthetic sectors. For each resource we read a 22-byte prefix and the rest of the record, then filled the remaining cache with separate 512-byte reads. The table gives the smallest cache tested in 32 KiB steps that kept the interior sectors. Both systems gave the same results.

| MPW 3.2.3 resource | Offset and length including length word | Complete interior bytes | Cache | Extra reads | Sector retained in new file |
| --- | ---: | ---: | ---: | ---: | ---: |
| StreamEdit `CODE` 5 | 28,798 and 2,570 | 2,048 | 96 KiB | 186 | 57 |
| SetVersion `CODE` 6 | 28,792 and 4,218 | 3,584 | 128 KiB | 247 | 57 |
| Entab `CODE` 7 | 15,954 and 4,894 | 4,096 | 160 KiB | 310 | 32 |

After the ROM created and closed an empty resource file, all 388 untouched bytes in its first sector came from the indicated sector. One fewer read selected the preceding sector and one more selected the following sector. This shows how the Apple example could arise. Different read sizes could change the result. These controlled reads are separate from the build.

#### Can the assembler explain the CD header?

**Apple’s Asm 3.2.1 contains an exact match at a sector boundary.** On the [MPW floppy set](https://archive.org/details/compiler-mpw-3.2-mac-68k-ppc), open `MPW Asm.image` and check `Tools:Asm`. Version resource 1 identifies the assembler as 3.2.1. Version resource 2 identifies the MPW suite as 3.2.3. The suite number alone also describes disks with Asm 3.2.2.

Count sectors from zero in the **resource fork**. Sector 341 starts at byte 174,592, inside `CODE` 21 (`INTENV`). At offsets 16–47 and 126–255 this sector agrees with the CD applications in all 162 positions, including the 26 zeros. In Asm 3.2.2 the same sequence starts 300 bytes later, partway through a sector.

We tested three separate questions.

- **Does the assembler change the program?** We built the 1997 CD twice, changing only the two forks of Asm. REA found all 65 output files identical, including the eight assembler objects. Both resource forks still differed from the CD by 141 bytes.
- **Can the File Manager leave those bytes in a new file?** In the System 7.0.1 and 7.1 cache tests we read 22 bytes at offset 174,204 and the remaining 5,084 bytes of the record. The 32 and 128 KiB caches bypassed sectors 341–349. At 160 KiB, 308, 309 and 310 separate sector reads selected sectors 340, 341 and 342 respectively for reuse. Only 341 matched all 162 bytes. This experiment controlled the reads. The build leaves cache management to the system.
- **What happened during an ordinary build?** We booted a Macintosh SE with System 7.0.1 and MPW Shell 3.2.3. The default 32 KiB cache skipped sector 341. With 192 KiB selected in the Memory control panel, the sector stayed in the cache during assembly. We used the freshly compiled C objects, assembled all eight sources on the SE and ran Apple Link 3.2.3 there. The 24 linked code resources matched. Rez 3.2 read the linked application directly. After the Plus sound edit, all 423 resources and the complete file record matched.

The first two SE trials left different sectors in the reserved space. With a link map, the 162 bytes came from sector 184 of `Oregon.map`. With map output disabled and Rez reading the three linked controls directly, they came from sector 465 of MPW Shell’s resource fork. These trials left **166** and **161** differences respectively, including five differences in the resource map in each case.

#### Can Rez create the CD application before Link finishes the game?

Yes. The [CD recipe](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/package.sh) starts with artwork and controls. Only the third Rez pass needs the main application from Link. We tried creating the file after assembly on the SE, then linking the game before adding the messages. The order of resources in the game stayed the same.

In the two 192 KiB runs below, the SE also compiled `controls.c`, ran Lib to select the picture button procedures and linked the three controls before the first Rez pass. REA found the same ten object files as in the command-line build. The eight assembler outputs, `controls.o` and `procedures.o` matched in all 19,330 bytes.

| Work on the SE before the first Rez pass | Disk cache | Source of the 162 reserved bytes | Whole fork differences |
| --- | ---: | --- | ---: |
| Assemble seven game objects and use the existing controls | 32 KiB | Finder sector 453 | 165 |
| Assemble all eight objects and build the controls | 192 KiB | Finder Preferences sector 0 | 167 |
| Also link and run [MakeList](../tools/period/mac/make_list.c) | 192 KiB | Finder sector 166 | 166 |

The default cache skipped Asm sector 341. At 192 KiB the File Manager reused its buffer for sector 32 of the new application. Building the six-byte list control in the same session moved that reuse to sector 72 of the artwork source. For this explanation of the CD header to hold, the system would have to reuse that buffer for sector **zero** of the application. We observed each reuse without writing to guest memory.

All three runs used the 1997 CD inputs and finished with the Plus sound edit. All three data forks were empty. Each resource fork matched the regular build from byte offset 256 to the end of the file. All 423 resources matched the CD, and the same five resource map bytes still differed. The regular Plus build left **141** differences.

#### How did the CD header match?

**The system reused a disk buffer from Apple's assembler.** All four [CD builds](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/README.md#build-the-cd-in-mpw-shell) reproduced the complete 256-byte header, including the 162 bytes outside the file record and the four resource offsets and lengths. Each file now differs in **five bytes**.

On an emulated Macintosh SE we set the disk cache to 192 KiB in the System 7.0.1 Memory control panel. We assembled eight objects with Asm 3.2.1, compiled the list helper with C 3.2 and built the other controls with C 3.1. We used the 68000 versions of Link and Lib from ETO 13. Rez started with the artwork. Link then built the application, and Rez added the messages and the linked program and set the segment attributes. The last step used the [Plus sound editor](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/sound.sh).

In the 1997 test we observed the File Manager reuse the buffer holding sector 341 of Asm's resource fork for sector zero of the new application. The ten assembler, control and librarian objects matched the command-line build. The list helper's six-byte output matched too. With the observation code removed, the makefile reproduced the same complete file. REA verified the 499,083-byte resource fork with SHA-256 `5f71d2a788692fb9f43250accd100186a4eeeba0032860f53a8a491c25f7357c`. The [build](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/cd.sh) never reads the cache or copies bytes from the original header.

This is one way to reproduce the header. It does not establish MECC's build order or machine settings. Changing the tools or the files on the HFS disk can change which buffer gets reused. For example, with Link and Lib 3.2.3 the same assembler sector went to the artwork source instead.

For each of the 1995, 1996, 1997 and 1999 CDs we prepared the icon position and sounds from that disc and ran a clean build. All 423 resources matched. The data fork was empty. The five consecutive differences start at offset `0x7801C` in the resource fork. Three bytes belong to the next map pointer (`$00D79150` on CD, `$00100210` after the sound edit) and two to the file reference (`$189C` and `$00BE`). The [booted editor tests](#opening-the-cd-draft-on-a-booted-mac) also left different values in those fields.

#### Simulating the Mac on Windows

The emulated Macs showed which facts about a machine end up in the file. A [small simulation](../tools/period/mac/native/README.md) now supplies those facts on Windows without a ROM or system disk. In December 2026 it reproduced the four CDs and diskette 1.0 exactly from source, each compared as a whole resource fork.

**The program.** The first version was a set of changes to [mps](https://github.com/elliotnunn/mps), an MPW emulator written in Go. We then rewrote the parts these builds use as one C program, which the build compiles with the `gcc` that accompanies GNU Make. Both versions produced identical files for all seven Macintosh builds.

**Resource order.** We first ran the Plus ROM’s own resource routines and matched the CDs with them. The replacement in [resources.c](../tools/period/mac/native/resources.c) then gave the same bytes. New and enlarged resources go at the end of the file. Saving closes the gaps in order of position.

**Diskette 1.0.** Registration saves 54 memory addresses. We logged every slot the Mac allocated and released on an emulated SE. It always reuses the slot released last, so the order of allocations decides every address. System routines take six slots, the clipboard one and the resource map the next. The resources marked for loading follow in file order, then the code segments as the game calls them, then the windows and the registration dialog. The game releases one version resource twice. The Mac answers the second request with error −111, and so does the simulation. The file number is `$011C` because three files were already open: the disk’s two directories and System. One detail is fitted. A slot must stay occupied while the first two resources load.

**The CDs.** The last change removed six sounds, so the file holds one address and one file number. System 7 places a program at the top of free memory, less its memory limit. The top was measured on an emulated IIci. The limit of 2,070,772 bytes is fitted, and one value serves all four discs.

**Header bytes.** The File Manager leaves part of the header unwritten, and it keeps what the disk buffer last held. For the CDs that is a routine from Apple’s MPW library. The trace found it in the assembler from MPW for 68000. The same bytes are in the standard C compiler, assembler and Rez, so the build reads them from the standard assembler. For diskette 1.0 it is part of *Oregon Color*, which the build packages first.

**Diskette 1.2 and the demo.** Both files hold the same 162 leftover bytes. They sit at byte `$2E000` in the resource fork of Finder 7.0, and the diskette 1.0 disk has that Finder in its System Folder. With that block, the staged Rez passes and the earlier icon position, every byte agrees except in the saved handles.

The program that saved each file last is unknown, so two facts about it are fitted: the number of open files and the address of its own resource map. Handing out slots downward from the best starting point leaves 30 of 124 handle bytes different in 1.2.

The demo’s last 19 handles have the spacing of the [System 7 file dialog’s window](#why-does-the-six-step-cycle-repeat). The simulation releases a window’s slots in the order measured on the IIci. With the window’s position fitted, all 19 are exact. For the first 21, handing out slots downward leaves 28 bytes different. *Canada GeoGraph II* and *Dr. Quandary* have almost the same sequence there, so it comes from MECC’s preparation tool and not from the game. Without that tool we have no independent account of it. **The build therefore copies the rest from the originals**: 31 handles for diskette 1.2 and 21 for the demo, listed in [mac12.txt](../tools/period/mac/native/mac12.txt) and [mac13.txt](../tools/period/mac/native/mac13.txt). Both files then match in full. That match is evidence for every other byte, not for these addresses.

#### Opening the CD on a Macintosh IIci

**Which parts of the sound edit affect the last five bytes?** The pointer identifies the editor’s resource map in memory. The file number tells us where the system kept the open game file. We followed both while PSoundApp 1.1b3 edited a fresh 1997 draft on an emulated IIci with 16 MiB of RAM, 32-bit addressing and a 1,024 KiB editor partition. Both runs saved six changes and quit to the Finder. Both produced 499,083 bytes with just the five differences above.

| Startup files from System 7.1 on ETO 13 | Next map pointer | File reference | Open-file slot, counting from zero |
| --- | --- | --- | ---: |
| System and Finder from Disk Tools (7.1 SEED) | `$00E4AA78` | `$02F2` | 8 |
| System and Finder from the Install disks plus nine font files | `$00E4AA94` | `$0640` | 17 |
| System 7.1 installed with Apple's Easy Install | `$00E4612C` | `$06FC` | 19 |
| Original CD for comparison | `$00D79150` | `$189C` | 67 |

The third test used Apple's Installer and the five System 7.1 disks. Two more files were open before PSoundApp started. Network Extension occupied slot 16 and Users & Groups Data File took slot 17. After the six sound edits the game still opened 48 slots below the CD value. This save had eight differing bytes. Five were in the two map fields and three were in the saved Finder information at offsets `0x4F`, `0x5D` and `0x5F`. The two earlier saves remain closer.

On these systems the [file reference](https://leopard-adc.pepas.com/technotes/tn/tn1184.html) is a byte offset into a table with a two-byte header and 94 bytes per entry. Each font file took one slot before the Finder opened. The [1997 installer alias](file-formats.md#where-does-the-mac-installer-look-for-oregon-data) also carries `$189C`, with a different pointer, `$01FDECC8`. The slot alone cannot identify the editor.

Two additional tests measured addresses without saving. With the Install system and an empty Fonts folder, the game opened in slot 8 and the pointer was `$00E4AA84`. Switching system files accounted for 12 bytes of the shift. The fonts accounted for the remaining 16 bytes.

On the Disk Tools system, doubling the editor partition to 2,048 KiB moved its map to `$00D4AA78`, exactly 1 MiB lower. Neither address has the same remainder as the CD pointer when divided by 1,024. Changing the partition in whole KiB cannot close that gap while the map stays at the same position within the partition.

**Can a setting outside the editor change the result?** In System 7.1 we held Option while clicking Options in the Monitors control panel. On the [IIci with built-in video](https://savagetaylor.com/til/TA44891.html), changing the maximum from 256 to 16 colors releases 160 KiB after restart. We used the Install system with nine fonts, gave PSoundApp 2,048 KiB in Finder and saved the six edits to a fresh copy of the 1997 CD draft. The pointer became `$00D72A48`. The file reference stayed at `$0640`.

The 499,083-byte fork differed in **four bytes** at `0x7801D` through `0x78020`. Two belong to the pointer and two to the file reference. All 423 resources matched. Repeating the edit without tracing the resource maps produced the same fork.

**How did the last five bytes match?** We calibrated the [optional IIci setup](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/README.md#save-the-cd-on-a-macintosh-iici) against the 1997 disc. We reproduced the file number first because changing the open documents can also affect the address.

1. **File number.** We launched PSoundApp first and then opened MPW Shell. MPW opened 46 project documents read-only during startup. Opening the sound source from the Build menu after startup filled the slot just released by the startup script. This left slots 0 through 66 occupied. System 7.1 assigned the game slot 67, giving the file reference `2 + 94 × 67 = 6,300` (`$189C`). The pointer was now `$00D72A44`. Only two bytes differed.
2. **Memory address.** The editor's map needed to move up 26,380 bytes to reach `$00D79150`. We reduced its preferred memory from 2,097,152 to 2,070,772 bytes. Finder accepts whole KiB, so we used Apple's Rez to give a private copy of the editor two [System 7.1 memory preferences](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/Preferences.r). The [Macintosh Toolbox guide](https://vintageapple.org/inside_r/pdf/Macintosh_TB_Essentials_1992.pdf#page=162) describes these `SIZE` resources. All 77 original editor resources retained their IDs, names, attributes and contents. The preferred size is a measured setting specific to this desktop.

We then built each CD from source with that disc's own sounds and Finder information. Finder assigned the 1995 icon a position of `(0, 128)` when it displayed the game on the startup volume. The 1999 icon appeared where the controller expected PSoundApp. Keeping the game in an Applications folder and opening it through PSoundApp's file dialog preserved each CD's original coordinates, including `(-1, -1)` in 1995.

The [controller](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/editor.lua) uses the emulated keyboard and mouse to select **Edit → Clear** six times and quit PSoundApp. It reads the mouse position and current application name. The guest operating system writes the file reference and address. Neither the controller nor the transfer utility writes those fields.

All four resource forks matched their respective originals byte for byte, including the complete header, all 423 resources and the resource map. Each data fork was empty. The four discs share the two map values, so this demonstrates reproducibility across the four icon layouts. It cannot identify MECC's hardware, memory allocation or open documents.

#### Running Rez in MPW Shell on a Macintosh SE

Can the same source leave different bytes in the header? We tested this with the [diskette and demo recipes](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/package.sh). We compiled and linked the game afresh, then transferred the Rez sources, the newly built list control and Apple's tools to a fresh disk. We booted System 7.0.1 with Finder 7.0 in MAME. Neither original application was on the disk. The first set of tests gave Rez an output file with the prepared catalog information and **both forks empty**.

We used MPW Shell 3.2.3 and Rez 3.2 from the *MPW for 68000* folder on ETO 13. The copy of Rez 3.2.1 we tried required a 68020 or later. The first command that wrote the application used `Rez -a`. We watched the disk cache without changing it. In every row, all 162 unused bytes matched the indicated sector of the file that previously occupied the same buffer. Sector numbers start at zero.

| Edition and order of work | Earlier file and sector | Bytes differing from the original game |
| --- | --- | ---: |
| Demo 1.3, create the application file before compiling the dialogs | MPW Shell, 365 | 324 |
| Demo 1.3, compile the demo dialogs first | `AboutItems`, 1 | 325 |
| Demo 1.3, compile both sets of dialogs first | `RetailItems`, 3 | 322 |
| Demo 1.3, switch to Finder and back after compiling the demo dialogs | Rez, 40 | 327 |
| Diskette 1.2, compile the dialogs first | `AboutItems`, 2 | 383 |
| Diskette 1.2, same order with a final SetVersion update | `AboutItems`, 2 | 290 |

`AboutItems` and `RetailItems` hold the newly compiled dialog resources. The demo replaces the retail versions of several dialogs. When we built both sets first, the buffer came from the second file. Both files have identical bytes in the two ranges of sector 3, so identifying the last writer required the trace. Finder sector 368 reached the cache during every run but never supplied the application header.

All six outputs had empty data forks and 482,262-byte resource forks. All 415 resources matched in content, position, name and attributes. No saved handle matched its original address in full. The 68000 edition of SetVersion, labeled 3.46, reduced the number of extra handles on 1.2 from 41 to nine. Separate clean boots reproduced the entire output for the two runs with 322 and 325 differences and the one with 290. The [Plus build](#using-the-original-volume-catalog) also has 322 differences, but only 320 are at the same positions.

We also switched to Finder between compiling the dialogs and running Rez on the diskette 1.2 application. After selecting the folder contents and opening Get Info on the volume, we returned to MPW and continued the build. In three runs the File Manager reused the buffer from Finder sector 368 for block 2 of the application's resource fork, counting from zero. Rez overwrote it. The header in block 0 inherited bytes from Finder sector 349. In a fresh build the volume metadata used the buffer from sector 368 immediately before the header write. The application still had 286 differing bytes, all outside the resources.

#### How did Finder's bytes reach both applications?

The [System 7 build](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/README.md#package-diskette-12-and-demo-13) reproduced all 162 unused bytes of both release headers. Apple's File Manager supplied those bytes when it assigned a previously used disk buffer to the new application. The Mac wrote its 16-byte resource header and 78-byte file record into that buffer. The two ranges left alone, offsets 16–47 and 126–255, still match sector 368 of Finder. The build never reads those ranges from either original game.

In MPW Shell we compiled the dialog items and created an empty application in the volume root. We switched to Finder, opened **Get Info** on the volume and left that window open while continuing the build. On diskette 1.2 we selected the MPW folder contents before selecting the volume. A resource script ran the two Rez passes, then the calling script ran SetVersion. In the demo we selected the volume directly and kept the Rez commands together in one script.

We traced the first application write in separate boots. For diskette 1.2, slot 37 held Finder sector 368. With the two scripts, the disk read for the resource script came just before block allocation. The first block of the application then received slot 37. With a single script, the first block received Finder sector 349 instead. In the demo the first block received slot 31, again directly from Finder sector 368. This explains how these bytes can reach the right place through normal file operations. We have no record of which commands MECC used.

The [build controller](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/shell.lua) uses the keyboard and mouse in the guest. It does not observe the cache. We repeated the builds without the trace and compared both forks after shutdown. All 415 resources in each application agree in content, attributes, name and position. Both data forks are empty. The table counts differences across each complete 482,262-byte resource fork.

| Edition | Plus with release steps | SE with MPW Shell | File record bytes that still differ |
| --- | ---: | ---: | --- |
| Diskette 1.2 | 284 | 128 | Four bytes of the earlier icon position |
| Demo 1.3 | 322 | 167 | One byte after the filename |

The demo gains 156 matching bytes in the unused area and loses one at offset 61. System 7 leaves the root folder number, 2, where the demo has a space. The diskette gains 156 with no loss in the file record. Its first remaining difference is at offset 77, in the saved icon position.

In the demo, the same 40 resources have saved handles, but all four bytes of every address differ. The diskette build has handles for all 31 resources that have them in the original, plus nine more. The extras are seven window and dialog resources, `CODE` 1 and `vers` 1. None of the 31 shared handles matches its original address. The [evidence from other applications](#what-changed-in-the-later-diskettes-and-demo) suggests different final editing steps.

Of the 128 differences on diskette 1.2, 92 are in the 31 shared handles and 27 are in the nine extra handles. The link to the next resource map and the file reference account for five more. The four bytes in the header are two copies of the same icon position. These groups account for every difference in the fork.

Two independent compiles per edition, including one through the top-level makefile, produced identical results. REA reported the following SHA-256 values for the **rebuilt** forks. The whole-file verifier still rejects both.

| Build | Resource fork SHA-256 |
| --- | --- |
| Diskette 1.2 | `1d1c23ec5daecbc27774286ecda75b498a8ac8518e1c48227aa7cbd931f77cbb` |
| Demo 1.3, SE only | `24e106f7f2e76291f9843fd5065c99446c88a7c7a981dfeae7db25bbc8a45906` |

#### How did the demo get its complete header?

The 1995 CD gives a clue about the last save. Of 65 applications and documents with suitable even-length names, 64 have a byte after the name that agrees with the older File Manager's [catalog lookup](#why-is-the-byte-after-the-diskette-filename-different). The demo has a space there. On System 7 the release build saves the root folder number at that position.

We tried copying the completed demo with MPW's `Duplicate` under System 6. The byte became a space, and both unused header ranges survived. But the copy cleared the Finder initialization flag at offsets 74 and 90. Calling `SetFile` alone left the two saved flag bytes unchanged. The copy had 168 differences.

Next we built a demo with a blank registration under System 7. We copied it and supplied the original Finder information before installing the protected registration with Rez under System 6. This time all 256 header bytes agreed. We repeated the test with both the dialog update and registration left for System 6. Starting instead with [our own build of diskette 1.2](#could-the-13-demo-have-started-as-a-copy-of-diskette-12) produced exactly the same result as this second test.

| Final operation | Header differences | Map differences | Total |
| --- | ---: | ---: | ---: |
| Complete the application on System 7 | 1 | 166 | 167 |
| Copy the completed application on System 6 | 2 | 166 | 168 |
| Install the registration on System 6 | 0 | 166 | 166 |
| Replace the dialogs and install the registration on System 6 | 0 | 165 | 165 |
| Install the SE's compiled registration on the Plus | 0 | 166 | 166 |

The 165-byte result shares just the final byte of one address. The handle for `STR#` 3009 is `$000860B0` in that build and `$011921B0` on the CD. No complete address agrees. The [two-machine option](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/se/README.md#finish-the-demo-registration-on-a-plus) requires one full boot. It uses the demonstrated header recovery and leaves the last registration step separate, consistent with the [comparison of 19 demos](#did-the-demo-register-itself).

With both `MPW_SHELL` and `MPW_PLUS`, the SE builds the application and compiles `MECC` 4 as a separate resource file. The final Rez pass includes it on the simulated Plus. The File Manager writes the new catalog record when Rez closes the application. No game header bytes enter the build. We do not know which program or Mac MECC used for the final save.

Two clean builds produced identical forks. REA measured SHA-256 `c7ac97b3ba6c492b66a5298ad136b2e92c7a4837324e1879f9b9e76564ec6dc2` on the makefile output. The first difference is at offset `0x73EEF`, 16 bytes into the map. All 415 resources agree in content, attributes, name and position. All 40 handles belong to the right resources. Each differs in all four bytes. The map link and file reference account for the other six bytes.

#### Creating the file inside MPW

We next started without a destination file. MPW Shell created it with `Echo -n` redirected to the application name. Its `SetFile` command supplied the type, creator, Finder flags, icon location and creation date from the prepared inputs. These commands ran **before** Rez wrote any resources. We used the same Apple tools and the same source files on System 6.0.8 with Finder 6.1.8 and on System 7.0.1 with Finder 7.0.

| Edition and destination | System | Byte after filename, decimal | File record differences | Total differing bytes |
| --- | --- | ---: | ---: | ---: |
| Diskette 1.2, root | 7.0.1 | 2 | 4 | 289 |
| Diskette 1.2, MPW folder | 7.0.1 | 17 | 5 | 290 |
| Diskette 1.2, Source folder | 7.0.1 | 18 | 5 | 290 |
| Diskette 1.2, root | 6.0.8 | 32 | 5 | 285 |
| Demo 1.3, Source folder | 7.0.1 | 18 | 1 | 322 |
| Demo 1.3, Source folder | 6.0.8 | 32 | 0 | 321 |

The diskette builds all used SetVersion. Changing the output folder on System 7 changed **only byte 61** across all 482,262 bytes. The three values are the folder numbers, as predicted by the [catalog calculation](#why-is-the-byte-after-the-diskette-filename-different). The diskette was distributed in the root. Its four remaining file record differences there describe the [older icon position](#can-finder-recover-the-diskette-icon-position).

System 6 supplied a space after the filename and left all 162 unused bytes zero. Both orders of compiling the demo dialogs gave 321 differences. The one-byte gain over the Plus build comes from the low byte of the saved address for `STR#` 3014. The SE wrote `$00085BBC` and the original contains `$011921BC`. The full addresses disagree. We kept the regular build unchanged.

We repeated the System 6 demo and the System 7 diskette build in the root from fresh compiles. Apple Link produced 22 code resources and three controls in each case. The Rez inputs matched the first runs. After booting fresh disks and running MPW Shell, both complete application files matched their respective first runs byte for byte.

A separate copy test changed just three bytes. We took a demo compiled on System 7 and used MPW's `Duplicate` on System 6. We also tested the opposite direction with a demo compiled on System 6. The command changed byte 61 to the value for the destination system and cleared Finder's initialization flag at offsets 74 and 90. In both directions all 162 unused bytes and the entire resource map survived. The unused bytes and the filename padding can therefore reflect different stages in the file's history.

For comparison, the 1995 CD has 65 resource forks with an even filename length from 6 to 30, a saved filename matching the catalog and a matching file type. In 64, including the demo, the byte after the name matches the sixth character from the end. The exception is `README.TXT`. All 33 names of at least 14 characters agree with that rule. For 31 of those, the System 7 calculation would give a different character regardless of the folder number. This suggests a common step in preparing the CD. A saved catalog record can survive a copy, so the pattern cannot date the original compilation.

#### Could the 1.3 demo have started as a copy of diskette 1.2?

**Yes.** All 22 code resources are identical. Of 415 resources, only six change in content. The three dialog item lists (`DITL` 2001, 2006 and 2101) and `ORGN` 0 each change one digit from 2 to 3. The version record (`vers` 1) changes the revision number and two labels. The sixth is the registration (`MECC` 4).

We started with the 1.2 application we had built from source and packaged on the SE. We checked the entire file after transferring it to the second disk. MPW Shell duplicated that build and used `SetFile` to give the working copy the demo's catalog information before any resource updates. The only additional inputs were the dialog source, its captions, the demo replacements and the registration. All program code came from our build.

The [demo recipe](https://github.com/emoluvjd2/oregontrail-win32-decomp/blob/27b76ddb2b011a6572d0499b6ddc8f7f42d27af7/tools/period/mac/plus/package.sh) replaces three dialog templates (`DLOG`) and their three extensions (`DLGX`) even though their contents are unchanged. It writes the registration last. We tested whether each group was necessary on System 6. All four results matched the contents, names and attributes of every resource.

| Replacements | Resources at wrong offsets | Directory entries out of order | Differing bytes in data area | Total differing bytes |
| --- | ---: | ---: | ---: | ---: |
| Six changed resources only | 12 | 6 | 959 | 1,319 |
| Six changes plus templates | 9 | 3 | 912 | 1,260 |
| Six changes plus extensions | 12 | 3 | 787 | 1,134 |
| Six changes plus both groups | 0 | 0 | 0 | 325 |

Replacing both groups reproduced **all 190 changes in resource position** from retail to demo and the entire directory order. System 6 left 325 differing bytes and System 7 left 327. Both retained all 162 unused header bytes from the rebuilt diskette. A second run on each system reproduced the first exactly. This explains how two releases can share those bytes even after such a large rearrangement. It does not establish which tool MECC used. The regular demo build still requires only the demo as input.

### What the Mac headers tell us about the source

The four copies of the separate `Graphics 2` file preserve the same C text in two ranges of the reserved header, bytes 16–47 and 126–255. A file record occupies the gap. The setup calls and the loop over four portraits identify the [sign-up dialog](../src/otmac/helpers.c). On the CD the call sequence begins at offset `07F8` in CODE 20. The diskette versions use CODE 19 at `0792` in 1.0 and `0874` in 1.2 and the demo.

- `SetDPItem` is visible in full. Its first argument, `ph`, is the panel handle. The loop uses `i` and `j`.
- The callback name `RadioUPanel` starts at the edge of a surviving range. An earlier prefix could have been lost.
- `NAME_OINFO` packs dialog style `0x010D` and resource ID 9022 into one argument. Item 8 selects the control that receives it. The [1.0](../src/otmac10/startup.c) and [1.2 and demo](../src/otmac12/startup.c) sources use the same distinction.

The text may come from an earlier revision. It shows the start of a conditional but leaves its extent unknown. The `Oregon Color` catalog fragment also preserves `supply.c` and `sysincl.c` in the same folder. It gives no reliable mapping to current compilation units. No fragment is used as build input.

### Historical Mac comparison

See the [direct link results](../tools/period/README.md#compare-the-results) for current measurements. The following counts refer to the historical reconstruction, including its custom layout step. The [other editions](recovery/mac-diskette.md) have separate targets. The two 482,262-byte files use identical game code but have different complete-file hashes.

The [Mac coverage table](recovery/mac-build.md#verified-coverage) accounts for
172,044 bytes of game routines and 191,944 bytes of program resources in
total. The latter includes the routines, lookup tables, runtime, controls
and other support data. The full fork also contains 395 resources from the
disc. These count toward the file comparison and are excluded from the
program total.

## CD hashes

These SHA-256 values identify the exact files used by the reference build.
If the hash of an original file differs, check the release and the way the
file was copied. For the Mac, hash the raw resource fork.

| Original | SHA-256 |
| --- | --- |
| Oregon32.exe | `c81585430a7918f64e4f1af13177c4b533a42179b508c43bb2ab5bcced24c35f` |
| OREGON32.DLL | `44982bcff6a5339e99e43ac07d4f41c144f1ab634deb8eba55f59afc0f06000d` |
| OREGON.EXE | `23adb17ea40a7590593b188d789ddc54d4af9dead4546b310b92bf9edc81a724` |
| OREGONSP.DLL | `54de3d5145545683510b84cc42396ec7ac675724536cbfc601458c58bfa6143b` |
| Mac application resource fork | `833c67b5b21dad4fa7a466958e3b4067f7ec7402e0ba683dca871a1a7594a72c` |

Use the [Windows file check](../tools/period/README.md#compare-the-results) to compare all four files. It reports the first differing byte, the length change and the total differing bytes. Only four identical files yield a successful exit status.

## Borland debug records

**Historical reconstruction only.** The [direct Windows 3.1 build](#windows-31) now produces the entire EXE without the conversion described here. The separate `reconstruct TARGET=win16 COMPILER=bc31ide` workflow reads the older split sources from Git revision `3804a4e`. Its 1,099 extra debug bytes were measured before converting declarations. The historical conversion and its outputs are excluded from all period results.

Several differences contributed to those bytes. The older source declares
shared storage through static members, so Borland emits extra class and
member declarations. The IDE also chooses different types and ordering for
some declarations, including an implicit selector helper.

The [pre-link step](../tools/otmatch/win16/link_bc31_declarations.py) works
on private copies of the objects. It checks the shared members against
their imported types, removes the extra class declarations, assigns the two
selector types, and rebuilds declaration ordering and indices. TLINK and
RLINK then produce the entire **4,624,766-byte** file in the `abi` folder.

The [audit](../tools/otmatch/win16/check_bc31_declarations.py) compares the
objects and link inputs with the original IDE run. It checks that the
conversion changed only declaration records. The full match uses the
rebuilt symbols. The optional `PRESERVE_SYMBOLS=1` archival copy uses
original symbols and is excluded from these results.

## Source evidence

Windows 3.1 debug records preserve many names and source locations.
The `OREGON.RC` text embedded in the Windows 95 executable preserves
resource names. Identical output can still come from different names,
compiler options and source expressions. The [source review](recovery/source-hygiene.md)
explains how to read the reconstructed code. The [layout audit](recovery/win95-layout-checks.md)
documents the removal of all 131 Win95 size and offset checks.

Both Windows ports use inline assembly for
[three sprite loops](recovery/win95-sprite-loops-2026-12-14.md). C++ handles
clipping and setup. In the Mac CD application, MPW C supplies 697 game
routines and six pixel tables. The [12 assembly procedures](recovery/mac-assembly-review.md)
occupy 7,418 bytes, including the [four Animator transfers](recovery/mac-animator-transfers.md).
The C alternatives remain available for behavior tests.

## Local audits

The source checks run without the CD or vendor compilers. From the
repository root, run the first two commands to check local includes and
the use of `extern`, `register` and `reinterpret_cast` in the project.
The audit lists the recovered Win16 and DOS `extern` declarations
separately and flags other uses.
The optional comment inventory needs two extra Python packages.

```powershell
python -B tools/otmatch/check_source_trees.py
python -B tools/otmatch/check_readability.py
python -m pip install tree-sitter tree-sitter-cpp
python -B tools/otmatch/check_comments.py --all
```

The default comment inventory covers Windows. The `--all` option adds
Mac and DOS C and reports each platform separately. For the three reference
builds, all functions of at least 100 lines contain an internal comment.
That covers 65 Windows 95 functions, 56 Windows 3.1 functions and
29 Mac CD functions. Both additional Mac trees have 24 functions each
at that length, all with internal explanations. The [source review](recovery/source-hygiene.md#how-much-of-the-code-has-an-explanation)
also lists the 50-line counts. These counts measure the presence of comments.
Assessing their clarity still takes a reader.

## How the Mac files are assembled

The [asset reader](../tools/period/mac/resources.awk) keeps the original groups of pictures, controls and text together. It skips the program resources. [Rez](../tools/period/mac/package.sh) combines these groups with the newly built code. All resource names and flags agree. The comparison also counts any differences in the resource map, reserved header bytes and file length.

The standard CD build uses Link’s `-ra` and `-code0` options to restore segment IDs and preload and lock settings. With a settings file, Link begins with the diskette settings and Rez makes the segments resident. The [application data](../src/otmac/application_data.c) is grouped by subsystem. Several modules include the [same tentative definitions](../src/otmac/game_state.h). [Link’s `-f` option](recovery/source-hygiene.md#mpw-c-for-macintosh) combines them into one copy of each variable. The [link order](../tools/period/mac/build.sh) places C and assembly routines together in `Main`, `Animator` and `Model`. The assembler includes six lookup tables from the [C definitions](../src/otmac/pixel_tables.c) at their points of use. All 603 global offsets, the 3,360-byte `%A5Init` initializer, all 23 segment headers and all 428 jump-table entries match.

In the standard build the CD’s map and Rez’s map agree on each resource’s location, name and flags. They list `PICT` in different positions and store the program names in different orders. The [remaining differences](#macintosh) include a copy of the header in the standard map, file recovery information and saved system state. Diskette 1.0 uses `-rn` to omit resource names from linked segments and controls. The other two diskette targets retain the names.

On diskette MPW C 3.1 emits zero-filled definitions for shared storage. The [link command](../tools/period/disk/build.sh) still uses Apple Link’s `-d` option, which chooses the first definition. The modules with the initial values come first. The [journal](../src/otmac12/message.c) uses its substitution strings where it assembles messages. The early game has a separate [animation data file](../src/otmac10/animation_data.c). Four C lookup tables accompany the routines that read them in the Main segment. The linker reproduces all 428 jump entries in 1.0 and all 423 entries in each later version.

The [Mac comparator](../tools/otmatch/check_mac_comparison.py) helps explain a difference. The comparator counts every changed byte. It also pairs saved memory addresses (handles) by resource type and ID. When most handles move by the same amount, it shows the groups and names the exceptions. A positive number means the rebuilt address is higher. The [1.0 diskette results](#the-full-se-installation) show how this helps distinguish a different starting address from a change in the order of allocations.
