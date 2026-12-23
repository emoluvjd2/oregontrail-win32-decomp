@echo off
set PATH=C:\;%PATH%
set TEMP=C:\
bc /b OREGON.PRJ >link.txt
if errorlevel 1 goto finish
if not exist oregon.exe goto finish
rlink -V3.0 oregon.res oregon.exe >bind.txt
if errorlevel 1 goto finish
echo ok>build.ok
:finish
exit
