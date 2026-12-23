@echo off
setlocal EnableExtensions DisableDelayedExpansion
rem Keep extraction separate from compilation. No source, objects or
rem executable images are stored in the prepared input directory.
set "HERE=%~dp0"
for %%i in ("%VC4%") do set "VC=%%~fi"
for %%i in ("%ASSET_DIR%\%1") do set "ASSETS=%%~fi"
for %%i in ("%PERIOD_OUT%\prepare\%1") do set "WORK=%%~fi"
if "%GUIDED%"=="1" (
    rem The guide checked both files by content. Keep their original names.
    for %%i in ("%OT_FILE%") do set "EXE=%%~fi"
    for %%i in ("%OT_LIBRARY%") do set "DLL=%%~fi"
) else if "%1"=="win32" (
    for %%i in ("%WIN32_MEDIA%") do (
        set "EXE=%%~fi\Oregon32.exe"
        set "DLL=%%~fi\OREGON32.DLL"
    )
) else (
    for %%i in ("%WIN16_MEDIA%") do (
        set "EXE=%%~fi\OREGON.EXE"
        set "DLL=%%~fi\OREGONSP.DLL"
    )
)
if not exist "%WORK%" mkdir "%WORK%" || exit /b 1
if not exist "%ASSETS%" mkdir "%ASSETS%" || exit /b 1
pushd "%WORK%" || exit /b 1
set "PATH=%VC%\BIN;%PATH%"
set "INCLUDE=%VC%\INCLUDE"
set "LIB=%VC%\LIB"
set "CL="
set "_CL_="
set "LINK="
if /i "%1"=="win16" goto win16
if /i not "%1"=="win32" goto fail
cl /nologo /W3 /O2 "%HERE%win32\resources.c" || goto fail
resources "%DLL%" "%ASSETS%\library.res" -date "%ASSETS%\library.utc" || goto fail
if /i "%2"=="dll" goto done
resources "%EXE%" "%ASSETS%\game.res" -date "%ASSETS%\game.utc" || goto fail
goto text

:win16
cl /nologo /W3 /O2 "%HERE%win16\res16.c" || goto fail
res16 "%DLL%" "%ASSETS%\library.res" || goto fail
if /i "%2"=="dll" goto done
res16 "%EXE%" "%ASSETS%\game.res" || goto fail

:text
cl /nologo /W3 /O2 "%HERE%messages.c" || goto fail
messages %1 "%EXE%" -save "%ASSETS%\text" || goto fail
:done
popd
echo Prepared private inputs in "%ASSETS%".
exit /b 0
:fail
popd
exit /b 1
