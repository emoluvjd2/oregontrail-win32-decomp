@echo off
setlocal EnableExtensions EnableDelayedExpansion
rem Make brings the configured tools back into the same guided run.
if "%~1"=="configured" if defined OT_EDITION if defined OT_MAKE goto tools
echo.
echo The Oregon Trail - guided build
echo.
if not defined OT_FILE (
    echo Choose the original game EXE, a Windows game DLL or a raw Macintosh resource fork.
    call :read "Original file" || goto cancelled
    set "OT_FILE=!reply!"
)
set "candidate=!OT_FILE!"
call :identify || exit /b 2
set "OT_EDITION=!found!"
echo Found !description!  [!OT_EDITION!]
echo All builds require GNU Make for Windows ^(mingw32-make.exe^).
if "!OT_EDITION:~0,5!"=="win32" echo Tools: Visual C++ 4.0 and its original runtime.
if "!OT_EDITION:~0,5!"=="win16" echo Tools: Visual C++ 4.0, Borland C++ 3.1 and 5, and gcc from MinGW-w64.
if "!OT_EDITION:~0,3!"=="dos" echo Tools: Borland C++ 3.1 for DOS and gcc from MinGW-w64. Linking also needs the audio kit, Turbo Assembler 3.1 and Microsoft Macro Assembler 6.11c.
if "!OT_EDITION!"=="dos301" if not "!DOS_C_COMPARE!"=="1" echo The retail DOS CD also needs Turbo Assembler 3.1 for the hunting sprites.
if "!OT_EDITION:~0,3!"=="mac" echo Tools: MPW C 3.1 and 3.2.4, Asm, Rez, Link and Lib. Git for Windows runs the scripts, and gcc from MinGW-w64 compiles the simulated Mac.
if defined OT_INSPECT exit /b 0

rem Identify the file even on a new machine with no developer tools.
for %%F in (mingw32-make.exe) do set "OT_MAKE=%%~$PATH:F"
if defined OT_MAKE goto ready
echo This build also needs GNU Make for Windows. See tools\period\README.md.
set "makeDir="
call :locate makeDir "toolchains\mingw\bin" "mingw32-make.exe" "Folder containing mingw32-make.exe" || goto cancelled
for %%F in ("!makeDir!\mingw32-make.exe") do set "OT_MAKE=%%~fF"
:ready
if "%~1"=="configured" goto tools
if exist local\otwin.local.mk goto configure
if not exist a\otwin.local.mk goto tools
:configure
"!OT_MAKE!" --no-print-directory -f MAKEFILE guide
exit /b !errorlevel!

:tools
set "edition=!OT_EDITION!"
set "COMPILER="
set "CL="
set "_CL_="
set "LINK="
set "_LINK_="
set "goal=period"
set "platform=!edition:-dll=!"
if "!platform!"=="win32" goto windows
rem The other builds compile a small helper program. gcc comes with GNU Make in the MinGW package.
if not defined HOST_CC set "HOST_CC=gcc"
for %%F in ("!OT_MAKE!") do set "PATH=!PATH!;%%~dpF"
"!HOST_CC!" --version >nul 2>nul
if errorlevel 1 (
    echo This build also needs gcc from MinGW-w64. See tools\period\README.md.
    exit /b 1
)
if "!platform!"=="win16" goto windows
if "!edition:~0,3!"=="dos" goto dos
goto mac

