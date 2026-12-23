@echo off
setlocal EnableExtensions DisableDelayedExpansion
if not "%1"=="dos30" if not "%1"=="dos301" if not "%1"=="dosdemo" exit /b 2
if not "%2"=="prepare" if not "%2"=="objects" if not "%2"=="link" exit /b 2
set "HERE=%~dp0"
set "SRC=%CD%\src\otdos"
set "CLOCK="
set "LINKDATE="
set "COMPARE="
set "SPRITES="
set "FILES="
if "%DOS_C_COMPARE%"=="1" set "COMPARE=compare"
set "RETAIL=1"
if "%1"=="dosdemo" set "RETAIL="
for %%i in ("%DOS_KIT%") do set "KIT=%%~fi"
for %%i in ("%DOSBOX%") do set "DOS=%%~fi"
for %%i in ("%PERIOD_OUT%\%1\%2") do set "WORK=%%~fi"
for %%i in ("%ASSET_DIR%\%1") do set "ASSETS=%%~fi"
if "%2"=="prepare" for %%i in ("%DOS_ORIGINAL%") do set "ORIGINAL=%%~fi"
if not "%2"=="prepare" if defined DOSCALLS_KIT (
    for %%i in (TASM.EXE DOSCALLS.ASM PROLOGUE.MAC) do (
        if not exist "%DOSCALLS_KIT%\%%i" (
            set "MISSING=%%i"
            goto missing
        )
    )
    for %%i in ("%DOSCALLS_KIT%") do set "FILES=%%~fi"
)
if "%1"=="dos301" if "%2"=="objects" if not defined COMPARE (
    set "SPRITES=%KIT%\bin\TASM.EXE"
    if defined DOSCALLS_KIT set "SPRITES=%FILES%\TASM.EXE"
    if defined DOS_TASM for %%i in ("%DOS_TASM%") do set "SPRITES=%%~fi"
)
if defined SPRITES if not exist "%SPRITES%" (
    echo The DOS CD requires Turbo Assembler 3.1. Set DOS_TASM to the path of TASM.EXE. 1>&2
    exit /b 1
)
if "%2"=="link" (
    if defined DOS_GX_KIT for %%i in ("%DOS_GX_KIT%") do set "GX=%%~fi"
    if exist "%PERIOD_OUT%\%1\OREGON.EXE" (
        echo Choose a fresh PERIOD_OUT. A DOS executable already exists. 1>&2
        exit /b 1
    )
)
if exist "%WORK%\" (
    echo Choose a fresh PERIOD_OUT for DOS %2. 1>&2
    exit /b 1
)
mkdir "%WORK%" || exit /b 1
pushd "%WORK%" || exit /b 1
rem Each stage sees only its own folder in DOSBox-X.
for %%i in (DPMI16BI.OVL DPMILOAD.EXE DPMIMEM.DLL) do (
    copy /y "%KIT%\bin\%%i" . >nul || goto fail
)
if "%2"=="link" goto link
mkdir include\sys || goto fail
copy /y "%KIT%\bin\BCC.EXE" . >nul || goto fail
copy /y "%KIT%\include\*.h" include\ >nul || goto fail
copy /y "%KIT%\include\sys\*.h" include\sys\ >nul || goto fail
if "%2"=="objects" goto objects

rem Prepare the private strings, scores, map and cursor data from the installed EXE.
mkdir lib || goto fail
copy /y "%KIT%\bin\tlink.exe" . >nul || goto fail
for %%i in (c0l.obj cl.lib) do copy /y "%KIT%\lib\%%i" lib\ >nul || goto fail
copy /b "%ORIGINAL%" original.bin >nul || goto fail
"%SystemRoot%\system32\find.exe" /v "" <"%HERE%text.c" >text.c || goto fail
set "SCRIPT=prepare"
goto run

:objects
copy /y "%ASSETS%\ottext.h" include\ >nul || goto fail
if defined DOSCALLS_KIT (
    for %%i in (TASM.EXE DOSCALLS.ASM PROLOGUE.MAC) do (
        copy /b "%FILES%\%%i" %%i >nul || goto fail
    )
)
if defined SPRITES (
    rem Keep the SDK assembler for DOSCALLS even with a separate DOS_TASM.
    if /i not "%SPRITES%"=="%FILES%\TASM.EXE" copy /b "%SPRITES%" SPRTASM.EXE >nul || goto fail
    "%SystemRoot%\system32\find.exe" /v "" <"%SRC%\sprite.asm" >sprite.asm || goto fail
)
for %%s in ("%SRC%\*.h" "%SRC%\*.c") do (
    set "INCLUDE_FILE=1"
    if not "%1"=="dos301" if /i "%%~nxs"=="sprite.c" set "INCLUDE_FILE="
    if defined SPRITES if /i "%%~nxs"=="sprite.c" set "INCLUDE_FILE="
    if not defined RETAIL (
        for %%i in (valley.c score.c picker.c raft.c) do if /i "%%~nxs"=="%%i" set "INCLUDE_FILE="
    )
    if defined INCLUDE_FILE (
        "%SystemRoot%\system32\find.exe" /v "" <"%%s" >"%%~nxs" || goto fail
    )
)
set "SCRIPT=compile"
goto run

