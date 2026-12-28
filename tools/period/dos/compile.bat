@echo off
rem DOS_RUN runs the original DOS tools. They see this folder as drive C.
set EDITION=
if "%1"=="dos301" set EDITION=-DCD
if "%1"=="dosdemo" set EDITION=-DDEMO
rem The entry point and DOS interrupt handler must remain resident.
"%DOS_RUN%" BCC.EXE -c -Iinclude -ml -v- -O2 -k %EDITION% main.c >compile.txt || exit /b 1
rem The interrupt handler keeps its local error number on the stack.
"%DOS_RUN%" BCC.EXE -c -Iinclude -ml -v- -O2 -k -r- %EDITION% critical.c >>compile.txt || exit /b 1
rem The game loads these modules as overlays in the large memory model.
set OPT=-c -Iinclude -ml -v- -O2 -k -Yo %EDITION%
if "%2"=="compare" set OPT=%OPT% -DDOS_C_COMPARE
"%DOS_RUN%" BCC.EXE %OPT% events.c video.c exitdlg.c dialog.c field.c guide.c >>compile.txt || exit /b 1
"%DOS_RUN%" BCC.EXE %OPT% memory.c rest.c intro.c product.c image.c anim.c >>compile.txt || exit /b 1
"%DOS_RUN%" BCC.EXE %OPT% talk.c broken.c sound.c label.c party.c button.c >>compile.txt || exit /b 1
"%DOS_RUN%" BCC.EXE %OPT% legends.c savegame.c journal.c options.c store.c >>compile.txt || exit /b 1
"%DOS_RUN%" BCC.EXE %OPT% startup.c splash.c title.c map.c route.c config.c list.c >>compile.txt || exit /b 1
"%DOS_RUN%" BCC.EXE %OPT% day.c river.c cross.c hunt.c play.c >>compile.txt || exit /b 1
rem Only the retail releases have file dialogs and ending screens.
if "%1"=="dosdemo" goto menus
"%DOS_RUN%" BCC.EXE %OPT% valley.c score.c picker.c raft.c >>compile.txt || exit /b 1
if not "%1"=="dos301" goto menus
if "%2"=="compare" goto compare
rem Use the default single pass for the sprite forward jumps.
set ASM=TASM.EXE
if exist SPRTASM.EXE set ASM=SPRTASM.EXE
"%DOS_RUN%" %ASM% /ml sprite.asm >>compile.txt || exit /b 1
goto menus
:compare
"%DOS_RUN%" BCC.EXE %OPT% sprite.c >>compile.txt || exit /b 1
:menus
rem These modules call the library versions of string routines.
"%DOS_RUN%" BCC.EXE %OPT% -O-i pace.c rations.c status.c trade.c warning.c >>compile.txt || exit /b 1
rem The optional SDK uses case-sensitive C names. Three passes preserve
rem the original short and extended branches in the file and text code.
if not exist doscalls.asm exit /b 0
"%DOS_RUN%" TASM.EXE /ml /m3 doscalls.asm >>compile.txt || exit /b 1