:windows
if "!platform!"=="win32" (
    set "library=OREGON32.DLL"
    set "program=OREGON32.EXE"
) else (
    set "library=OREGONSP.DLL"
    set "program=OREGON.EXE"
)
set "OT_LIBRARY=!OT_FILE!"
if "!edition!"=="!platform!" (
    for %%F in ("!OT_FILE!") do set "candidate=%%~dpF!library!"
    if not exist "!candidate!" (
        echo The game also needs !library! from the same disc.
        call :read "Path to !library!" || goto cancelled
        set "candidate=!reply!"
    )
    call :identify || exit /b 2
    if not "!found!"=="!platform!-dll" (
        echo That file is not the matching !library!.
        exit /b 2
    )
    set "OT_LIBRARY=!candidate!"
    echo Checked !library!.
)
if "!platform!"=="win16" echo Visual C++ 4.0 builds the resource utilities. Borland builds the game.
call :locate VC4 "toolchains\vc4" "BIN\CL.EXE" "Microsoft Visual C++ 4.0 folder" || goto cancelled
if "!platform!"=="win16" goto win16
if not defined VC4_CRT if exist "!VC4!\BIN\MSVCRT40.DLL" set "VC4_CRT=!VC4!\BIN\MSVCRT40.DLL"
call :locate VC4_CRT "toolchains\runtime\MSVCRT40.DLL" - "Period MSVCRT40.DLL file" || goto cancelled
goto build

:win16
call :locate BC31_BIN "toolchains\bc31\BIN" "TLINK.EXE" "Borland C++ 3.1 BIN folder" || goto cancelled
if "!edition!"=="win16-dll" goto library
if not defined BC31_IDE set "BC31_IDE=!BC31_BIN!\BC.EXE"
call :locate BC31_IDE "toolchains\bc31\BIN\BC.EXE" - "Borland 3.1 DOS IDE file BC.EXE" || goto cancelled
if not defined BC31_INCLUDE set "BC31_INCLUDE=!BC31_BIN!\..\INCLUDE"
call :locate BC31_INCLUDE "toolchains\bc31\INCLUDE" "WINDOWS.H" "Borland 3.1 INCLUDE folder" || goto cancelled
set "COMPILER=bc31ide"
:library
if not defined BC31_LIB set "BC31_LIB=!BC31_BIN!\..\LIB"
call :locate BC31_LIB "toolchains\bc31\LIB" "CWL.LIB" "Borland 3.1 LIB folder" || goto cancelled
call :locate BC5_BIN "toolchains\bc5\BIN" "BCC.EXE" "Borland C++ 5 BIN folder" || goto cancelled
if not defined BC5_INCLUDE set "BC5_INCLUDE=!BC5_BIN!\..\INCLUDE"
call :locate BC5_INCLUDE "toolchains\bc5\INCLUDE" "DOS.H" "Borland 5 INCLUDE folder" || goto cancelled
call :emulator || goto cancelled
goto build

:dos
set "goal=objects"
if "!edition!"=="dos30" set "DOS30_EXE=!OT_FILE!"
if "!edition!"=="dos301" set "DOS301_EXE=!OT_FILE!"
if "!edition!"=="dosdemo" set "DOSDEMO_EXE=!OT_FILE!"
call :locate DOS_KIT "toolchains\bc31" "BIN\BCC.EXE" "Borland C++ 3.1 for DOS folder" || goto cancelled
call :emulator || goto cancelled
if "!edition!"=="dos301" if not "!DOS_C_COMPARE!"=="1" (
    if not defined DOS_TASM if defined DOSCALLS_KIT if exist "!DOSCALLS_KIT!\TASM.EXE" set "DOS_TASM=!DOSCALLS_KIT!\TASM.EXE"
    if not defined DOS_TASM if exist "!DOS_KIT!\BIN\TASM.EXE" set "DOS_TASM=!DOS_KIT!\BIN\TASM.EXE"
    call :locate DOS_TASM "toolchains\bc31\BIN\TASM.EXE" - "Turbo Assembler 3.1 executable (TASM.EXE)" || goto cancelled
)
rem A partial kit is useful for the command-line link diagnostic.
rem The guide links only when all of the developer files are present.
if not defined DOS_GX_KIT if exist local\genus\GX_CL.LIB set "DOS_GX_KIT=local/genus"
if not defined DOSCALLS_KIT goto modules
for %%F in (TASM.EXE PROLOGUE.MAC DOSCALLS.ASM DIGPLAY.ASM MIDPAK.ASM) do (
    if not exist "!DOSCALLS_KIT!\%%F" goto modules
)
if not defined DOS_GX_KIT (
    echo The graphics libraries are built once from src\genus and kept in local\genus.
    if not defined DOS_TASM set "DOS_TASM=!DOSCALLS_KIT!\TASM.EXE"
    if not defined DOS_TLIB if exist "!DOS_KIT!\BIN\TLIB.EXE" set "DOS_TLIB=!DOS_KIT!\BIN\TLIB.EXE"
    call :locate DOS_MASM "toolchains\masm611\ML.EXE" - "Microsoft Macro Assembler 6.11c (ML.EXE)" || goto cancelled
    call :locate DOS_TLIB "toolchains\bc31\BIN\TLIB.EXE" - "Borland librarian 3.02 (TLIB.EXE)" || goto cancelled
    "!OT_MAKE!" --no-print-directory -f tools/period/MAKEFILE genus TARGET=!edition! GENUS_OUT=local/genus || exit /b 1
    set "DOS_GX_KIT=local/genus"
)
for %%F in (GX_CL GR_CL PCX_CL FX_CL TX_CL) do (
    if not exist "!DOS_GX_KIT!\%%F.LIB" goto modules
)
set "goal=link"
echo Found the sound and graphics kits. The EXE will be compared with the original.
goto build
:modules
echo Compiling modules only. To link, set DOSCALLS_KIT as described in src\otdos\README.md.
goto build

