@echo off
set PATH=C:\;%PATH%
set TEMP=C:\
set EDITION=
if "%1"=="dos301" set EDITION=-DCD
if "%1"=="dosdemo" set EDITION=-DDEMO
rem The entry point and DOS interrupt handler must remain resident.
bcc -c -Iinclude -ml -v- -O2 -k %EDITION% main.c >compile.txt
if errorlevel 1 goto finish
rem The interrupt handler keeps its local error number on the stack.
bcc -c -Iinclude -ml -v- -O2 -k -r- %EDITION% critical.c >>compile.txt
if errorlevel 1 goto finish
rem The game loads these modules as overlays in the large memory model.
set OPT=-c -Iinclude -ml -v- -O2 -k -Yo %EDITION%
if "%2"=="compare" set OPT=%OPT% -DDOS_C_COMPARE
bcc %OPT% events.c video.c exitdlg.c dialog.c field.c guide.c >>compile.txt
if errorlevel 1 goto finish
bcc %OPT% memory.c rest.c intro.c product.c image.c anim.c >>compile.txt
if errorlevel 1 goto finish
bcc %OPT% talk.c broken.c sound.c label.c party.c button.c >>compile.txt
if errorlevel 1 goto finish
bcc %OPT% legends.c savegame.c journal.c options.c store.c >>compile.txt
if errorlevel 1 goto finish
bcc %OPT% startup.c splash.c title.c map.c route.c config.c list.c >>compile.txt
if errorlevel 1 goto finish
bcc %OPT% day.c river.c cross.c hunt.c play.c >>compile.txt
if errorlevel 1 goto finish
rem Only the retail releases have file dialogs and ending screens.
if "%1"=="dosdemo" goto menus
bcc %OPT% valley.c score.c picker.c raft.c >>compile.txt
if errorlevel 1 goto finish
if not "%1"=="dos301" goto menus
if "%2"=="compare" goto compare
rem Use the default single pass for the sprite forward jumps.
set ASM=tasm
if exist sprtasm.exe set ASM=sprtasm
%ASM% /ml sprite.asm >>compile.txt
if errorlevel 1 goto finish
goto menus
:compare
bcc %OPT% sprite.c >>compile.txt
if errorlevel 1 goto finish
:menus
rem These modules call the library versions of string routines.
bcc %OPT% -O-i pace.c rations.c status.c trade.c warning.c >>compile.txt
if errorlevel 1 goto finish
rem The optional SDK uses case-sensitive C names. Three passes preserve
rem the original short and extended branches in the file and text code.
if not exist doscalls.asm goto done
tasm /ml /m3 doscalls.asm >>compile.txt
if errorlevel 1 goto finish
:done
echo ok>build.ok
:finish
exit
