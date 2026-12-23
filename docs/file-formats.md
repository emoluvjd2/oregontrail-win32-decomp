# Reading the game files

Start with the program that wrote the file. Different releases can give the same name to different records. The 1995 CD, for example, has a 1.1 label, a full 1.2 Macintosh application and a 1.3 Macintosh demo.

## Applications and resources

A resource is a named or numbered piece of data inside a program. A picture, a dialog box and a string table can share a number. Keep the file, resource type and number together.

| Game | Where to look | How to read it |
| --- | --- | --- |
| DOS Deluxe | Installed `OREGON.EXE`, `OREGON.GXL` or `DEMO.GXL` | The [DOS header](../tools/otmatch/dos/verify_dos.py) gives the end of the resident program. The [Borland overlay directory](../tools/otmatch/dos/compare_objects.py) locates the remaining code. The GXL holds named files. |
| Windows 3.1 | `OTWIN/OREGON.EXE` and `OREGONSP.DLL` | [16-bit NE resource table](../tools/period/win16/res16.c). The directory stores offsets and allocated lengths in alignment units. |
| Windows 95 | `OTWIN32/OREGON32.EXE` and `OREGON32.DLL` | [32-bit PE resource tree](../tools/period/win32/resources.c). Follow type, name and language to the resource data. |
| Macintosh diskette and demo | `Oregon Trail` and optionally `Oregon Color` | The application has Finder type `APPL` and creator `ORGN`. The color file has type `ORDF`. Its version 1.1 describes the graphics. |
| Macintosh CD | `Oregon Trail CD` plus its data files | The application has type `APPL` and creator `OTCD`. Read the [resource fork](recovery/mac-build.md#choose-one-copy-of-the-application) even when the ordinary file appears empty. |

On the Mac, check the short version string in `vers` resource 1. Resource types occupy four bytes, including spaces. For example, the sound type ends with a space. Resource IDs can be negative. The [Mac resource reader](../tools/otmatch/check_mac_comparison.py) shows the big-endian map layout and 24-bit offsets. The [diskette guide](recovery/mac-diskette.md#why-the-demo-and-diskette-share-source) lists the six resources that distinguish the 1.3 demo from diskette 1.2.

### Where does the Mac installer look for Oregon Data?

The file called `Oregon Data` inside `Macintosh HD Install` is a Finder alias. It points to the folder of the same name at the root of the CD. To identify the volume the alias remembers, read the [version 2 alias record](https://mac-alias.readthedocs.io/en/stable/alias_fmt/) in its `alis` resource. The volume creation time starts at byte 38 of the record, the target folder ID at byte 114 and the driver name in tagged field 6.

| CDs carrying the alias | Recorded creation date of the volume | Folder ID | Driver |
| --- | --- | ---: | --- |
| 1995 and 1996 | September 22, 1994 | 727 | `.AppleCD` |
| 1997 and 1999 | October 28, 1997 | 178 | `.SC/IOMEGA` |

The 1995 disc itself has a volume date of September 5, 1995 and folder ID 462. The older alias is evidence of an earlier volume named `Oregon Trail CD`. It gives no game version and cannot establish whether that volume was sold.

### DOS Deluxe archives and dialogs

The three GXL files have a 128-byte header. The little-endian word at byte 94 gives the number of files. The 3.0 archive has 310 entries, the 3.0.1 retail archive has 312 and the demo has 162.

Each [directory entry](../src/otdos/gxfile.h) is 26 bytes. It contains a flag byte, a space-padded 8.3 filename with a dot and a zero terminator, two 32-bit values for the offset and length, and two 16-bit fields for the DOS date and time. The first file begins just after the directory. The larger archive structure in the C header holds the program's in-memory cache.

The [dialog loader](../src/otdos/dialog.c) reads numbered commands from `.CTR` files. A position or font change carries over to later controls. Commands 8 through 12 create a button, radio button, label, edit field and rectangle respectively. Commands 13 and 14 both create lists. A negative button number selects a nested dialog. [Image names](../src/otdos/image.c) ending in `.PCC` select a `.PC4` or `.PC8` picture according to the current color depth.

### Dialog boxes on Macintosh

On diskette 1.2 and in demo 1.3, start with dialog 2001 (About), 2006 (personalization) or 2101 (startup). Look up the same ID under each of these types. The [Rez source](../src/otmac12/about.r) describes the controls and their appearance. The [dialog code](../src/otmac12/about.c) fills in the registration details.

| Type | What to look for |
| --- | --- |
| `DLOG` | The window, its title and the ID of its item list. The build reads these records from the owner’s copy. |
| `DITL` | The item count minus one, followed by a rectangle and control data for each item. In all three lists, item 4 displays the version. |
| `dctb` | Five colors for parts of the window. Each entry gives a part number and red, green and blue intensities. |
| `ictb` | One pair of 16-bit values per item. Zero flags and a zero offset leave the standard appearance in place. |
| `DLGX` | A Resorcerer dialog extension. The type is uppercase. Its item categories follow the order in `DITL`. |

The [Resorcerer editor](decompilation-metrics.md#which-editor-understands-the-dialog-extensions) uses a 4 × 4 pixel grid when positioning controls. The game reads the finished rectangles from `DITL`. Here is how to read the corresponding `DLGX` in the diskette and demo.

| Byte offset | Length | Meaning |
| ---: | ---: | --- |
| 0 | 64 | Font name with a one-byte length. All three use Chicago. |
| 64 | 2 | Font size in points, 12 here. |
| 66 | 4 | Two more font settings, both zero. |
| 70 | 2 | Alert subtype. Zero for these dialogs. |
| 72 | 2 | Vertical grid spacing, 4 pixels. |
| 74 | 2 | Horizontal grid spacing, 4 pixels. |
| 76 | 4 | Left clear by the editor. |
| 80 | 2 | Actual number of items. The first word of `DITL` stores one less. |
| 82 | 12 per item | Category, flags, a category-specific value and six unused bytes. Only the category is set here. |

About has 14 items, so its extension occupies 82 + 14 × 12 = 250 bytes. Apple’s *MoviePlayer* sample on ETO 13 has the same 82-byte prefix for dialog 4402. The CD game has extra data in the last item of dialogs 2001 and 2006. Its build keeps those records from the owner’s copy.

## Saved journeys

Windows writes a record of the current game followed by the journal. The byte where the text begins depends on the record alignment. The Mac stores the journey in the saved file’s data fork and reserves 10,240 bytes for journal messages. All offsets here are decimal, counting from zero.

| Writer | Game record or header | Journal location |
| --- | --- | --- |
| [DOS Deluxe retail](../src/otdos/savegame.c) | 18-byte signature including the terminator, then a 165-byte [party record](../src/otdos/game.h) | Text starts at 183 |
| [Windows 3.1](../src/otwin16/loadsave.cpp) | 341-byte [packed record](../src/otwin16/usergame.h) | Text starts at 341 |
| [Windows 95](../src/otwin32/app/loadsave.cpp) | 344-byte [aligned record](../src/otwin32/trail/usergame.h) | Text starts at 344 |
| [Mac diskette 1.0](../src/otmac10/files.c) | Version 1, 14,438 bytes total | State at 4,164 and messages at 4,198 |
| [Mac diskette 1.2](../src/otmac12/files.c) | Version 2, 14,440 bytes total | State at 4,166 and messages at 4,200 |
| [Mac CD](../src/otmac/helpers.c) | Version 2, 14,632 bytes total | State at 4,358 and messages at 4,392 |

A Mac journey starts with the four letters `MECC`, a two-byte version, a 32-byte name field and the previous landmark. The model starts at byte 40. Use the Finder type and total size as well as the version to distinguish the two later formats. See the [saved journey notes](recovery/mac-mpw-2026-12-14.md#saved-journeys-menus-and-apple-events).

### DOS Deluxe distances and rivers

The [travel screen](../src/otdos/play.c) reads the party's distance from the starting town, in miles. Four rows of 19 little-endian words give landmark mileages for the routes that visit or skip Fort Bridger and Fort Walla Walla. The [map](../src/otdos/route.c) uses a separate table of coordinates to place the wagon.

[ShowRiver](../src/otdos/river.c) calculates river dimensions from accumulated rain. Width is in feet. Depth is in half feet, so a stored depth of 5 means 2.5 feet. The Kansas and Big Blue start at 1 foot, the Green at 20 feet and the Snake at 6 feet. Every 25 units of rain add another half foot. The [crossing code](../src/otdos/cross.c) uses those same units when deciding whether fording soaks supplies or sinks the wagon.

### DOS Deluxe settings

[Startup](../src/otdos/startup.c) reads `OT.CNF` in field order. Two 20-byte names select the sound and music drivers. Two little-endian 16-bit integers give the travel speed and the duration of a hunt in seconds. [Hunt](../src/otdos/hunt.c) multiplies that second value by 1,000 before comparing it with elapsed milliseconds. Version 3.0 stores those 44 bytes in DOS text mode. The [3.0.1 writer](../src/otdos/options.c) uses binary mode and adds a 16-bit switch to force 16 colors, for 46 bytes. When that final word is absent, the later reader chooses 16 colors. The demo reads the settings and skips writing them.

The [driver setup dialog](../src/otdos/config.c) reads the hardware settings from the selected sound driver itself. Starting at byte 262 it reads three signed 16-bit words for the port address, interrupt number and DMA channel. A value of `-1` marks a setting that driver does not use.

### DOS Deluxe saves and high scores

A retail save occupies 38,593 bytes. The [journal](../src/otdos/journal.c) stores 36,000 bytes of text, then 601 four-byte offsets from the start of the text, a four-byte offset to the next free byte and a two-byte line count. Up to 600 entries are visible. Each starts with a style byte and ends with a zero. The text wraps around, so read the offsets in order to reconstruct the journey.

The [high score file](../src/otdos/legends.c), `LEGENDS.LST`, changed between releases. Version 3.0 opens the file in text mode and writes the count followed by pairs of 20-byte names and two-byte scores. Version 3.0.1 uses a 232-byte binary record with space for ten 21-byte names and ten scores after the count. The demo reads that record and skips both high score and saved game writes.

## Text, maps and pictures

- The [DOS hunting cursor](../src/otdos/hunt.c) consists of two 16 × 16 bitmaps. The first masks the screen and the second toggles pixels. The [DOS preparation tool](../tools/period/dos/text.c) reads each as 16 little-endian words.
- The retail [rafting game](../src/otdos/raft.c) stores 12 starting and 12 ending horizontal positions as 32-bit values. The map marker follows 60 horizontal positions stored as 16-bit values.
- Both Windows support DLLs store 73 Guide Book titles at string IDs 2000–2072 and matching page bodies at `RCDATA` IDs 22100–22172. The titles use length-prefixed Windows-1252 strings on Win16 and UTF-16LE on Win95. Each page body ends with a zero byte on both. See the [Win16 Guide Book reader](../src/otwin16/gb.cpp).
- The Windows map uses bitmap 15200 and route resources 4003–4006. A 300 × 200 indexed bitmap uses 60,000 pixels. The NE table reserves 60,416 bytes for this resource. Treating that extra space as pixels changes the image. See the [map reader](../src/otwin16/trvbox.cpp).
- The [Mac image and palette notes](recovery/mac-mpw-2026-12-14.md#image-records-and-palette-conversion) explain how the game chooses and unpacks pictures. The [image declarations](../src/otmac12/images.h) describe the diskette records.

For the steps that turn compiled code and resources back into an application, see [how the reconstruction is measured](decompilation-metrics.md) and [the Mac CODE layout](recovery/mac-code-link.md).