:mac
if not defined GIT_BASH set "GIT_BASH=%ProgramFiles%\Git\bin\bash.exe"
if not exist "!GIT_BASH!" (
    echo This build also needs Git for Windows. Set GIT_BASH if it is elsewhere.
    exit /b 1
)
set "MPW_SOUND=0"
set "MPW_STATE="
set "MAC_ICONS=0"
for %%E in (MAC MAC12 MAC13) do set "%%E_HFS="
for %%E in (MAC MAC10 MAC12 MAC13) do (
    if /i "%%E"=="!edition!" set "%%E_FORK=!OT_FILE:\=/!"
)
if "!EMULATED!"=="1" (
    echo The build also writes a disk for a Macintosh emulator.
) else call :savedMac
call :locate MPW_KIT "mpw-kit" "ToolServer.rsrc" "MPW C 3.2.4, Asm and Rez kit folder" || goto cancelled
call :locate MPW_CONTROLS "mpw31-kit" "C.rsrc" "MPW C 3.1 kit folder" || goto cancelled
call :locate MPW_LIBS "mpw-libs" "Runtime323.o" "MPW runtime and interface library folder" || goto cancelled
call :locate MPW_LINK_KIT "link-kit" "Link.rsrc" "MPW Link 3.2.3 and Lib kit folder" || goto cancelled

:build
rem A new directory keeps an unfinished run from verifying an old output.
call :reserve run "local/builds/!edition!" || exit /b 1
set "ASSET_DIR=!run!/inputs"
set "PERIOD_OUT=!run!/output"
set "log=!run!/build.log"
echo.
echo Building !edition! in !run! ...
echo Compiler messages go to !log!
"!OT_MAKE!" --no-print-directory -f tools/period/MAKEFILE !goal! GUIDED=1 TARGET=!edition! PREPARED=0 PREPARE_ONLY=0 >"!log!" 2>&1
if errorlevel 1 (
    type "!log!"
    echo The build failed. See !log!
    exit /b 1
)
set "out=!PERIOD_OUT:/=\!\!platform!"
echo Output folder: !out!
if "!goal!"=="objects" (
    echo Compiled the DOS modules. No EXE was linked.
    exit /b 0
)
if "!platform:~0,3!"=="dos" (
    set "original=!OT_FILE!"
    set "candidate=!out!\OREGON.EXE"
    call :compare
    exit /b !errorlevel!
)
if "!platform:~0,3!"=="mac" goto compareMac
set "original=!OT_LIBRARY!"
set "candidate=!out!\!library!"
if "!platform!"=="win16" set "candidate=!out!\dll\!library!"
set "different=0"
call :compare || set "different=1"
if not "!platform!"=="!edition!" exit /b !different!
set "original=!OT_FILE!"
set "candidate=!out!\!program!"
if "!platform!"=="win16" set "candidate=!out!\exe\!program!"
call :compare || set "different=1"
exit /b !different!

