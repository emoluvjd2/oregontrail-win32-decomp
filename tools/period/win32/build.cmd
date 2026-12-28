@echo off
setlocal EnableExtensions DisableDelayedExpansion
rem Run from the repository root. All outputs stay in a separate working folder.
set "HERE=%~dp0"
set "ROOT=%CD%"
for %%i in ("%VC4%") do set "VC=%%~fi"
if defined VC4_CRT for %%i in ("%VC4_CRT%") do set "CRT=%%~fi"
for %%i in ("%WIN32_MEDIA%") do set "DISC=%%~fi"
for %%i in ("%ASSET_DIR%\win32") do set "ASSETS=%%~fi"
for %%i in ("%RESOURCES%") do set "RES=%%~fi"
for %%i in ("%PERIOD_OUT%\win32") do set "WORK=%%~fi"
if not exist "%VC%\BIN\CL.EXE" goto missing
if not exist "%VC%\BIN\LINK.EXE" goto missing
if /i not "%1"=="resources" (
    if not exist "%ASSETS%\library.res" goto inputs
    if not exist "%ASSETS%\library.utc" goto inputs
    if /i "%1"=="exe" (
        if not exist "%ASSETS%\game.res" goto inputs
        if not exist "%ASSETS%\game.utc" goto inputs
        if not exist "%ASSETS%\text\" goto inputs
    )
)
if not exist "%WORK%" mkdir "%WORK%" || exit /b 1
pushd "%WORK%" || exit /b 1
set "PATH=%VC%\BIN;%PATH%"
set "INCLUDE=%VC%\INCLUDE"
set "LIB=%VC%\LIB"
set "CL="
set "_CL_="
set "LINK="
set "LD=%VC%\BIN\LINK.EXE"
set "HOSTBIN=%VC%\BIN"

if /i "%1"=="resources" goto extract
rem LINK uses its host runtime's qsort for import tables. A modern Windows
rem compatibility DLL can change the ordering. Use an isolated copy of the
rem linker when the original runtime is supplied separately from the kit.
if defined VC4_CRT (
    if not exist "%CRT%" goto missingcrt
    if not exist host mkdir host || goto fail
    for %%f in (LINK.EXE CVTRES.EXE MSPDB40.DLL) do copy /y "%VC%\BIN\%%f" host\ >nul || goto fail
    if exist "%VC%\BIN\CVTRES.ERR" copy /y "%VC%\BIN\CVTRES.ERR" host\ >nul || goto fail
    copy /y "%CRT%" host\MSVCRT40.DLL >nul || goto fail
    set "LD=%WORK%\host\LINK.EXE"
    set "HOSTBIN=%WORK%\host"
) else if not exist "%VC%\BIN\MSVCRT40.DLL" (
    echo Warning: set VC4_CRT to the period MSVCRT40.DLL for reproducible import order. 1>&2
)
copy /b /y "%ASSETS%\library.res" library.res >nul || goto fail

rem Each step gets the date recorded in the original file. The launcher
rem supplies it to that tool alone. The computer's clock stays unchanged.
cl /nologo /W3 /O2 "%HERE%clock.c" || goto fail
set "RESFLAGS=/nologo /readonly /machine:IX86"
for /f "usebackq tokens=1,2" %%i in ("%ASSETS%\library.utc") do set "LINKTIME=%%i"
"%WORK%\clock.exe" "@library.res" - "%HOSTBIN%\CVTRES.EXE" %RESFLAGS% /out:library.obj library.res || goto fail
"%WORK%\clock.exe" %LINKTIME% - "%LD%" library.obj @"%HERE%dll.rsp" || goto fail
if /i "%1"=="dll" goto done
cl /nologo /W3 /O2 "%HERE%..\messages.c" || goto fail
"%WORK%\messages.exe" win32 "%ASSETS%\text" "%ROOT%\src\otwin32" src || goto fail
copy /b /y "%ASSETS%\game.res" game.res >nul || goto fail

rem Group sources by compiler switches. Only their order at link time matters.
for %%g in (plain exceptions inline game) do type nul >%%g.rsp
for /f "usebackq eol=# tokens=1,2" %%i in ("%HERE%sources.txt") do (
    if "%%j"=="" (echo src\%%i>>plain.rsp) else (echo src\%%i>>%%j.rsp)
    echo %%~ni.obj>>game.rsp
)
set "FLAGS=/nologo /c /Gd /O2"
cl %FLAGS% @plain.rsp || goto fail
cl %FLAGS% /GX @exceptions.rsp || goto fail
cl %FLAGS% /GX /Ob2 @inline.rsp || goto fail

rem CL names the C runtime and OLDNAMES.LIB in its objects. Let LINK find
rem WinMainCRTStartup and resolve the Windows imports before the CRT.
copy /y "%ROOT%\tools\period\win32\oregon.def" . >nul || goto fail
rem LINK starts the librarian itself, a second before writing the program.
for /f "usebackq tokens=1,2" %%i in ("%ASSETS%\game.utc") do (
    set "LINKTIME=%%i"
    set "EXPORTTIME=%%j"
)
"%WORK%\clock.exe" "@game.res" - "%HOSTBIN%\CVTRES.EXE" %RESFLAGS% /out:game.res.obj game.res || goto fail
"%WORK%\clock.exe" %LINKTIME% %EXPORTTIME% "%LD%" /nologo @"%HERE%exe.rsp" @game.rsp game.res.obj kernel32.lib user32.lib gdi32.lib comdlg32.lib winmm.lib || goto fail
copy /b /y OREGON.EXE OREGON32.EXE >nul || goto fail
goto done
:extract
rem The comparison workflow expects the same resources in a separate folder.
cl /nologo /W3 /O2 "%HERE%resources.c" || goto fail
for %%d in (oregon32_exe oregon32_dll) do if not exist "%RES%\%%d" mkdir "%RES%\%%d" || goto fail
resources.exe "%DISC%\Oregon32.exe" "%RES%\oregon32_exe\oregon32.res" || goto fail
resources.exe "%DISC%\OREGON32.DLL" "%RES%\oregon32_dll\oregon32_dll.res" || goto fail
popd
exit /b 0
:done
popd
echo VC4 link complete in "%WORK%".
exit /b 0
:missingcrt
echo Set VC4_CRT to the full path of the period MSVCRT40.DLL. 1>&2
:fail
popd
exit /b 1
:missing
echo Set VC4 to the Visual C++ 4.0 directory containing BIN, INCLUDE and LIB. 1>&2
exit /b 1
:inputs
echo Missing Win95 inputs in "%ASSETS%". Run make prepare TARGET=win32 first. 1>&2
exit /b 1
