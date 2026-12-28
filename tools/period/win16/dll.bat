@echo off
rem DOS_RUN runs the original DOS tools. They see this folder as drive C.
"%DOS_RUN%" TLINK.EXE @link.rsp >link.txt || exit /b 1
"%DOS_RUN%" RLINK.EXE -V3.0 -fe oregonsp.dll oregon.res vendor.dll >bind.txt || exit /b 1