:compareMac
if "!EMULATED!"=="1" goto emulatedMac
set "forks="
for /d %%D in ("!out!\mpw-*") do (
    if defined forks goto missingFork
    set "forks=%%D"
)
if not defined forks goto missingFork
if not exist "!forks!\Trail.rsrc" goto missingFork
if not exist "!forks!\Trail.data" goto missingFork
for %%F in ("!forks!\Trail.data") do if not "%%~zF"=="0" goto missingFork
echo Application forks: !forks!\Trail.rsrc and Trail.data
set "candidate=!forks!\Trail.rsrc"
set "original=!OT_FILE!"
call :compare
exit /b !errorlevel!

:emulatedMac
if not exist "!out!\Trail.dsk" (
    echo The build did not write !out!\Trail.dsk.
    exit /b 1
)
echo Disk for a Macintosh emulator: !out!\Trail.dsk
echo Open ToolServer on that disk on a Mac, then compare the result.
echo The steps are in tools\period\README.md.
exit /b 0

:missingFork
echo Expected one MPW output folder containing Trail.rsrc and an empty Trail.data.
exit /b 1

:compare
"%SystemRoot%\System32\fc.exe" /b "!original!" "!candidate!" >nul
if errorlevel 2 (
    echo Cannot compare !candidate!.
    exit /b 1
)
if errorlevel 1 (
    echo Built !candidate!. It differs from the original.
    exit /b 1
)
echo Byte-for-byte match: !candidate!
exit /b 0

:identify
if not exist "!candidate!" (
    echo File not found: !candidate!
    exit /b 2
)
if exist "!candidate!\*" (
    echo Choose a file inside the folder.
    exit /b 2
)
rem Do not run the supplied file or put its path in a shell pipeline.
call :reserve scratch temp || exit /b 1
set "found="
"%SystemRoot%\System32\certutil.exe" -hashfile "!candidate!" SHA256 >"!scratch!\hash.txt" 2>nul
if not errorlevel 1 (
    set "digest="
    for /f "usebackq skip=1 delims=" %%D in ("!scratch!\hash.txt") do if not defined digest set "digest=%%D"
    for /f "tokens=1,2,*" %%H in (tools\period\editions.txt) do (
        if /i "%%H"=="!digest: =!" (
            set "found=%%I"
            set "description=%%J"
        )
    )
) else echo Windows could not read the file with CertUtil.
del /q "!scratch!\hash.txt"
rd "!scratch!"
if defined found exit /b 0
echo Unrecognized file. Choose the installed game, not a setup program or disk image.
echo For Macintosh use the extracted application resource fork.
exit /b 2

:reserve
rem Two command processors started together can use the same random seed.
set "prefix=%~2"
if "%~2"=="temp" set "prefix=!TEMP!\ot-build"
for /l %%N in (1,1,10) do (
    set "folder=!prefix!-!RANDOM!-!RANDOM!"
    mkdir "!folder!" 2>nul && (
        set "%~1=!folder!"
        exit /b 0
    )
)
echo Cannot create a private directory under !prefix!.
exit /b 1

:emulator
rem EMULATED=1 runs Borland's DOS tools in DOSBox-X instead of the simulated PC.
if not "!EMULATED!"=="1" exit /b 0
call :locate DOSBOX "toolchains\dosbox-x\dosbox-x.exe" - "DOSBox-X program (dosbox-x.exe)" || exit /b 1
echo Borland's DOS tools will run in DOSBox-X. This is slower.
exit /b 0

