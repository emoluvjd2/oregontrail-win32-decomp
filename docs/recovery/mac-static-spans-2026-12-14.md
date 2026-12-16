# Macintosh CD entry points and static spans

The [68000 checker](../../tools/otmatch/check_mac_scopes.py) reads the [application resource fork](mac-build.md) directly. From the repository root, with Python Capstone available (tested with 5.0.7), run

```powershell
python -B tools\otmatch\check_mac_scopes.py --self-test
```

Use `--fork` for a preserved raw fork and `--output` for a new JSON inventory. Offsets are decimal in JSON and hexadecimal below. Each span starts at `start` and excludes `end`, relative to its own resource. `stub` is the callable A5 displacement. `direct_calls` lists incoming call sites in that same resource.

## What the disc establishes

`CODE 0` contains 428 distinct loader targets. Each eight-byte entry identifies the segment and its offset past the four-byte segment header. Each of the 23 segment headers independently specifies the first slot and count. All 2,088 reached A5-relative calls resolve to those stubs.

Function lengths require additional evidence. For example, `Model` has consecutive loader targets at `2f20` and `2fce`. The temperature routine returns at `2f88`. A local call from `3936` targets `2f8a`, the start of a separate routine in that interval. The calendar comparison uses another local target at `24ae`, reached from `2182`.

| Resources | Entry evidence | Bounded spans | Span bytes | Inline table bytes included |
| --- | --- | ---: | ---: | ---: |
| `CODE 1–23` | 428 loader targets and 378 additional local call targets | 757 | 177,726 | 3,094 |
| `CDEF 8, 10, 14` | 3 control entries and 24 additional local call targets | 6 | 3,530 | 22 |

The checker follows reachable branches, including 49 guarded indexed jumps and five computed jumps in Animator. It treats calls and Toolbox traps as returning. A bounded span requires continuous coverage, no shared branches, a path to a recognized return from every reached instruction, and an adjoining entry, symbol or resource end. Thirty-eight in-memory tests change loader or call targets, symbols, initializer data, switches and the special cases below independently of the fork digest.

### Pixel transfers and embedded tables

