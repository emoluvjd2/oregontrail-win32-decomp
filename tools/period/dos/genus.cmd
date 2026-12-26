@echo off
setlocal EnableExtensions DisableDelayedExpansion
rem Build the five Genus graphics libraries from src\genus. They hold the 80
rem modules the DOS games use.
rem Usage: tools\period\dos\genus.cmd OUTPUT_FOLDER, from the repository root.
rem DOSBOX, DOS_KIT, DOS_TASM, DOS_TLIB and DOS_MASM name the tools.
if "%~1"=="" (
    echo Give a new output folder. 1>&2
    exit /b 2
)
set "HERE=%~dp0"
set "SRC=%CD%\src\genus"
set "FIND=%SystemRoot%\system32\find.exe"
set "FINDSTR=%SystemRoot%\system32\findstr.exe"
if not defined DOS_TASM set "DOS_TASM=%DOS_KIT%\BIN\TASM.EXE"
if not defined DOS_TLIB set "DOS_TLIB=%DOS_KIT%\BIN\TLIB.EXE"
for %%i in ("%~1") do set "OUT=%%~fi"
for %%i in ("%DOSBOX%") do set "DOS=%%~fi"
for %%i in ("%DOS_TASM%") do set "TASM=%%~fi"
for %%i in ("%DOS_TLIB%") do set "TLIB=%%~fi"
for %%i in ("%DOS_MASM%") do set "MASM=%%~fi"
call :need DOSBOX "%DOS%" "the DOSBox-X SDL2 executable" || exit /b 1
call :need DOS_TASM "%TASM%" "Turbo Assembler 3.1" || exit /b 1
call :need DOS_TLIB "%TLIB%" "Borland's TLIB 3.02" || exit /b 1
call :need DOS_MASM "%MASM%" "ML.EXE from Microsoft Macro Assembler 6.11c" || exit /b 1
if exist "%OUT%\*_CL.LIB" (
    echo "%OUT%" already holds Genus libraries. Choose another folder. 1>&2
    exit /b 1
)
if exist "%OUT%\work\" (
    echo "%OUT%\work" is left over from an earlier build. Remove it first. 1>&2
    exit /b 1
)
mkdir "%OUT%\work" || exit /b 1
pushd "%OUT%\work" || exit /b 1
for %%i in ("%SRC%\*.asm" "%SRC%\*.inc" "%HERE%*.rsp") do (
    "%FIND%" /v "" <"%%i" >"%%~nxi" || goto fail
)
copy /b "%TASM%" TASM.EXE >nul || goto fail
copy /b "%TLIB%" TLIB.EXE >nul || goto fail

rem Microsoft's assembler builds the Kernel modules that changed in 2.02, and
rem four others that need its order of linker records.
rem A separate command processor reports a program that Windows cannot run.
"%ComSpec%" /d /s /c ""%MASM%" /? >version.txt 2>&1"
"%FINDSTR%" /c:"Version 6.11c" version.txt >nul || (
    echo DOS_MASM is not version 6.11c. 1>&2
    goto fail
)
set "MODULES=TXSD GRDL GREQ GRPP"
for %%i in (GX*.asm) do call set "MODULES=%%MODULES%% %%~ni"
for %%i in (GXFM GXGI GXLB GXSR GXVI) do call set "MODULES=%%MODULES: %%i=%%"
for %%i in (%MODULES%) do (
    "%MASM%" /nologo /c /Fo%%i.OBJ %%i.asm >>masm.txt 2>&1 || goto fail
)

rem Turbo Assembler builds the rest. It and the librarian run in DOSBox-X.
>work.bat echo @echo off
for %%i in (*.asm) do if not exist %%~ni.OBJ >>work.bat echo tasm /m3 %%i,%%~ni.obj ^>^>tasm.txt
for %%i in (GX GR PCX FX TX) do >>work.bat echo tlib /p16 %%i_CL.LIB @%%i.rsp ^>^>tlib.txt
>>work.bat echo exit
set "SDL_VIDEODRIVER=dummy"
set "SDL_AUDIODRIVER=dummy"
"%DOS%" -silent -fastlaunch -nomenu -nogui -noautoexec -noconsole -conf "%HERE%..\win16\dosbox.conf" -c "mount c ." -c "c:" -c "config -securemode" -c "work.bat" -c "exit" >dosbox.log 2>&1
"%FINDSTR%" /c:"Turbo Assembler  Version 3.1 " tasm.txt >nul || (
    echo DOS_TASM did not run or is not version 3.1. 1>&2
    goto fail
)
for %%i in (*.asm) do if not exist %%~ni.OBJ goto fail
"%FINDSTR%" /i /c:"**Error" /c:"**Fatal" tasm.txt >nul && goto fail
rem TLIB only warns when a module is missing, so treat a warning as a failure.
"%FINDSTR%" /i "warning error" tlib.txt >nul && goto fail
for %%i in (GX GR PCX FX TX) do if not exist %%i_CL.LIB goto fail
for %%i in (GX GR PCX FX TX) do copy /b %%i_CL.LIB .. >nul || goto fail
popd
echo Built the Genus libraries in "%OUT%".
exit /b 0

:need
if exist "%~2" if not exist "%~2\*" exit /b 0
echo Set %1 to the path of %~3. 1>&2
exit /b 1

:fail
echo The Genus build failed. Check the logs in "%OUT%\work". 1>&2
popd
exit /b 1