:locate
rem Arguments are the setting, default below local/, required file and prompt.
set "location=!%~1!"
set "suffix=\%~3"
if "%~3"=="-" set "suffix="
if defined location (
    if exist "!location!!suffix!" goto located
    if /i "%~3"=="TLINK.EXE" if exist "!location!!suffix!.dos" goto located
)
for %%P in (local a) do (
    set "location=%%P\%~2"
    if exist "!location!!suffix!" goto located
    if /i "%~3"=="TLINK.EXE" if exist "!location!!suffix!.dos" goto located
)
:ask
call :read "%~4" || exit /b 1
set "location=!reply!"
if /i "%~3"=="mingw32-make.exe" for %%F in ("!location!") do if /i "%%~nxF"=="%~3" set "location=%%~dpF."
if exist "!location!!suffix!" goto located
if /i "%~3"=="TLINK.EXE" if exist "!location!!suffix!.dos" goto located
if /i "%~3"=="TLINK.EXE" if exist "!location!\BIN\TLINK.EXE.dos" (
    set "location=!location!\BIN"
    goto located
)
if /i "%~3"=="TLINK.EXE" if exist "!location!\BIN!suffix!" goto bin
if /i "%~3"=="BCC.EXE" if exist "!location!\BIN!suffix!" goto bin
echo Not found: !location!!suffix!
goto ask
:bin
set "location=!location!\BIN"
:located
if exist "!location!!suffix!\*" (
    echo Please choose a file, not a folder.
    goto ask
)
call :checkKit %~1 || goto ask
set "%~1=!location:\=/!"
echo %~4: !location!
exit /b 0

:checkKit
rem Catch incomplete compiler installations while the user can still
rem correct the folder. This checks the layout, not the tool versions.
set "required="
if "%1"=="VC4" (
    set "required=BIN\LINK.EXE INCLUDE\STDIO.H LIB\LIBC.LIB LIB\KERNEL32.LIB"
    if "!platform!"=="win32" (
        set "required=!required! BIN\CVTRES.EXE BIN\MSPDB40.DLL LIB\LIBCMT.LIB"
        if "!edition!"=="win32" set "required=!required! LIB\USER32.LIB LIB\GDI32.LIB LIB\COMDLG32.LIB LIB\WINMM.LIB LIB\OLDNAMES.LIB"
    )
)
if "%1"=="BC31_BIN" set "required=DPMI16BI.OVL DPMILOAD.EXE DPMIMEM.DLL"
if "%1"=="BC31_INCLUDE" set "required=COMMDLG.H DOS.H MMSYSTEM.H STDIO.H STDLIB.H STRING.H TIME.H"
if "%1"=="BC31_LIB" (
    set "required=IMPORT.LIB C0DL.OBJ"
    if "!edition!"=="win16" set "required=!required! C0WL.OBJ"
)
if "%1"=="BC5_BIN" set "required=RLINK.EXE RTM.EXE"
if "%1"=="DOS_KIT" set "required=BIN\TLINK.EXE BIN\DPMI16BI.OVL BIN\DPMILOAD.EXE BIN\DPMIMEM.DLL INCLUDE\SHARE.H INCLUDE\SYS\STAT.H LIB\C0L.OBJ LIB\CL.LIB"
if "%1"=="MPW_KIT" set "required=ToolServer.rsrc C.rsrc Asm.rsrc Rez.rsrc"
if "%1"=="MPW_CONTROLS" (
    set "required=Types.h Quickdraw.h Controls.h Memory.h OSUtils.h Resources.h"
    if not "!edition!"=="mac" (
        rem The diskette builds also use the MPW 3.1 compiler for the game.
        rem headers.awk combines its interfaces with later declarations.
        set "required=!required! Memory323.p Retrace323.p"
        set "required=!required! Dialogs.h DiskInit.h Errors.h Events.h Files.h Fonts.h Lists.h Menus.h OSEvents.h Palettes.h"
        set "required=!required! QDOffscreen.h Retrace.h Scrap.h SegLoad.h Sound.h TextEdit.h ToolUtils.h Windows.h"
        set "required=!required! Aliases323.h AppleEvents323.h AppleTalk323.h Desk323.h EPPC323.h Files323.h GestaltEqu323.h Lists323.h"
        set "required=!required! Memory323.h Notification323.h OSUtils323.h PPCToolBox323.h Processes323.h StandardFile323.h Traps323.h Types323.h"
        if not "!edition!"=="mac10" set "required=!required! Power323.h QDOffscreen323.h"
    )
)
if "%1"=="MPW_LIBS" (
    set "required=Interface323.o MacApp.lib Runtime310.o Interface310.o CInterface310.o"
    if not "!edition!"=="mac" set "required=!required! CRuntime310.o"
)
if "%1"=="MPW_LINK_KIT" set "required=Lib.rsrc Link.rsrc"
for %%F in (!required!) do (
    set "check=!location!\%%F"
    if "%1"=="BC31_BIN" if not exist "!check!" set "check=!check!.dos"
    if not exist "!check!" (
        echo Missing !location!\%%F. Choose a complete kit.
        exit /b 1
    )
)
exit /b 0

