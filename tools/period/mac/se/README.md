# Build on a Macintosh SE

**The CDs and diskette 1.0 no longer need any of this.** The [simulated Mac](../native/README.md) builds exact copies directly on Windows. These steps remain for diskette 1.2 and the demo, and for checking the simulation against a full emulator.

For the **CD**, see [Build the CD in MPW Shell](#build-the-cd-in-mpw-shell). For **diskette 1.0**, the SE test measures what the original operating system writes when the rebuilt game saves its registration. For **diskette 1.2 and demo 1.3**, see the [System 7 instructions](#package-diskette-12-and-demo-13). The [guided build](../../README.md#guided-build) can also compile the game without an SE.

The [Plus build](../../README.md#register-the-10-diskette-copy) or [MPW Shell on the SE](#build-the-color-file-and-register-diskette-10) produces the blank application. A headless SE then boots System 6, opens that application from a floppy in Finder and enters the name from your private copy. Input stays inside the emulator. The test uses your own disks and ROM. Keep these files, the prepared inputs and the results private.

## Prepare the emulator once

Use the [MPW tools](../../README.md#macintosh) and an x86-64 WSL installation with the same namespace permissions as the MPW build. For this step you also need MAME 0.242 with its matching plugins, a C compiler, Make and the source of hfsutils 3.2.6. The [setup script](setup.sh) copies the emulator, its library dependencies and its plugin loader. It compiles a [file transfer utility](transfer.c) against libhfs. This utility never compiles or links game code.

From the checkout root in WSL, adjust the paths below to your installation. The last argument must be a new directory. Use a private Linux directory outside the checkout so the emulator files retain their permissions.

```sh
HFS="$HOME/hfsutils-3.2.6/libhfs"
(cd "$HFS" && ./configure && make)
bash tools/period/mac/se/setup.sh /usr/games/mame /usr/share/games/mame/plugins "$HFS" "$HOME/trail-se"
```

For the 1.0 registration step, add three files to that directory. These details describe the tested configuration. Other system software, drivers or Finder layouts can change the result.

| File | What to supply |
| --- | --- |
| `be06e171.rom` or `macse.rom` | Supply a raw ROM. The SE FDHD image (`be06e171.rom`) has SHA-256 `bb0cb4786e2e004b701dda9bec475598bc82a4f27eb7b11e6b78dfcee1434f71`. The original SE image (`macse.rom`) has SHA-256 `0dea05180e66fddb5f5577c89418de31b97e2d9dc6affe84871b031df8245487`. |
| `System.chd` | A writable 20 MiB SCSI disk image with the Apple HD SC Setup 2.0.3 driver. The test disk used 640 cylinders, 4 heads, 16 sectors per track and an HFS volume called `Macintosh HD` beginning at sector 96. In Apple's System 6.0.8 Installer, select **System software for Macintosh SE** and **AppleShare (workstation software)**. Use Finder with the US keyboard and default mouse settings. |
| `Floppy.img` | An 819,200-byte raw HFS disk named `TRAIL`. In Finder, copy an empty file called `OREGON TRAIL` with type `APPL` and creator `ORGN` to the top level of this disk. Both forks must be empty. Leave it as the only visible file. |

The Finder copy matters because it sets up the catalog entry used when the game saves. See the [disk comparison](../../../../docs/decompilation-metrics.md#does-booting-system-6-reproduce-the-saved-addresses). The [controller](register.lua) expects a 512 by 342 desktop, the floppy icon near (471, 107) and the application near (131, 139) in the open disk window. It does not navigate unexpected dialogs or alternate layouts.

For the closest 1.0 result, use a [minimal SE startup disk](#prepare-a-minimal-se-startup-disk). For the SE FDHD comparison, follow [the printer setup](#set-the-default-printer-on-the-se-fdhd). Keep a fresh System 6.0.8 disk for comparison. Opening Control Panel or Chooser adds a list to the System file and changes where the Mac puts the game in memory on the next boot. The build boots a private copy.

For registration, `MPW_SE` uses the FDHD when `be06e171.rom` is present. Otherwise it uses the original SE. MPW Shell always uses `macse.rom` from `MPW_SHELL`. If the two settings point to the same directory, keep both ROMs there to build on the SE and register on the FDHD.

## Build and check

Set `MAC10_FORK` and `MAC10_HFS` to the resource fork and disk image from the same copy. The [preparation step](../../README.md#prepare-private-inputs-once) needs both to supply the full 32 bytes of Finder information. For the Plus route, set `MPW_PLUS` to your Plus kit, leave `MPW_SHELL` unset and set `MPW_SE` to the absolute Linux path of the new directory in `local/otwin.local.mk`. Leave `MPW_STARTUP` unset.

Run these commands at a Windows command prompt in the repository root. Use a fresh output folder for each build.

```bat
mingw32-make -f MAKEFILE prepare TARGET=mac10 ASSET_DIR=local/inputs
mingw32-make -f MAKEFILE TARGET=mac10 PREPARED=1 ASSET_DIR=local/inputs PERIOD_OUT=local/registered
mingw32-make -f MAKEFILE verify TARGET=mac10 PERIOD_OUT=local/registered
```

The [launcher](register.sh) makes temporary copies of the disks. It compares the application on the floppy with the blank Rez output before booting. The controller uses mouse and keyboard input to enter the name. If the session fails, check `SE.log` in the new `mpw-*` folder.

* The log shows how much RAM the Mac sees and how much memory the game has. [Startup](../../../../src/otmac10/init.c) needs a 300 KiB application heap. Use the default 4 MiB setting. In [our memory tests](../../../../docs/decompilation-metrics.md#does-the-amount-of-ram-change-the-saved-addresses), the 2.5 MiB setting gave the Mac only 512 KiB.
* “Registration resource loaded and released” means the game finished using the resource in memory. Disk writes may still be pending. The launcher checks the emulator exit, the fork lengths, the creation date and all 32 bytes of Finder information before copying the file. Run `verify` to compare its contents.

The blank application is in `FirstUse/`. The registered application is in `Trail.rsrc` and `Trail.data`. The final command currently **returns a mismatch**. The [two clean Plus and original SE builds](../../../../docs/decompilation-metrics.md#the-full-se-installation) reproduced all 395 resources, with 187 differing bytes in the rest of the file.

### Build the color file and register diskette 1.0

Use this option to reproduce the full application header. It requires both the System 6 registration disk above and the [MPW Shell kit](#package-diskette-12-and-demo-13) below. You can use one kit directory for both. Recompile [shell.c](shell.c) with the command below if your copy predates the `put10` and `get10` commands.

1. Set `MAC10_FORK`, `MAC10_HFS` and `MPW_SE` as above. Set `MPW_SHELL` to the directory with MPW Shell, Rez and the System 7 startup disk. Leave `MPW_STARTUP` unset. This route skips the Plus.
2. Set `MAC10_COLOR` to the raw resource fork of *Oregon Color* from HMC206 Disk 2 or the demo folder on the 1995 CD. Both known copies work. The default path is `a/media/oregon-color.rsrc`.
3. Run the [three commands above](#build-and-check), including **prepare** even if you have prepared the other inputs before. It saves the two sets of private artwork in `titles.r` and `graphics.r`.

MPW Rez compiles both sets and combines them into *Oregon Color* on the temporary disk. After a switch to Finder, MPW builds the blank game. The [disk cache](../../../../docs/decompilation-metrics.md#how-did-the-color-pictures-reach-the-10-header) can leave part of the artwork in the unused header space. System 6 then runs the game to register it. Check `Shell.log` for the first boot and `SE.log` for the second.

The whole-file check still fails. With the minimal installation below, [three bytes differ](../../../../docs/decompilation-metrics.md#what-changes-with-a-minimal-se-and-a-larger-system-heap). The SE FDHD with the [printer preference](#set-the-default-printer-on-the-se-fdhd) leaves seven differences. A fresh full installation leaves 60 on the SE FDHD and 68 on the original SE. The counts refer to the game. The temporary color file is an intermediate build product.

### Prepare a minimal SE startup disk

Use a separate registration kit with the **original SE** ROM (`macse.rom`). Leave the FDHD ROM out of this kit. Use the same blank application floppy, emulator and transfer tool as in [the SE instructions](#prepare-the-emulator-once). The MPW Shell kit stays unchanged.

1. Start with a blank 20 MiB SCSI disk formatted as described above. In the US System 6.0.8 Installer, select **Minimal software for Macintosh SE** and **AppleShare (workstation software)**. Use the ordinary Finder and 4 MiB of memory.
2. Shut down the guest. Keep this installation as `Minimal.chd`. In WSL with `chdman` on the search path, run the command below from the checkout root. Substitute your own kit directory. The destination must be new.

```sh
bash tools/period/mac/se/heap.sh /opt/trail-minimal/Minimal.chd 162580 /opt/trail-minimal/System.chd
```

3. Point `MPW_SE` at that kit, then follow the [color file and registration instructions](#build-the-color-file-and-register-diskette-10).

The [preparation utility](heap.sh) sets the initial System heap size in the new disk's boot header. The number is in bytes. It was calibrated against the 1.0 diskette. It is not a known setting of the original Mac. The utility only checks disk layout and boot header format. It cannot identify which System installation you chose. The source disk, boot code and System files remain unchanged. The [comparison notes](../../../../docs/decompilation-metrics.md#what-changes-with-a-minimal-se-and-a-larger-system-heap) show how the size was chosen. The game arrives on its own floppy after the Mac starts.

To check a registration experiment, run the [fork comparison](../../../otmatch/check_mac_comparison.py) after the emulator exits. Supply the two resource forks, with the diskette first.

```sh
python3 -B tools/otmatch/check_mac_comparison.py --fork "$original" --compare "$rebuilt"
```

The minimal SE setup reproduces all 54 saved addresses. Three belong to different resources. The comparison lists the original and rebuilt resource at each of those addresses and still returns failure. If a resource has a saved address in just one file, the comparison lists it separately. See [the three remaining differences](../../../../docs/decompilation-metrics.md#what-changes-with-a-minimal-se-and-a-larger-system-heap).

### Optional: prepare the memory state for diskette 1.0

**With this extra step, diskette 1.0 matches in full.** It runs after the ordinary build and saves a separate copy. The ordinary build still differs in three bytes.

The Mac keeps empty memory slots in a list and hands out the first one. On our emulated SE the next three go to the first code segment, the menu bar and the first menu, in that order. In the original file the first menu has the slot that should have gone first. We do not know what put the slots in that order.

This step repeats the first launch and [reorders the three empty slots](slots.lua) just before the game loads. The Mac then loads the game, takes the typed name and writes the file as usual. Nothing edits the file. **We took the order from the original,** so the match shows which state fits. It does not show what happened on the original Mac.

Use the minimal SE kit above and the `mpw-*` folder from a finished build. In WSL, run this from the checkout root with a new output folder.

```sh
bash tools/period/mac/se/memory.sh /opt/trail-minimal local/inputs/mac10 local/registered/mac10/mpw-XXXXXXXX local/memory-state
cmp "$original" local/memory-state/Trail.rsrc
```

`cmp` prints nothing if the files match. If the Mac starts with a different memory layout, the step stops with an error.

This covers diskette 1.0 only. Diskette 1.2 and the demo were last saved on Macs with far more memory than an SE can hold, by a program we have not identified.

### Set the default printer on the SE FDHD

On the SE FDHD, the closest 1.0 result uses System 6.0.8 with an ImageWriter printer preference and no cached list of devices. The particular printer is an experimental choice. We have no record of the original machine's printer.

1. Make two private copies of the fresh SE FDHD startup disk. Add the ImageWriter driver from System Additions to the System Folder. Leave Control Panel and Chooser closed on the first copy.
2. Boot the second copy and select **ImageWriter** and the printer port in Chooser. Close Chooser and choose **Special > Shut Down**.
3. Use a separate MPW work disk. Copy the System file from the first disk to the MPW working directory as `System` and the System file from the second as `Chooser`. Preserve both forks. Work on these copies with neither System file active.
4. Create a Mac text file called `SelectPrinter.r` in that directory with this one line.

```rez
include "Chooser" 'STR ' (-8192);
```

In MPW Shell, run the following command with Apple's Rez.

```text
Rez -a -o System SelectPrinter.r
```

This copies the printer name without Chooser's device list. Check that Rez succeeds. The System file now has a 5,563-byte resource map. Put it back on the first private disk, keeping the name `System` and both forks. Use that disk as `System.chd` in the `MPW_SE` kit. Run the [color file and registration build](#build-the-color-file-and-register-diskette-10) without opening Chooser or Control Panel again.

## Package diskette 1.2 and demo 1.3

This option uses a fresh Macintosh hard disk for each build. Apple Link runs first. The [transfer utility](shell.c) copies the Rez sources, the newly linked list control and the MPW tools to the disk and reads them back for comparison. The Macintosh creates the application in the root of the volume. The [launcher](shell.sh) checks the MPW worksheet and extracts the two unmodified forks after shutdown.

Use the [ordinary Mac tools and prepared inputs](../../README.md#macintosh) for the edition you want to build. Follow [Prepare the emulator once](#prepare-the-emulator-once) above. If you already have that kit, compile the new utility in WSL with the built libhfs directory from that step.

```sh
cc -std=c99 -O2 -Wall -Wextra -I"$HFS" tools/period/mac/se/shell.c "$HFS/libhfs.a" -o "$HOME/trail-se/shell"
```

Install the hfsutils commands and `chdman` in WSL. We tested hfsutils 3.2.6 and chdman 0.264. A private installation can put those executables in the kit's `bin` folder. Keep the SE ROM described above and add these files to the kit.

| File | Source |
| --- | --- |
| `System.chd` | The SCSI disk described above. Only its first 96 sectors supply the partition table and driver. The contents of the System 6 volume and the floppy are unnecessary here. |
| `Startup.img` | A raw HFS image of the 1.0 disk with System 7.0.1 and Finder 7.0. Only the boot blocks, System and Finder go to the new volume. |
| `shell.rsrc` | The 540,585-byte resource fork of MPW Shell 3.2.3 from *MPW for 68000* on Apple's ETO 13 disc. |
| `Rez.rsrc` | The 102,428-byte resource fork of Rez 3.2 from the same folder. |
| `SetVersion.rsrc` | For diskette 1.2 only, the 50,056-byte resource fork of SetVersion from the same 68000 tools. The Plus build uses a different edition. |

The [kit checks](shell.sh) give the expected SHA-256 values. Use raw forks without MacBinary headers. Neither the Apple tools nor the system files belong in the public checkout.

Set `MPW_SHELL` in `local/otwin.local.mk` to the absolute Linux path of this private kit. Leave `MPW_SYSTEM` and `MPW_VERSION` unset. For diskette 1.2, run these commands at a Windows command prompt. The first one reads the saved Finder icon position so MPW can set it before Rez writes the application. For the demo, follow the instructions below.

```bat
mingw32-make -f MAKEFILE prepare TARGET=mac12 MAC_ICONS=1 ASSET_DIR=local/inputs
mingw32-make -f MAKEFILE TARGET=mac12 PREPARED=1 ASSET_DIR=local/inputs PERIOD_OUT=local/desktop
mingw32-make -f MAKEFILE verify TARGET=mac12 PERIOD_OUT=local/desktop
```

The [controller](shell.lua) works only inside the headless emulator. It opens MPW, switches to Finder to view the disk information, then returns to MPW and runs **Build Trail**. We inferred this sequence by [tracing the Mac disk cache](../../../../docs/decompilation-metrics.md#how-did-finders-bytes-reach-both-applications). The build does not depend on a trace. Different Finder layouts, tool versions and disk contents can change the result.

### Finish the demo registration on a Plus

For the demo, `MPW_SHELL` alone leaves one byte after the filename different. With [the Plus kit](../../README.md#reproduce-the-mac-resource-directory-order) as well, Rez on the SE compiles a separate registration resource. The last Rez pass installs that resource on the simulated Plus. The Mac File Manager writes the complete 256-byte header. The game code comes from the same demo build.

Use the 1995 CD image as `MAC13_HFS` when preparing the inputs to supply the icon position. Set `MAC13_FORK` to the demo's resource fork. With `MPW_SHELL` configured, run the following from the checkout root.

```bat
mingw32-make -f MAKEFILE prepare TARGET=mac13 ASSET_DIR=local/inputs
mingw32-make -f MAKEFILE TARGET=mac13 PREPARED=1 ASSET_DIR=local/inputs MPW_PLUS=a/plus PERIOD_OUT=local/demo
mingw32-make -f MAKEFILE verify TARGET=mac13 PERIOD_OUT=local/demo
```

Use your own Plus kit path in the second command. Pass `MPW_PLUS=` to run entirely on the SE. Diskette 1.2 finishes with SetVersion on the SE in either case.

The verifier still reports a mismatch for both editions. With the inputs above, diskette 1.2 differs in 124 bytes and the demo in 166. Without `MAC_ICONS=1`, the diskette has [four additional differences](../../../../docs/decompilation-metrics.md#can-finder-recover-the-diskette-icon-position). The [remaining demo differences](../../../../docs/decompilation-metrics.md#how-did-the-demo-get-its-complete-header) are all in the resource map. Check `SE.log` for the guest session and `Trail.log` for the final Plus pass.

## Build the CD in MPW Shell

Use this option to reproduce the unused part of the CD header. It needs both the [Plus sound editor](../../README.md#reproduce-the-cd-sound-change) and an SE. Keep the ordinary CD compiler, libraries and link kit. They build the six game objects and the tool that generates the lookup tables. The [CD project](cd.sh) uses MPW Shell on the SE for the assembler, the controls, the application link and all four Rez passes. PSoundApp on the Plus finishes the sound edit.

Start with the [System 7 Shell kit](#package-diskette-12-and-demo-13) above, including the updated `shell` utility. Omit SetVersion. Use a private directory outside WSL's `/tmp`, which the build replaces with a private RAM disk. Add these files from your own tools.

| File | Source |
| --- | --- |
| `Asm.data`, `Asm.rsrc` | Both forks of Apple's Asm 3.2.1, 10,240 and 198,326 bytes. Check the exact edition against the [assembler comparison](../../../../docs/decompilation-metrics.md#can-the-assembler-explain-the-cd-header). |
| `Link.data`, `Link.rsrc` | Link 3.2 from *MPW for 68000* on ETO 13, 5,632 and 134,169 bytes. |
| `Lib.data`, `Lib.rsrc` | Lib from the same tools folder, 5,632 and 71,079 bytes. |
| `C32.rsrc` | C 3.2 from the same folder, 453,847 bytes. This builds the list helper. The other controls use the existing 3.1 kit. |
| `rtc` | The SE's saved preferences. In the emulated System 7.0.1 Memory control panel, set the disk cache to 192 KiB. Close the panel and exit the emulator. Copy the 256-byte `nvram/macse/rtc` file into the kit. |

Use the [CD icon preparation](../../README.md#recover-the-earlier-cd-icon-position). Set `MPW_CD_SHELL` to the kit's absolute Linux path. The example assumes that the Plus kit is in `local/plus` and the new SE kit is in `/opt/trail-cd`. Use a fresh output directory.

```bat
mingw32-make -f MAKEFILE prepare TARGET=mac MPW_SOUND=1 MPW_PLUS=local/plus MAC_ICONS=1
mingw32-make -f MAKEFILE TARGET=mac PREPARED=1 MPW_SOUND=1 MPW_PLUS=local/plus MPW_CD_SHELL=/opt/trail-cd PERIOD_OUT=local/cd-se
mingw32-make -f MAKEFILE verify TARGET=mac PERIOD_OUT=local/cd-se
```

With the Plus sound edit the verifier should still report a mismatch. The [byte comparison](../../../../docs/decompilation-metrics.md#how-did-the-cd-header-match) explains the five remaining bytes. Changed tools, source files or disk settings can also change the unused header bytes. Check the MPW worksheet in `SE.log` for build errors. The original application stays off the emulated disk.

## Save the CD on a Macintosh IIci

The CD file contains two numbers that depend on what was running when the last sound was removed. One locates the editor’s resource map in memory. The other records which open file the Mac was editing. Use this optional desktop setup to reproduce both. We [measured the settings](../../../../docs/decompilation-metrics.md#opening-the-cd-on-a-macintosh-iici) against the 1997 disc. We do not know the original developer's desktop configuration.

Keep the CD kit above, including the SE's saved settings. The SE still assembles, links and packages the game. The Plus kit supplies the sound tools and the disc supplies the sounds. With `MPW_IICI` set, the final edit runs on a separate System 7.1 desktop. The [controller](editor.lua) uses only the emulated keyboard and mouse.

The [setup script](editor.sh) creates a fresh desktop disk each time. The game stays inside a closed Applications folder. The controller reaches it through the editor's Open dialog. Displaying this folder in Finder can change the icon position saved in the game.

### Prepare the editor kit

Use a separate private directory such as `/opt/trail-iici`. The test used US System 7.1 from ETO 13. Use hfsutils in WSL, including `hrename`. Preserve both forks of the Mac files by copying them in MacBinary format with `hcopy -m`.

| File in the IIci kit | What to supply |
| --- | --- |
| `System.bin`, `Finder.bin` | System and Finder from the Install disk's System Folder. For example, with the disk mounted, use `hcopy -m ':System Folder:System' System.bin` and repeat for Finder. |
| `fonts/` | Nine font suitcases from the System 7.1 disks. Use the names `Chicago.bin`, `Courier.bin`, `Geneva.bin`, `Helvetica.bin`, `Monaco.bin`, `New York.bin`, `Palatino.bin`, `Symbol.bin` and `Times.bin`. |
| `maciici.zip` | Your Macintosh IIci ROM archive for MAME 0.242. |
| `rtc` | Boot a Macintosh IIci with 16 MiB, 32-bit addressing and built-in video at 640 × 480. In the Monitors control panel, hold Option and click Options. Set the maximum to 16 colors, restart, then exit MAME and copy the 256-byte `nvram/maciici/rtc`. This setting controls how much memory is reserved for video. |
| `transfer`, `shell` | The Linux utilities from [setup.sh](setup.sh). Use the versions with `putcd` in `transfer` and `getedited` in `shell`. |
| `Editor.bin` | The private copy of PSoundApp described below. |

On a System 7.1 work disk named `Macintosh HD`, place an unmodified PSoundApp 1.1b3 at the top level. Use the CD kit's MPW Shell and Rez in a folder named `Workbench`. Copy [Preferences.r](Preferences.r) into the current MPW directory as text with Mac line endings. In the MPW worksheet, run the following command.

```text
Rez -t APPL -c SAPP -o "{ShellDirectory}PSoundApp" Preferences.r
```

This makes a second editor with two System 7.1 memory preferences. The editor's original 77 resources stay intact. Exit the emulator before mounting its disk for export. Use `hcopy -m ':Workbench:PSoundApp' Editor.bin` from the kit directory. Keep the original editor in the Plus kit.

### Build and check a CD

Start with a fresh output folder. For a different CD, pass the same `MAC_FORK` to all three commands and prepare a separate `ASSET_DIR` for that disc.

```bat
mingw32-make -f MAKEFILE prepare TARGET=mac MPW_SOUND=1 MPW_PLUS=local/plus MAC_ICONS=1
mingw32-make -f MAKEFILE TARGET=mac PREPARED=1 MPW_SOUND=1 MPW_PLUS=local/plus MPW_CD_SHELL=/opt/trail-cd MPW_IICI=/opt/trail-iici PERIOD_OUT=local/cd-iici
mingw32-make -f MAKEFILE verify TARGET=mac PERIOD_OUT=local/cd-iici
```

Check `SE.log` for MPW errors and `Editor.log` for a normal editor exit. Only the final comparison establishes whether the entire file matches.