:link
rem Only pass a numeric date into DOSBox. Never execute a prepared file.
if not exist "%ASSETS%\linkdate.txt" (
    echo Run prepare for %1 again to extract the original link date. 1>&2
    goto fail
)
"%SystemRoot%\system32\findstr.exe" /r /x "[0-9][0-9]/[0-9][0-9]/[0-9][0-9][0-9][0-9]" "%ASSETS%\linkdate.txt" >linkdate.txt || goto fail
set /p "LINKDATE="<linkdate.txt
if not defined LINKDATE goto fail
rem Set the date inside DOSBox-X only. TLINK writes it into the overlay directory.
set CLOCK=-c "date %LINKDATE%"
if not exist ..\objects\build.ok goto fail
copy /b ..\objects\*.obj .\ >nul || goto fail
copy /b "%KIT%\bin\TLINK.EXE" . >nul || goto fail
for %%i in (C0L.OBJ OVERLAY.LIB CL.LIB) do copy /b "%KIT%\lib\%%i" . >nul || goto fail
if defined DOSCALLS_KIT (
    for %%i in (TASM.EXE PROLOGUE.MAC) do copy /b "%FILES%\%%i" . >nul || goto fail
    for %%i in (DIGPLAY.ASM MIDPAK.ASM MIDPAK.INC) do if exist "%FILES%\%%i" (
        copy /b "%FILES%\%%i" . >nul || goto fail
    )
    if exist MIDPAK.ASM copy /b "%SRC%\midstart.inc" MIDSTART.INC >nul || goto fail
)
if defined DOS_GX_KIT (
    rem A partial kit lets TLINK identify the calls that still need a library.
    set "FOUND_GX="
    for %%i in (GX_CL GR_CL PCX_CL FX_CL TX_CL) do (
        if exist "%GX%\%%i.LIB" (
            copy /b "%GX%\%%i.LIB" . >nul || goto fail
            set "FOUND_GX=1"
        ) else (
            echo DOS_GX_KIT is missing %%i.LIB. Trying the available libraries.
        )
    )
    if not defined FOUND_GX (
        echo DOS_GX_KIT contains no recognized large-model Genus libraries. 1>&2
        goto fail
    )
)
set "SCRIPT=link"

:run
"%SystemRoot%\system32\find.exe" /v "" <"%HERE%%SCRIPT%.bat" >%SCRIPT%.bat || goto fail
set "SDL_VIDEODRIVER=dummy"
set "SDL_AUDIODRIVER=dummy"
"%DOS%" -silent -fastlaunch -nomenu -nogui -noautoexec -noconsole -conf "%HERE%..\win16\dosbox.conf" -c "mount c ." -c "c:" -c "config -securemode" %CLOCK% -c "%SCRIPT%.bat %1 %COMPARE%" -c "exit" >dosbox.log 2>&1
if exist compile.txt type compile.txt
if exist link.txt type link.txt
if "%2"=="link" (
    "%SystemRoot%\system32\fc.exe" /b linkdate.txt clock.txt >nul || (
        echo DOSBox-X did not report the requested link date. 1>&2
        goto fail
    )
)
if not exist build.ok goto fail
if "%2"=="link" (
    rem TLINK can leave a partial file even on error. Only a successful
    rem link in this fresh directory can supply the file for verification.
    if not exist linked.bin goto fail
    copy /b linked.bin ..\OREGON.EXE >nul || goto fail
    echo Linked %1. Use the separate verify target to check the whole file.
    popd
    exit /b 0
)
if "%2"=="prepare" (
    if not exist "%ASSETS%\" mkdir "%ASSETS%" || goto fail
    copy /y ottext.h "%ASSETS%\" >nul || goto fail
    copy /y linkdate.txt "%ASSETS%\" >nul || goto fail
) else (
    for %%i in (*.c) do if not exist %%~ni.obj goto fail
    if defined SPRITES if not exist sprite.obj goto fail
    if defined DOSCALLS_KIT if not exist doscalls.obj goto fail
    echo %1 compiled the recovered modules. No game executable has been linked.
)
popd
exit /b 0

:missing
echo DOSCALLS_KIT is missing %MISSING%. Supply the file or leave DOSCALLS_KIT empty. 1>&2
exit /b 1

:fail
echo DOS %2 failed. Check the logs in "%WORK%". 1>&2
popd
exit /b 1
