# Simulated Mac for exact builds on Windows

A classic Mac application keeps traces of the computer that last saved it. Its resource map holds memory addresses and a file number, and its header holds whatever was left in a disk buffer. To match an original byte for byte, the build has to save the file on a similar Mac.

These programs simulate just enough of one. They run Apple's own compiler, assembler, linker and Rez, then save the application by the Mac's rules. **They need no Macintosh ROM, system disk, full emulator or WSL.**

| Edition | Result |
| --- | --- |
| CD (1995, 1996, 1997 and 1999) | Exact |
| Diskette 1.0 | Exact |
| Diskette 1.2 | Exact, with [31 addresses copied](#the-copied-addresses) from the original |
| Demo 1.3 | Exact, with [21 addresses copied](#the-copied-addresses) from the original |

"Exact" refers to the resource fork, which holds the whole program. The data fork is empty. For the last two, a match says nothing about the copied addresses. It does cover every other byte.

## What you need

- [Git for Windows](https://gitforwindows.org/), for its Bash and GNU awk
- MinGW-w64 with `gcc` and `mingw32-make`
- the [four MPW kit folders](../../README.md#macintosh)

There is nothing to set up. The first Mac build compiles the C files in this folder into `local/mps.exe`, which takes a few seconds. Later builds use it again until a file here changes. Set `HOST_CC` if `gcc` is not on your path.

## Build

Run `mingw32-make` in the repository root and give it the application's resource fork. It reports a byte-for-byte match when it finishes.

- **CD:** keep the resource forks from the disc in their original folders. The build reads the icon positions of the neighboring files and the sounds in `Oregon Data/Oregon Sound 5`.
- **Diskette 1.0:** the guide also asks for the diskette image and for the resource fork of *Oregon Color*, from diskette 1.2 or the demo. The image supplies the Finder details. The color file's last contents stayed in the Mac's disk buffer when the game was saved. Set `MAC10_HFS` and `MAC10_COLOR` to skip the questions.

- **Diskette 1.2 and the demo:** the guide asks for the diskette 1.0 image. Part of Apple's Finder 7.0 stayed in the Mac's disk buffer when these were saved, and that disk has a copy. Set `MAC10_HFS` to skip the question.

From the command line, the same settings apply to each target. Set `MPW_STATE=` to nothing for the ordinary build.

## What the settings mean

Each edition has a settings file: [mac.txt](mac.txt), [mac10.txt](mac10.txt), [mac12.txt](mac12.txt) and [mac13.txt](mac13.txt). It describes one Mac: its memory layout, how many files were open and what its disk buffer last held. For the CDs and diskette 1.0, the addresses in the finished game have to follow from that description. One value for the CD's memory limit reproduces all four discs.

Many values were measured on emulated Macs. **The others were fitted to the originals** and are marked in the files.

- On the CD, the memory limit of the sound editor that saved the game last.
- On diskette 1.0, a memory slot that something held while the game's first two resources loaded. We do not know what it was.
- On diskette 1.2 and the demo, everything about the program that saved the game last: how many files were open, where its memory was and which slots were free. We have not identified that program.

## The copied addresses

A Mac hands out memory slots in an order that depends on everything the program did before. An unidentified program saved diskette 1.2 and the demo last. It was probably an in-house MECC tool, and we have not found a copy. Without it we cannot work out which slots it had free.

So the `free slots` lists in [mac12.txt](mac12.txt) and [mac13.txt](mac13.txt) are **taken from the original files**. They supply 31 addresses for diskette 1.2 and 21 for the demo. The build uses them when it loads the game's resources for the last save. Everything else in the two files is rebuilt.

The demo's other 19 addresses are not copied. They follow the order in which a System 7 file dialog gives back its window's memory, which we measured on an emulated Macintosh IIci. Only the position of the window is fitted.

If the simulation simply hands out slots downward from the best starting point, 30 bytes differ in diskette 1.2 and 28 in the demo.

## How it works

The simulator is one C program with no libraries beyond Windows. It is based on [mps](https://github.com/elliotnunn/mps), Elliot Nunn's MPW emulator in Go, and keeps its [license](LICENSE.mps).

| Files | Purpose |
| --- | --- |
| [main.c](main.c), [mac.h](mac.h) | Prepare the Mac's memory and start a program |
| [cpu.c](cpu.c), [traps.c](traps.c) | The 68020 processor and the system calls it makes |
| [memory.c](memory.c), [slots.c](slots.c) | Memory blocks and their slots. A Mac reuses the slot freed last, so the same steps give the same addresses |
| [disk.c](disk.c), [files.c](files.c) | Mac files on a Windows disk |
| [hfs.c](hfs.c) | Copy files from a Macintosh disk image |
| [volume.c](volume.c), [compare.c](compare.c) | For a [build on a Macintosh emulator](../../README.md#macintosh-on-an-emulated-mac): write the tools and sources as a Mac disk image, and compare the result one resource at a time |
| [resources.c](resources.c), [rez.c](rez.c) | Add, change, remove and save resources in the order a Mac would. Read and write them as Rez text |
| [text.c](text.c), [sane.c](sane.c) | Macintosh characters and Apple's floating point arithmetic |
| [toolserver.c](toolserver.c) | Give Apple's ToolServer one command and pass on what it prints |
| [edit.c](edit.c) | Make the last change to a game. The CD loses the diskette's six sound effects. Diskette 1.2 and the demo are opened and saved again |
| [register.c](register.c) | Start the rebuilt diskette 1.0 game for the first time. The game opens its own dialog, checks the owner's name as it is typed and saves it. Only the parts of System 6 it calls are simulated, and nothing is drawn |
| [settings.c](settings.c) | Read the description of the Mac |

It covers what these builds call and stops with a message at anything else, so it does not replace mps for other work.
