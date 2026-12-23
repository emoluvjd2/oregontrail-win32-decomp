@echo off
set PATH=C:\;%PATH%
set TEMP=C:\
tlink @link.rsp >link.txt
if errorlevel 1 goto finish
rlink -V3.0 -fe oregonsp.dll oregon.res vendor.dll >bind.txt
if errorlevel 1 goto finish
echo ok>build.ok
:finish
exit
