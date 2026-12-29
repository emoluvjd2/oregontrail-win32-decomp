@echo off
setlocal EnableExtensions DisableDelayedExpansion
if not "%1"=="exe" if not "%1"=="dll" exit /b 2
set "HERE=%~dp0"
set "SRC=%CD%\src\otwin16"
for %%i in ("%VC4%") do set "VC=%%~fi"
for %%i in ("%BC31_BIN%") do set "BC=%%~fi"
set "IDE="
if defined BC31_IDE for %%i in ("%BC31_IDE%") do set "IDE=%%~fi"
if not defined IDE if exist "%BC%\BC.EXE" set "IDE=%BC%\BC.EXE"
if /i "%COMPILER%"=="bc31" set "IDE="
if /i "%COMPILER%"=="bc31ide" if not defined IDE set "IDE=%BC%\BC.EXE"
for %%i in ("%BC31_LIB%") do set "SDKLIB=%%~fi"
for %%i in ("%BC31_INCLUDE%") do set "SDKINC=%%~fi"
for %%i in ("%BC5_BIN%") do set "BC5=%%~fi"
for %%i in ("%BC5_INCLUDE%") do set "INC5=%%~fi"
rem DOS_RUN is the small program that runs Borland's DOS tools on Windows.
for %%i in ("%DOS_RUN%") do set "DOS_RUN=%%~fi"
rem With EMULATED=1 that program starts DOSBox-X, which DOSBOX names.
if defined DOSBOX for %%i in ("%DOSBOX%") do set "DOSBOX=%%~fi"
for %%i in ("%ASSET_DIR%\win16") do set "ASSETS=%%~fi"
if "%1"=="dll" if not exist "%ASSETS%\library.res" goto inputs
if "%1"=="exe" (
    if not exist "%ASSETS%\game.res" goto inputs
    if not exist "%ASSETS%\text\" goto inputs
)
for %%i in ("%PERIOD_OUT%\win16\%1") do set "WORK=%%~fi"
if not exist "%WORK%" mkdir "%WORK%"
pushd "%WORK%" || exit /b 1
set "PATH=%VC%\BIN;%PATH%"
set "INCLUDE="
set "LIB="
copy /y "%SDKLIB%\CWL.LIB" . >nul || goto fail
copy /y "%SDKLIB%\IMPORT.LIB" . >nul || goto fail
copy /y "%BC5%\RLINK.EXE" . >nul || goto fail
copy /y "%BC5%\RTM.EXE" . >nul || goto fail
set "TOOLS=DPMI16BI.OVL DPMILOAD.EXE DPMIMEM.DLL"
if "%1"=="dll" set "TOOLS=%TOOLS% TLINK.EXE"
if "%1"=="exe" if not defined IDE set "TOOLS=%TOOLS% TLINK.EXE"
for %%i in (%TOOLS%) do (
    if exist "%BC%\%%i" (
        copy /y "%BC%\%%i" . >nul || goto fail
    ) else (
        copy /y "%BC%\%%i.dos" "%%i" >nul || goto fail
    )
)
if "%1"=="exe" goto exe

rem The BC5 C compiler runs directly under Windows. Stage short source
rem names so TLINK 5.1 can read the object headers. This linker writes
rem the original NE version. RLINK then binds the 522 resource entries.
copy /b /y "%ASSETS%\library.res" oregon.res >nul || goto fail
copy /y "%SDKLIB%\C0DL.OBJ" . >nul || goto fail
"%SystemRoot%\system32\find.exe" /v "" <"%HERE%oregonsp.def" >oregon.def || goto fail
set "BCC=%BC5%\BCC.EXE"
for %%s in (oregonsp.c atexit.h atexit.c exit.c fileless.c ioinit.c wep.c) do copy /y "%SRC%\%%s" . >nul || goto fail
set "OPT=-c -a2 -ml -zC_TEXT -x- -RT- -1- -tWE -O -Z"
"%BCC%" -c -a1 -ml -O- -tWD oregonsp.c || goto fail
"%BCC%" %OPT% -k- fileless.c || goto fail
"%BCC%" %OPT% -k- -DOTWIN_SPLIT_EXIT "-I%INC5%" atexit.c || goto fail
"%BCC%" %OPT% -k- -DOTWIN_SPLIT_EXIT -Fc exit.c || goto fail
"%BCC%" %OPT% -k- -zR_INIT_ -zTINITDATA ioinit.c || goto fail
"%BCC%" %OPT% -k wep.c || goto fail
goto link

:exe
set "INCLUDE=%VC%\INCLUDE"
set "LIB=%VC%\LIB"
cl /nologo /O2 /W3 "%HERE%..\messages.c" || goto fail
cl /nologo /O2 /W3 "%HERE%dates.c" || goto fail
if defined IDE (
    if not exist "%IDE%" goto noide
    copy /y "%IDE%" BC.EXE >nul || goto fail
    cl /nologo /O2 /W3 "%HERE%ide.c" || goto fail
    ide.exe "%HERE%modules.txt" || goto fail
)
set "INCLUDE="
set "LIB="
if exist oregon.exe del oregon.exe
if exist oregon.exe goto fail
copy /b /y "%ASSETS%\game.res" oregon.res >nul || goto fail
messages win16 "%ASSETS%\text" "%SRC%" source || goto fail
rem The DOS compiler expects CRLF, including in headers with inline methods.
for %%s in (source\*.cpp source\*.h) do (
    "%SystemRoot%\system32\find.exe" /v "" <"%%s" >"%%~nxs" || goto fail
)
rem The browser lists both DOS spellings of this header.
copy /y constant.h constants.h >nul || goto fail
rem The tools see this private directory as C:. Use the Borland SDK's
rem conventional directory for the includes recorded by the browser.
if not exist borlandc\include mkdir borlandc\include
copy /y "%SDKINC%\*.h" borlandc\include\ >nul || goto fail
rem Restore the recorded modification dates on the private source copies.
dates.exe "%HERE%source-dates.csv" || goto fail
copy /y "%SDKLIB%\C0WL.OBJ" . >nul || goto fail
if defined IDE goto definition
if exist "%BC%\BCC.EXE" (
    copy /y "%BC%\BCC.EXE" . >nul || goto fail
) else (
    copy /y "%BC%\BCC.EXE.dos" BCC.EXE >nul || goto fail
)
:definition
"%SystemRoot%\system32\find.exe" /v "" <"%SRC%\oregon.def" >oregon.def || goto fail
set "SCRIPT=ide"
if defined IDE goto dos
copy /y "%HERE%modules.txt" . >nul || goto fail

:link
rem TLINK expects DOS line endings even when Git checks out LF text.
"%SystemRoot%\system32\find.exe" /v "" <"%HERE%%1.rsp" >link.rsp || goto fail
set "SCRIPT=%1"
:dos
if exist oregonsp.dll del oregonsp.dll
call "%HERE%%SCRIPT%.bat" || goto fail
if "%1"=="exe" if not exist oregon.exe goto fail
if "%1"=="dll" if not exist oregonsp.dll goto fail
type link.txt
type bind.txt
popd
exit /b 0

:fail
echo Win16 %1 build failed. See the logs in "%WORK%".
popd
exit /b 1
:noide
echo Set BC31_IDE to the path of BC.EXE from Borland C++ 3.1.
goto fail
:inputs
echo Missing Win16 inputs in "%ASSETS%". Run make prepare TARGET=win16 first. 1>&2
exit /b 1
