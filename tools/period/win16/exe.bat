@echo off
rem DOS_RUN runs the original DOS tools. They see this folder as drive C.
rem A separate segment keeps each module's code and public names together.
rem All modules use the same 386 processor setting as the IDE project.
set OPT=-c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O-
for /f %%m in (modules.txt) do (
    "%DOS_RUN%" BCC.EXE %OPT% -zC%%m_TEXT %%m.CPP >%%m.txt || exit /b 1
)
"%DOS_RUN%" TLINK.EXE @link.rsp >link.txt || exit /b 1
"%DOS_RUN%" RLINK.EXE -V3.0 oregon.res oregon.exe >bind.txt || exit /b 1