rem Reproduce the details that the original Mac saved in the application.
rem Without the extra files the game still builds, but those details differ.
:savedMac
if "!edition!"=="mac" goto savedCD
if not "!edition!"=="mac10" goto laterDiskette
echo An exact match also needs the diskette image and the Oregon Color file
echo from diskette 1.2 or the demo. Press Enter to build without them.
call :optional MAC10_HFS "Diskette 1.0 image" || goto ordinary
call :optional MAC10_COLOR "Resource fork of Oregon Color" || goto ordinary
goto exactMac
:laterDiskette
echo A full match also needs the diskette 1.0 image, for its copy of
echo Apple's Finder. Press Enter to build without it.
call :optional MAC10_HFS "Diskette 1.0 image" || goto ordinary
set "MAC_ICONS=1"
set "MPW_STATE=tools/period/mac/native/!edition!.txt"
echo Simulating the Mac that saved this edition. The file should match exactly.
echo Some saved memory addresses are copied from the original. See
echo tools\period\mac\native\README.md.
exit /b 0
:savedCD
for %%F in ("!OT_FILE!") do set "disc=%%~dpF"
if not exist "!disc!Oregon Data\Oregon Sound 5" (
    echo Oregon Data\Oregon Sound 5 is not beside this file. An exact match
    echo needs the resource forks of the other files on the CD.
    goto ordinary
)
set "MPW_SOUND=1"
set "MAC_ICONS=1"
:exactMac
for %%F in ("tools\period\mac\native\!edition!.txt") do set "MPW_STATE=tools/period/mac/native/%%~nxF"
echo Simulating the Mac that saved this edition. The file should match exactly.
exit /b 0
:ordinary
set "MAC10_HFS="
set "MAC10_COLOR="
echo Building without the saved Mac details. The file will differ from the original.
exit /b 0

:optional
if defined %~1 if exist "!%~1!" exit /b 0
call :read "%~2" || exit /b 1
if not exist "!reply!" (
    echo Not found: !reply!
    goto optional
)
set "%~1=!reply:\=/!"
exit /b 0

:read
set "reply="
set /p "reply=%~1: "
:clean
if not defined reply exit /b 1
set "reply=!reply:"=!"
if not defined reply exit /b 1
rem Dollar signs are Make expressions. Wildcards could select other files.
set reply | "%SystemRoot%\System32\findstr.exe" /r /c:"^reply=.*[$*?]" >nul && goto badpath
exit /b 0
:badpath
echo Use a literal path without wildcards or dollar signs.
exit /b 1
:cancelled
echo No build started.
exit /b 2
