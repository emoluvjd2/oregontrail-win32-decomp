@echo off
setlocal EnableExtensions DisableDelayedExpansion
if /i "%~1"=="--help" goto help
if "%~1"=="/?" goto help
set "OT_INSPECT="
if /i "%~1"=="--identify" (
    set "OT_INSPECT=1"
    shift /1
)
set "OT_FILE="
set "WAIT_ON_EXIT="
if "%~1"=="" (set "WAIT_ON_EXIT=1") else set "OT_FILE=%~f1"
rem Explorer starts a dropped file with the full path to this script.
if not defined OT_INSPECT if /i "%~0"=="%~f0" set "WAIT_ON_EXIT=1"
pushd "%~dp0" || exit /b 1
setlocal EnableDelayedExpansion
if defined OT_FILE if not "!OT_FILE:$=!"=="!OT_FILE!" (
    echo Please use a path without dollar signs.
    goto failed
)
call tools\period\guide.cmd
set "result=!errorlevel!"
goto done
:failed
set "result=1"
:done
popd
if defined WAIT_ON_EXIT pause
exit /b !result!

:help
echo BUILD.CMD [original-file]
echo BUILD.CMD --identify [original-file]
echo Select an installed EXE, a Windows game DLL or a raw Mac resource fork.
echo With no file argument, paste its path at the prompt.
exit /b 0
