# Simulated Mac for exact builds on Windows

A classic Mac application keeps traces of the computer that last saved it. Its resource map holds memory addresses and a file number, and its header holds whatever was left in a disk buffer. To match an original byte for byte, the build has to save the file on a similar Mac.

These programs simulate just enough of one. They run Apple's own compiler, assembler, linker and Rez, then save the application by the Mac's rules. **They need no Macintosh ROM, system disk, full emulator or WSL.**

| Edition | Result |
| --- | --- |
| CD (1995, 1996, 1997 and 1999) | Exact |
| Diskette 1.0 | Exact |
| Diskette 1.2 and demo 1.3 | Not set up yet. They use the ordinary build. |

"Exact" refers to the resource fork, which holds the whole program. The data fork is empty.

## Set up once

You need [Git for Windows](https://gitforwindows.org/), [Go](https://go.dev/dl/) 1.18 or later and the [four MPW kit folders](../../README.md#macintosh). We used Go 1.19.13. In Git Bash, at the root of this repository, run

```sh
git clone -c core.autocrlf=false https://github.com/elliotnunn/mps local/mps
git -C local/mps checkout e2b8c66e08caaf31e527e3dbecacd0926e11a47c
bash tools/period/mac/native/setup.sh local/mps local/mpw-native
```

The [script](setup.sh) checks the version of [mps](https://github.com/elliotnunn/mps), Elliot Nunn's MPW emulator, and builds four programs from a temporary copy. The guide finds them in `local/mpw-native`. For command-line builds add `MPW_NATIVE := local/mpw-native` to `local/otwin.local.mk`.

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

- [resources.go](resources.go) adds, changes, removes and saves resources in the order a Mac would.
- [slots.go](slots.go) hands out memory slots. A Mac reuses the slot freed last, so the same steps give the same addresses.
- [remove.go](remove.go) takes the diskette's six sound effects out of the CD game, as its makers did with a sound editor.
- [register.go](register.go) starts the rebuilt diskette 1.0 game. The game opens its own dialog, checks the owner's name as it is typed and saves it. Only the parts of System 6 it calls are simulated, and nothing is drawn.
- [settings.go](settings.go) reads the description.

The [verification notes](../../../../docs/decompilation-metrics.md#simulating-the-mac-on-windows) explain how each part was checked.
