@echo off
rem DOS_RUN runs the original DOS tools. They see this folder as drive C.
"%DOS_RUN%" BC.EXE /b OREGON.PRJ >link.txt || exit /b 1
if not exist oregon.exe exit /b 1
"%DOS_RUN%" RLINK.EXE -V3.0 oregon.res oregon.exe >bind.txt || exit /b 1