[The pixel checks](../../tools/otmatch/mac_pixel_flow.py) account for eight spans
totalling 9,098 bytes. Two are in Main and six are in Animator. The checks
trace the addresses of all six [compiled tables](mac-code-link.md#pixel-lookup-tables)
back to their users. Table bytes include 1,022 bytes of ordinary switches,
2,064 bytes of compiled pixel tables and eight bytes of mode offsets.
The last eight come from four label differences in [TransferBits](../../src/otmac/transfer.a).

In Main, UnpackFields ends at `1626` and its tables extend to `16be`.
ExpandPaletteIndices ends at `17ac`, followed by eight masks up to `17b4`.
The checker generates both sets from the field widths. It records each
table's bounds and the instructions that address it.

In Animator the five jumps reach 966 distinct targets. The two row
tables select 459 positions each. TransferBits selects four modes.
Each background routine has 21 targets in the repeated stores and
one at the row countdown when the group count wraps to zero. The first
operation in each indexed row has no table entry. The checker accounts
for those ten bytes as `unused_prefix` and excludes them from the reached
instruction counts. FillBackground at `3764` is a second entry into the
same frame as ClearBackground. The checker records it under
`alternate_entries` and makes no assumption about a game caller.
The [68000 comparison](mac-animator-c.md) exercises all five jumps.

### Other boundary evidence

MPW C reproduces fourteen unreachable bytes in six functions. After the six-way jump tables in Attract and Display, the compiler emits a branch that no case can reach. Attract `011c` branches to `02aa`. Display `2ffc` branches to `301c` in UserItem. In Main3's LandmarkCaption and Raft's RaftDialog, a return of zero skips the assignment of one at `1854` and `01b2` respectively. In Main2, NoticeAction returns one and skips a second return of one at `0c54`. In Main, NewGameHandle at `12d4` returns the result of NewHandle and skips a second return of zero at `1396`. The checker verifies the surrounding branches and each skipped instruction.

The two Raft procedures starting at `0780` and `0f08` read ten-byte SANE extended constants through PC-relative addresses. The checker follows each address and requires two long copies followed by a word copy. These reads cover the six constants at `0c72–0cae` and the one at `10a0–10aa` exactly. SetupTrade in Main2 takes the address of a single extended 100.0 at `4418` and passes it to the SANE divide operation. The checker follows the PC-relative operand at `4282` and checks the operation and all ten bytes of the constant. The inventory records the fourteen unreachable bytes and 80 literal bytes separately from the reached instructions. It leaves other gaps unresolved.

These counts give a provisional inventory. The total number of functions remains unknown. Static boundaries earn no byte-match credit. The checker leaves 49 `CODE` and 21 `CDEF` entries open. All 49 open `CODE` entries lie in the linked library portion of Main starting at `42c6`. Of those, 33 involve indirect jumps, 13 have shared branches and three have no adjoining boundary. The 33 indirect calls, address-taken callbacks and unreachable code may hide additional entries. The [six-byte `LDEF 1` trampoline](mac-build.md#building-the-list-definition) builds separately and is outside the static CODE inventory.

## Names and toolchain

The checker pairs 27 post-return name records with bounded spans. Six belong to the controls, including `PAGECDEF`, `ICONPUSHBUTTON`, `INDEXCDEF` and `Pt2Next`. The other two are separate, byte-identical copies of `GetColor`. The 16 names in `Main` and five in `%A5Init` identify runtime and file helpers. No corresponding name records were found for the game routines in `CODE 2–22`.

The first loader stub enters `Main` at `42c6`. It calls `_RTInit` at `44a2`, the application entry at `17b4`, and `exit` at `469a`. The runtime also contains `__CplusInit` and `dtors__Fv`. In `%A5Init`, `_DATAINIT` addresses the header at `01b2`. The final eight bytes repeat that offset followed by `mpwd`. The reference at `4304` in Apple's `%__MAIN` object names the target at `17b4` as `main`.

### MPW runtime identification

The [static comparison](../../tools/otmatch/check_mac_mpw.py) checks twelve consecutive modules in Main at `42c6–484b` and five in %A5Init at `0004–01af` against MPW 3.2.3 Runtime.o. The 1,414 and 428 bytes include labels, literals and one zero byte left unspecified by the object at `005b` in %A5Init. The checker compares the fixed bytes and resolves all 83 references. In particular it checks that the relative call to `_DataInit` changed to a call through the A5 jump table. It also checks three Interface.o helpers and two copies of a 42-byte literal in the initialized A5 data.

The tested MPW 3.2.0 arithmetic helpers ULMULTS, LDIVTS and ULMODTS have lengths 40, 16 and 88 bytes. The CD and 3.2.3 use 38, 36 and 120. In 3.3 the constructor and destructor helpers occupy 268 and 178 bytes. The CD and 3.2.3 use 226 and 136. This identifies a compatible runtime. The compiler and language of individual game modules remain open questions.

To reproduce, extract the data forks of these four libraries from the [December 1993 E.T.O. 13 image](https://archive.org/details/compiler-e.t.o.-mpw-tools-bundle-1993-mac-68k). Under E.T.O. / Tools - Objects / MPW, choose the branch below, then MPW / Libraries / Libraries. Save the forks under the comparison names outside source control. No archived program needs to run.

| Branch | Library | Comparison name |
|---|---|---|
| MPW for 68000 | Runtime.o | Runtime320.o |
| MPW 3.2.3 with a trailing bullet | Runtime.o | Runtime323.o |
| MPW 3.2.3 with a trailing bullet | Interface.o | Interface323.o |
| Latest MPW | Runtime.o | Runtime330.o |

Run `python -B tools/otmatch/check_mac_mpw.py a/mpw/objects --self-test` with the directory containing the four files. The checker verifies the file hashes, then rejects seven deliberately damaged copies of the application data in memory.

### Identifying Toolbox helpers

The optional [SDK comparison](../../tools/otmatch/check_mac_interface.py) reads the 845 members of the 68K INTERFAC.LIB on the Microsoft Visual C++ 4.0b Macintosh cross-development CD as data. Pass the original library path as its argument. For each relocation-free Main section with a public at offset zero, the checker requires that the bytes occur once within CODE 1 and that both ends coincide with known entries.

Nineteen matches have unique public names and agree with the independent span boundaries, covering 814 bytes. Examples include EQUALSTRING at `486e`, FSCLOSE at `491a` and GETINDSTRING at `5232`. Another 25 names remain tentative. PBHOPEN and OPENSLOT are indistinguishable at `4b30`. NBPSETENTITY spans multiple entries. These library matches help identify callees. They do not establish which compiler built the application.

## Macintosh Model routines

The [C++ implementation](../../src/otmac/model.cpp) and [host interface](../../src/otmac/model.h) follow the CODE 17 routines checked by the [emulator comparison](../../tools/otmatch/check_mac_model.py). All offsets below are hexadecimal.

The resource name Model and the locations of the routines come from the Mac CD. The descriptive C++ names, types and signatures are inferences. The routines access global state through A5. The host passes the fields, data and services explicitly. Neither a Mac class layout nor these function names survive in the known debug records.

### Calendar

`NextDay` at `24ae` occupies 134 bytes. It advances the day and compares it with the twelve month lengths at A5 minus 1c9e. The table in CODE 23 starts at `0b34`. February stays at 28. On overflow to day 29 the code calls the remainder helper at Main `476e` and keeps the day when the year is divisible by four. The game therefore accepts February 29 even in 1900. Other overflows advance to the first day of the next month and wrap December into the new year.

The host and emulator agree on 2,604 transitions across years 0, 1847, 1848, 1849, 1850, 1900 and 65535, all twelve months and days 1 through 31. This includes invalid dates and year wrap. The checker verifies that only the date changes. The shared Windows [calendar](../../src/otwin32/trail/calendar_day.inl) uses a zero-based month and changes the February entry at year rollover.

### Temperature

CODE 17 offset 2f20 has a 106-byte span. It takes no explicit stack arguments. A5 minus 2aca points to the game state. The routine reads a signed byte at game offset 238, adds one, divides by three and stores the zone at 22c. Model initializes that position byte to minus one at 0d08 and increments it along the trail, for example at 1330. The interpretation as a landmark index also agrees with the selection of four-byte entries at 1754 through 1764.

The helper indexes the signed byte table at A5 minus 1d76 using twelve times the new zone plus the month at offset 2 minus one. The 72 monthly values occur at CODE 23 offset 0a5c. It requests a draw with bound 41 through A5 plus 00a2 (Main 0696), adds the result and divides the sum by 20 through A5 plus 0292 (Main 474a). The callers at Model 02da, 0cd0 and 263a and CODE 20 offset 0dba store the low result byte at game offset 22e. The temperature helper itself writes the zone, leaving the temperature assignment to its caller. The neighboring precipitation routine at 2d5c recalculates the same zone.

The [Win16](../../src/otwin16/usergame.cpp) and [Win95](../../src/otwin32/trail/usergame.cpp) implementations of `CUserGame::UpdateWeather` get a zone from the landmark, use a zero-based month and call random(40). Mac uses one-based months and allows a draw of 40. Model at 265c tests the divided temperature against 1. The Windows snow test compares the undivided sum. The Mac and Windows weather tables agree after type and byte order conversion.

### Precipitation

`RollPrecipitation` at `2d5c` spans 96 bytes. The routine recalculates the zone, draws a number below 1,000 and compares it with a signed 16-bit threshold at A5 minus 1d2e. The 72 thresholds at CODE 23 offset `0aa4` range from 9 to 192. A draw equal to the threshold fails. The caller tests only the low byte of D0 at `264a`. A failed draw of 999 can leave the full register at `0x300`. The checker compares the entire low byte, the zone, the random bound and the remainder of the game record for all 216,000 combinations of 18 positions, twelve months and 1,000 draws.

### When fresh snow can appear

The day-advance routine at Model 214c calls the calendar at 2182 and the daily simulation at 219a. Weather occupies 25b0 through 2795 within the larger routine starting at 2534. The host name UpdateWeather follows the Windows method. This block is not an additional stand-alone Mac function.

Model compares the divided temperature against 1. For the CD's nonnegative data, a sum of at most 39 qualifies for ordinary or heavy snow. The Windows test compares the undivided sum against 1, while the lowest table value is 10. A different maximum draw alone cannot explain the difference. The Mac table data in CODE 23 agrees with the Windows resource after decoding the types.

March is the first departure option in DITL 9080, the departure dialog. The zone-zero March entry supplies temperature 33 and precipitation threshold 78. The following controlled cases start with clear weather, landmark minus one, and the calendar at March 1, 1848. The daily routine advances to March 2. Each row gives the five draw results in order. A dry day skips the last draw.

| Change (2) | Sky (3) | Temperature (41) | Precipitation (1,000) | Intensity (10) | Outcome | Added amount |
| ---: | ---: | ---: | ---: | ---: | --- | ---: |
| 1 | 0 | 6 | 77 | 3 | Snowy, 5 | 160 snow |
| 1 | 0 | 6 | 77 | 2 | Very snowy, 6 | 640 snow |
| 1 | 0 | 7 | 77 | 3 | Rainy, 3 | 20 rain |
| 1 | 0 | 7 | 77 | 2 | Very rainy, 4 | 80 rain |
| 1 | 0 | 6 | 78 | — | Sunny, 0 | 0 |

For ordinary conditions a zero on the first draw keeps yesterday's weather, temperature and daily additions. A new rain roll replaces only the rain addition. Snow replaces only the snow addition. A fresh dry roll clears both. One ordinary snowy day followed by an unchanged day takes the accumulated snow from 160 to 315. The second day retains 97 percent and adds another 160. When melting occurs, the Mac adds 50 to the accumulated rain and clears accumulated snow only below 500. Windows converts up to 500 snow into a tenth as much rain.

The [checker](../../tools/otmatch/check_mac_model.py) starts at the daily entry with a supplied wagon and two rest days. It compares 671 cases through the end of the weather calculation, including event overrides and the thresholds on both sides of the March example. Both snow intensities occurred in 35 of the 72 zone and month combinations. The test supplies random draws and synthetic game states. It establishes the code paths without predicting the frequency in play.

### Dated trail event

CODE 17 offset 2f8a has a separate 68-byte span. It reads the low byte of one stack argument. The function builds a local record from a big-endian year, month, day and event index. The sixth byte keeps the previous contents of that stack slot. The related routine at 2fce explicitly packs extra details there. The call through A5 plus 01ba to Main 2130 receives (0, 255, 0, record, 6, 1). The special handling of recipient 255 at Main 2374 supports the broadcast interpretation. The precise meanings of the routing field and final switch remain uncertain. The call sites ignore the return value.

At Message 14f4, simple events select string number index plus one from STR# 1501. The direct calls to Model 2f8a cover thirteen distinct indices. The event names in the host model follow this resource.

| Model call | Index | Meaning |
| --- | ---: | --- |
| 3936 | 0 | Heavy fog |
| 3972 | 1 | Hailstorm |
| 3b3c | 2 | Lost trail |
| 3b64 | 3 | Wrong trail |
| 3ea2 | 4 | Rough trail |
| 3ede | 5 | Impassable trail |
| No direct call found | 6 | Snowbound wagon train |
| 4256 | 7 | Blizzard |
| 42a0 | 8 | Severe storm |
| 4594 | 9 | No grass |
| 4600 | 10 | No water |
| 45d6 | 11 | Bad water |
| 41aa | 12 | Snowbound wagon |
| 420a | 13 | Dust storm |

Windows event IDs use a different numbering scheme. In the [Windows event table](../../src/otwin32/trail/trail_event_table.h), the blizzard event is 5 and the hail event is 20. Mac's blizzard caller at 4256 writes weather 0x88 at 4278. Model strips the high weather bit at 25c2. The resulting weather code 8 agrees with the Windows CBlizzard::DoEvent.

### Reproduction and limits

From the repository root, use a host C++11 compiler with Python Capstone 5.0.7 and Unicorn 2.1.4. The trial used MinGW GCC 16.2. Create the local output folder if necessary.

    New-Item -ItemType Directory -Force a | Out-Null
    g++ -std=c++11 -O2 -Wall -Wextra -Wconversion -Wsign-conversion -Werror -pedantic-errors src/otmac/model.cpp tools/otmatch/mac_model_host.cpp -o a/mac_model_host.exe
    python -B tools/otmatch/check_mac_model.py --host a/mac_model_host.exe

The checker pins the CD fork by SHA-256 and checks the scoped entries. It executes the original 68000 instructions of the recovered routines and their Main callees. CODE 0 supplies the A5 jump targets. The test supplies Random, TickCount and BlockMove in place of the Toolbox. Temperature tests use the 72 CD values and 8,856 combinations of landmark positions from minus one through 16, twelve months and 41 draws. This exercises each zone, validates the requested random bound, checks the zone write and observes the result. It does not establish that each synthetic date and location occurs in play. The host uses bounds-checked table access for out-of-range inputs. No comparison is claimed for invalid game state or the random generator distribution.

The event test runs from the caller's argument setup at each direct call site. It invokes the helper directly for index 6 as a separate synthetic case. The three dates include leap day in 1848. For each date the test places 0, 0x5a or 0xff in the previous stack contents and in the host adapter's initialized detail field. The host passes a reusable DatedEvent by reference so that the C++ helper overwrites just the date and event without reading uninitialized memory. This storage parameter exists only in the host model. It represents a local stack slot in the original.

All 126 calls agree on the five other arguments and all six payload bytes after big-endian serialization. The checker compares the queued payload with the host record. Separately it supplies the event field to Message 14ac and verifies the parameters passed to the string selector at Main 5232. This checks message selection, leaving network delivery and rendering outside the test. These results measure Mac behavior.

The [separate MPW C comparison](mac-mpw-2026-12-14.md) verifies 696 complete functions against 164,490 stored CD bytes. The object matches 85 functions directly. The other 611 match at CD addresses after resolving 1,054 local calls, 2,086 cross-segment calls, 272 callback addresses and 4,548 A5 data references. The helper object's 2,829 initialized data bytes are [counted separately](mac-runtime.md). The second MPW object adds ReducePixels at Display 4640, with 136 code bytes and one A5 reference. The [three assembled callbacks](mac-callbacks.md#building-the-entries) add 78 bytes. The nine [string and graphics procedures](mac-assembly-review.md) add 7,340 bytes. The full [application link](mac-build.md) has 709 game functions. Neither result changes the Windows counts.

## Macintosh river crossings

**A ford has no minimum depth check.** At 1.0 ft, the Mac accepts a ford and rejects floating the wagon. The [Windows calculation](../../src/otwin32/river/river_conditions.h) interprets the first two depth bases as whole feet and gives a minimum of 2.0 ft there.

### Dimensions and choices

The [host model](../../src/otmac/river.cpp) uses inferred names. STR# 3002 places Independence first, then lists the landmarks. In CODE 17, Model 2c9c selects the four river indices at game offset 238 and calls 2dbc at 2cbe. For accumulated rain R at offset 230, this stores two unsigned bytes, depth in half-feet at 22a and width in tens of feet at 22b. The formulas are base depth plus R / 25 and (base width + 3R / 20) / 10, with integer division. CODE 19, River 0048–00dc, formats the depth in half-foot steps. DITL 8070 appends a literal zero to the width.

| Landmark | Index | Depth base | Width base in feet | Minimum depth | Paid service |
| --- | ---: | ---: | ---: | ---: | --- |
| Kansas River | 0 | 2 | 600 | 1.0 ft | Ferry |
| Big Blue River | 1 | 2 | 220 | 1.0 ft | None |
| Green River | 8 | 40 | 400 | 20.0 ft | Ferry |
| Snake River | 11 | 12 | 1,000 | 6.0 ft | Guide |

These minima hold for every rain value from 0 through 1,500. The [daily weather update](#when-fresh-snow-can-appear) retains 90 percent and adds at most 100 plus 50, keeping rain within that bound if it starts there with ordinary daily amounts. At Kansas and Big Blue, 0–24 gives 1.0 ft. Synthetic values can wrap the byte. For example, 6,350 produces zero depth at Kansas. No claim is made that normal play produces that state or that arbitrary saved data obeys the bound.

River 0004 handles DITL 8070. At 00e0 it sets up the local services. Items 1–4 use CNTL 8070–8073 in order. Item 1 proceeds to ford. Item 2 at 013c opens DITL 8071 below 1.5 ft. Item 3 at 0164 opens 8072 below 2.5 ft before checking the $5 fare (8073). Item 4 at 01ce requires three sets of clothing (8074). Item 5 at 0216 opens help (8075).

### Crossing outcome and difficulty

An accepted click reaches 0d6c, then 0330 at 0e8a. The effective method, result and animation occupy A5 minus 1884, 1882 and 1880. Main2 244c–24cc distinguishes accident results 1 and 2 and maps 0, 3 and 4 to the safe, mud and wet messages in STR# 3021. The names for the two accidents are inferred. Draws below use a bound of 100 unless specified.

| Branch | Outcome conditions |
| --- | --- |
| Ford 037e | Below 2.5 ft, Kansas is safe and Big Blue gives mud on draws below 40. At 2.5 ft supplies get wet. Above it the wagon is swamped. |
| Float 03f0 | From 2.5 ft, the wagon tips on draws below five times difficulty. |
| Ferry 0424 | The accident cutoff is 5 for difficulty 6–10 and 10 above 10. Lower difficulty gives a safe crossing. |
| Guide 0472 | From 2.5 ft the guide floats the wagon with the cutoff equal to difficulty. Below it the guide fords. |

Only synthetic byte wrap lets Green or Snake enter the shallow ford branch in these tests. Its accident cutoff there is 16 out of 100 unaided or 32 out of 1,000 with a guide.

River 1168 divides a base plus rain by 100. Its cases are 0, 1, 8 and **9**, with bases 300, 200, 500 and 700. Snake is 11, so the calculation uses the signed word already in D7. The host supplies that word explicitly. At Snake with rain 25 and draw 5, caulking with initial words 0 and 700 gives difficulties 0 and 7, changing the result from safe to an accident. The payment loop at 0e1e leaves 8 for a guide, giving difficulty 0 in both trials. The experiment does not identify a universal incoming value.

### Reproduction

Use the same host prerequisites as above, from the repository root.

    g++ -std=c++11 -O2 -Wall -Wextra -Wconversion -Wsign-conversion -Werror -pedantic-errors src/otmac/river.cpp tools/otmatch/mac_river_host.cpp -o a/mac_river_host.exe
    python -B tools/otmatch/check_mac_river.py --host a/mac_river_host.exe

The [checker](../../tools/otmatch/check_mac_river.py) compares 7,608 cases, including 1,570 single-wagon selections. Unicorn runs the original model guard, dimensions, River callbacks, difficulty and outcome routines and Main arithmetic and message queuing. Both game pointers use the same test record. The checker supplies Toolbox numbers and text, random samples, menu operations, clock and memory copies. It records display requests and invokes notice setup separately. The tests cover synthetic boundaries as well as ordinary conditions. They do not reproduce user interaction, networking, later resource losses or random frequencies and give no byte-match credit.
