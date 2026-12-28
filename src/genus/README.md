# Genus graphics libraries

The DOS games draw everything with five libraries that MECC licensed from Genus Microprogramming. This folder holds assembly source for the 80 modules the three DOS editions use. With it, you can build `OREGON.EXE` without finding the original libraries.

**This is not Genus's source code, and it is not an independent rewrite.** We worked it out from compiled code, both in the games and in an older copy of the libraries. Most instructions therefore follow Genus's own. We added the comments and most of the names.

**There is no license for these files.** The games carry the notice "Copyright (c) Genus Microprogramming, Inc. 1988-92. All Rights Reserved." We do not own this material, we do not know who does today, and we have no permission from them. See the [license scope](../../LICENSE_SCOPE.md).

| Files | Library | Version | Modules | What it does |
| --- | --- | --- | ---: | --- |
| `GX*.asm` | GX Kernel | 2.02 | 26 | Display modes, images in memory, copying to and from the screen, resource files |
| `GR*.asm` | GX Graphics | 2.01 | 13 | Lines, shapes, fills and the mouse |
| `PCX*.asm` | PCX Programmer's Toolkit | 5.01 | 8 | Reading PCX pictures |
| `FX*.asm` | GX Effects | 2.03 | 7 | Transparent pictures and screen transitions |
| `TX*.asm` | GX Text | 2.03 | 26 | Fonts and text |

The libraries Genus sold had more modules. The games do not contain the others, so they are not here.

## Build the libraries

[BUILD.CMD](../../BUILD.CMD) does this for you the first time you link a DOS game. To run the step alone, set the tools in `local/otwin.local.mk` and run Make from the project root.

```make
DOS_MASM := local/toolchains/masm611/ML.EXE
DOS_TASM := local/toolchains/bc31/BIN/TASM.EXE
DOS_TLIB := local/toolchains/bc31/BIN/TLIB.EXE
```

```bat
mingw32-make -f MAKEFILE genus
```

The five `.LIB` files go to `local/genus/`, where the DOS build looks for them. Add `GENUS_OUT=local/another-folder` to put them elsewhere. The [build script](../../tools/period/dos/genus.cmd) needs no game file.

You need `gcc` from MinGW-w64, for the [program that runs the DOS tools](../../tools/period/dos/native/README.md), and three period tools:

* **Microsoft Macro Assembler 6.11c** for 25 modules. Other versions choose different instructions. The script checks the version.
* **Borland Turbo Assembler 3.1** for the other 55.
* **Borland TLIB 3.02**, which comes with Borland C++ 3.1.

Turbo Assembler stores the time of each source file in its output, so two builds of a library can differ in those bytes. The linked games do not.

## Read the source

* [genus.inc](genus.inc) names the fields of images, displays, fonts and other shared records. [genus.h](../otdos/genus.h) describes the calls the game makes, in C.
* Public names such as `gxPutImage` come from Genus. The names of labels, variables, fields and most private routines are ours. Where a routine's name could be mistaken for one of theirs, its comment says so.
* **Some bugs are deliberate.** The games contain them, so we kept them. For example, [pcxSetBufferPalette](PCXDP.asm) writes a 256-color palette over the picture's header. The comments describe each one we noticed. Most were found by reading the code, not by running it.
* [genusasm.inc](genusasm.inc) makes Microsoft's assembler choose the same form of an instruction as the original when there are two.

The [verification notes](../../docs/decompilation-metrics.md#could-we-reconstruct-the-missing-genus-revisions) explain how we checked the result.
