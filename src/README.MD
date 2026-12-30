# Source folders and tool settings

| Folder | Game |
| --- | --- |
| [otwin32](otwin32/) | Windows 95, C++ |
| [otwin16](otwin16/) | Windows 3.1, C++ |
| [otdos](otdos/README.md) | DOS Deluxe 3.0, 3.0.1 and the demo, C |
| [genus](genus/README.md) | Graphics libraries for the DOS games, assembly |
| [otmac](otmac/) | Macintosh CD, C |
| [otmac10](otmac10/) | Macintosh diskette 1.0, C |
| [otmac12](otmac12/) | Macintosh diskette 1.2 and the demo, C |

**Layout.** The C and C++ files follow [.clang-format](../.clang-format), with lines up to 180 columns. After an edit, run `clang-format -i` on the file. The formatter only moves spaces and line breaks, so the builds still match. Three places keep a hand-made layout: [Windows 3.1](otwin16/), where the original [records the line of every statement](../docs/decompilation.md#windows-31), the assembly files, and the build helpers under `tools/period`.

Text and artwork are not here. The build reads them from your copy of the game. To build, follow the [build guide](../tools/period/README.md). This page covers the settings that tell it where your files are.

## Original inputs

[BUILD.CMD](../BUILD.CMD) asks for the original file. The command-line build looks for the Windows games in this layout unless you set `WIN32_MEDIA` and `WIN16_MEDIA`.

```text
Sample/Oregon Trail CD/
    OTWIN32/Oregon32.exe
    OTWIN32/OREGON32.DLL
    OTWIN/OREGON.EXE
    OTWIN/OREGONSP.DLL
```

For the other games, set the path to the [DOS program](otdos/README.md#compile-and-link) or the [Mac resource fork](../tools/period/README.md#find-the-mac-application).

## Tool paths

Save your paths in `local/otwin.local.mk`. Copy only the settings you need. The Windows lines show the defaults.

```make
VC4 := a/toolchains/vc4
BC31_BIN := a/toolchains/bc31/BIN
BC31_INCLUDE := a/toolchains/bc31/INCLUDE
BC31_LIB := a/toolchains/bc31/LIB
BC5_BIN := a/toolchains/bc5/BIN
BC5_INCLUDE := a/toolchains/bc5/INCLUDE
MPW_KIT := a/mpw-kit
MPW_LIBS := a/mpw-libs
MPW_CONTROLS := a/mpw31-kit
MPW_LINK_KIT := a/link-kit
```

Paths start at the repository root. Leave spaces unquoted in this file. On the command line, quote the whole setting if it contains spaces, for example `"VC4=a/tools/Visual C++ 4"`. Command-line settings take priority over the file, which takes priority over environment variables. The build also reads the older `a/otwin.local.mk` if the first file is absent.

Git ignores `a/`, `local/` and `Sample/`. Keep compilers, original files and outputs there.

## Windows 3.1

The complete build uses two generations of Borland tools. Keep the headers and libraries that came with each.

| Setting | Required files |
| --- | --- |
| `BC31_BIN` | From Borland C++ 3.1: `BC.EXE`, `TLINK.EXE`, `DPMI16BI.OVL`, `DPMILOAD.EXE`, `DPMIMEM.DLL` |
| `BC31_INCLUDE` | Borland C++ 3.1 headers |
| `BC31_LIB` | `C0DL.OBJ`, `C0WL.OBJ`, `CWL.LIB`, `IMPORT.LIB` |
| `BC31_IDE` | Path to the DOS `BC.EXE` if it is outside `BC31_BIN` |
| `BC5_BIN` | From Borland C++ 5.0: `BCC.EXE`, `TLINK.EXE`, `RLINK.EXE`, `RTM.EXE`, `DPMI16BI.OVL` |
| `BC5_INCLUDE` | Borland C++ 5.0 headers |
