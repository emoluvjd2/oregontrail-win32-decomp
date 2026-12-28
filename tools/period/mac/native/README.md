# Simulated Mac for exact builds on Windows

A classic Mac application keeps traces of the computer that last saved it. Its resource map holds memory addresses and a file number, and its header holds whatever was left in a disk buffer. To match an original byte for byte, the build has to save the file on a similar Mac.

These programs simulate just enough of one. They run Apple's own compiler, assembler, linker and Rez, then save the application by the Mac's rules. **They need no Macintosh ROM, system disk, full emulator or WSL.**

| Edition | Result |
| --- | --- |
| CD (1995, 1996, 1997 and 1999) | Exact |
| Diskette 1.0 | Exact |
| Diskette 1.2 and demo 1.3 | Not set up yet. They use the ordinary build. |

"Exact" refers to the resource fork, which holds the whole program. The data fork is empty.

## What you need

- [Git for Windows](https://gitforwindows.org/), for its Bash and GNU awk
- MinGW-w64 with `gcc` and `mingw32-make`
- the [four MPW kit folders](../../README.md#macintosh)

There is nothing to set up. The first Mac build compiles the C files in this folder into `local/mps.exe`, which takes a few seconds. Later builds use it again until a file here changes. Set `HOST_CC` if `gcc` is not on your path.

## Build

Give [BUILD.CMD](../../../../BUILD.CMD) the application's resource fork. It reports a byte-for-byte match when it finishes.

- **CD:** keep the resource forks from the disc in their original folders. The build reads the icon positions of the neighboring files and the sounds in `Oregon Data/Oregon Sound 5`.
- **Diskette 1.0:** the guide also asks for the diskette image and for the resource fork of *Oregon Color*, from diskette 1.2 or the demo. The image supplies the Finder details. The color file's last contents stayed in the Mac's disk buffer when the game was saved. Set `MAC10_HFS` and `MAC10_COLOR` to skip the questions.

From the command line, the same settings apply to `TARGET=mac` and `TARGET=mac10`. Set `MPW_STATE=` to nothing for the ordinary build.

## What the settings mean

[mac.txt](mac.txt) and [mac10.txt](mac10.txt) each describe one Mac: its memory layout, how many files were open and what its disk buffer last held. They never list addresses or bytes from the finished game. Those have to follow from the description. One value for the CD's memory limit reproduces all four discs.

Most values were measured on emulated Macs. **Two were fitted to the originals** and are marked in the files.

- On the CD, the memory limit of the sound editor that saved the game last.
- On diskette 1.0, a memory slot that something held while the game's first two resources loaded. We do not know what it was.

## How it works

The simulator is one C program with no libraries beyond Windows. It is based on [mps](https://github.com/elliotnunn/mps), Elliot Nunn's MPW emulator in Go, and keeps its [license](LICENSE.mps).

| Files | Purpose |
| --- | --- |
| [main.c](main.c), [mac.h](mac.h) | Prepare the Mac's memory and start a program |
| [cpu.c](cpu.c), [traps.c](traps.c) | The 68020 processor and the system calls it makes |
| [memory.c](memory.c), [slots.c](slots.c) | Memory blocks and their slots. A Mac reuses the slot freed last, so the same steps give the same addresses |
| [disk.c](disk.c), [files.c](files.c) | Mac files on a Windows disk |
| [resources.c](resources.c), [rez.c](rez.c) | Add, change, remove and save resources in the order a Mac would. Read and write them as Rez text |
| [text.c](text.c), [sane.c](sane.c) | Macintosh characters and Apple's floating point arithmetic |
| [toolserver.c](toolserver.c) | Give Apple's ToolServer one command and pass on what it prints |
| [remove.c](remove.c) | Take the diskette's six sound effects out of the CD game, as its makers did with a sound editor |
| [register.c](register.c) | Start the rebuilt diskette 1.0 game for the first time. The game opens its own dialog, checks the owner's name as it is typed and saves it. Only the parts of System 6 it calls are simulated, and nothing is drawn |
| [settings.c](settings.c) | Read the description of the Mac |

It covers what these builds call and stops with a message at anything else, so it does not replace mps for other work.

The [verification notes](../../../../docs/decompilation-metrics.md#simulating-the-mac-on-windows) explain how each part was checked.
