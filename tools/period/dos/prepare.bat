@echo off
rem DOS_RUN runs the original DOS tools. They see this folder as drive C.
"%DOS_RUN%" BCC.EXE -c -ml -Iinclude -O2 text.c >compile.txt || exit /b 1
"%DOS_RUN%" TLINK.EXE /x lib\c0l.obj text.obj,text.exe,,lib\cl.lib >>compile.txt || exit /b 1
"%DOS_RUN%" TEXT.EXE %1 >>compile.txt || exit /b 1
