@echo off
set PATH=C:\;%PATH%
set TEMP=C:\
bcc -c -ml -Iinclude -O2 text.c >compile.txt
if errorlevel 1 goto finish
tlink /x lib\c0l.obj text.obj,text.exe,,lib\cl.lib >>compile.txt
if errorlevel 1 goto finish
text %1 >>compile.txt
if errorlevel 1 goto finish
echo ok>build.ok
:finish
exit
