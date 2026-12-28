# How the source was recovered

The original source code for these games is not public. This project worked backward from the finished programs: read the machine code, write C or C++ that does the same thing, compile it with the tools of the time and compare the result. When every byte agrees, the source is a faithful description of the program. It is still our wording, not MECC's.

## The method

1. **Identify the tools.** Each compiler leaves habits in its output, and linkers write version numbers and dates. These narrow down the compiler, its version and its settings.
2. **Read the program.** A disassembler shows the instructions. Text, resources and calls to the operating system show what a routine is for.
3. **Write the source.** Describe the behavior in ordinary C or C++, with names for the data and units for the numbers.
4. **Compile and compare.** A difference usually means that the source has the wrong shape. A variable may belong in a structure, a helper may have been a separate function, or two functions may have shared a file.
5. **Link the whole program.** Dates, resource order, debug information and unused space all have to agree too.

No compiled file is patched to make it match. The one exception to building everything is a list of [saved memory addresses](../tools/period/mac/native/README.md#the-copied-addresses) in two Macintosh editions.

## Which names are original?

| Edition | Evidence for names |
| --- | --- |
| Windows 3.1 | The best. The CD's `OREGON.EXE` still contains Borland's debug information, with 33 source files, line numbers, types and many local variables. |
| Windows 95 | Resource names, from the `OREGON.RC` embedded in the program. Most of the rest follows the Windows 3.1 game. |
| Macintosh | Names of the program's segments, plus a few lines of source that survived in unused parts of the files. |
| DOS | Messages and file names. The names of graphics calls come from the library that supplies them. |

Where a record identifies something, the source uses the original name, even a short one such as `cb`. All other names, and nearly all comments, are ours. A few fields that we could not explain keep names such as `unknown4`.

## Why some code looks odd

A compiler turns the same behavior into different instructions depending on how it is written, so some details in the source are there because the original needs them.

**Order matters.** Visual C++ and Borland C++ place functions and tables in the order they meet them. In the DOS game, the first declaration of a function decides its position in the table that other parts of the program call through. The Windows 95 files follow the order of the Windows 3.1 ones for the same reason. The exact division into files is a choice that works, not a recovered fact.

**Leftovers stay in.** The DOS [scroll bar](../src/otdos/list.c) counts the visible rows and never uses the result. Without that line the program is two bytes short, and everything after it moves. The [event code](../src/otdos/events.c) has two returns that can never run.

**So do the bugs.** Some originals read a variable before setting it or write one byte too far. Comments mark the cases we found. In Windows 95, for example, the [hunt](../src/otwin32/hunt/init_hunt_dialog_callback.cpp) can write through an unset pointer if the mouse is outside its window. The compiler still warns about it.

## Windows 95

The tools are Visual C++ 4.0 and its linker, with `/O2`. The linker sorts imported functions with a routine from its own C library, so the build needs the library of the period. The one supplied with modern Windows sorts them differently.

The program contains 977 dates, almost all of them in the resource directories. The tools always write the current time, so the build starts them with [the original times](../tools/period/README.md#reproduce-the-win95-dates).

## Windows 3.1

The game was built with Borland C++ 3.1. The debug information lists the exact dates of its header files, and only Borland's own editor, not the command-line compiler, writes the file names in the form found on the CD. The build therefore runs that editor in batch mode. The debug information even fixes the layout of the text: splitting a one-line method over three lines adds records that the original does not have.

Two details took the longest:

- A background picture can be larger than the 64 KB that a 16-bit pointer reaches. The [drawing code](../src/otwin16/animate.cpp) gets the step to the next block from two constants that Windows exports, and they had to be declared exactly as Borland's library expects.
- Borland's editor saves the state of the mouse in memory that the compiler later reads by accident. Without a mouse, one function comes out two bytes longer. The [simulated PC](../tools/period/dos/native/README.md) has one for that reason.

The library file `OREGONSP.DLL` matches with Borland C++ 5's compiler and Borland 3.1's linker. We cannot tell if that is how it was made.

## DOS

Borland C++ 3.1 fits, and 3.0 does not: it gives the wrong length for all five of the interface modules we compared.

Most of the DOS game is loaded in pieces called *overlays*. The linker rounds each piece up, so a small error can be hidden inside the padding or can move every later function.

The graphics libraries by Genus Microprogramming could not be found in the right versions. We [rebuilt them in assembly](../src/genus/README.md). An older release gave us the structure of the modules, and the games gave us the later code. All 80 modules that the games use are there.

## Macintosh

The Mac programs were built with Apple's MPW C, version 3.2.4 for the CD and 3.1 for the diskettes. The game, its artwork and its dialogs are all *resources* in one file. The build compiles the program and lets Apple's Rez combine it with the artwork from your copy.

The code matched long before the file did. A Mac application also keeps traces of the computer that last saved it: memory addresses for each resource, the position of its icon and leftover data from the disk cache. The [simulated Mac](../tools/period/mac/native/README.md) repeats the steps that left them.

Diskette 1.2 and the demo were last saved by a tool that we could not identify, so part of their addresses are copied from the original.

## Where assembly is used

Most of the source is C and C++. Assembly appears where the original instructions could not have come from the compiler, for example because they save registers in an order it never uses. We tried C first in each case.

| Edition | Assembly |
| --- | --- |
| Windows 95 and 3.1 | Three loops in `CopyObject` and `ClearOffscreen` that copy pixels: [Windows 95](../src/otwin32/graphics/animate.cpp), [Windows 3.1](../src/otwin16/animate.cpp) |
| DOS | The [check for Windows](../src/otdos/startup.c), the CD's [hunting sprites](../src/otdos/sprite.asm), the sound interfaces and the [graphics libraries](../src/genus/) |
| Macintosh | Twelve routines on the CD for system callbacks, text, unpacking and drawing. Diskettes use ten of them. |

The Windows 3.1 debug information supports this. It gives each instruction in the three loops its own source line, as Borland does for inline assembly.

You can read C versions of the Macintosh routines in [experimental](../src/otmac/experimental/), and of the DOS sprites in [sprite.c](../src/otdos/sprite.c). They do the same work but compile to different bytes.
