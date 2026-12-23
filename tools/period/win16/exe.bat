@echo off
set PATH=C:\;%PATH%
set TEMP=C:\
call compile.bat
if not exist compile.ok goto finish
tlink @link.rsp >link.txt
if errorlevel 1 goto finish
rlink -V3.0 oregon.res oregon.exe >bind.txt
if errorlevel 1 goto finish
echo ok>build.ok
:finish
exit
