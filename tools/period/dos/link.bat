@echo off
rem DOS_RUN runs the original DOS tools. They see this folder as drive C.
rem Assemble the private interfaces as supplied. The reconstructed
rem MIDPAK source includes MIDSTART.INC for the driver and bank call.
if not exist digplay.asm goto music
"%DOS_RUN%" TASM.EXE /ml /DLOADABLE_DRIVERS=1 digplay.asm >compile.txt || exit /b 1
:music
if not exist midpak.asm goto objects
"%DOS_RUN%" TASM.EXE /ml /DLOADABLE_DRIVERS=1 midpak.asm >>compile.txt || exit /b 1

:objects
rem A missing library leaves unresolved symbols for TLINK to report.
echo /c /m /s c0l+>link.rsp
if exist digplay.obj echo digplay+>>link.rsp
if exist midpak.obj echo midpak+>>link.rsp
if exist doscalls.obj echo doscalls+>>link.rsp
echo main critical+>>link.rsp
rem /o applies to one object. The disk's overlay directory gives the order.
echo /o startup /o video /o splash /o title /o button /o memory+>>link.rsp
echo /o hunt /o options /o list /o legends+>>link.rsp
if not "%1"=="dosdemo" echo /o raft+>>link.rsp
echo /o anim /o dialog /o field /o label /o play /o pace /o day+>>link.rsp
echo /o warning /o river /o rations /o trade /o rest /o talk+>>link.rsp
echo /o party /o status /o store /o events /o map /o journal+>>link.rsp
if not "%1"=="dosdemo" echo /o valley+>>link.rsp
echo /o cross+>>link.rsp
if not "%1"=="dosdemo" echo /o score+>>link.rsp
echo /o guide /o intro /o route /o broken /o image /o sound+>>link.rsp
echo /o savegame /o exitdlg+>>link.rsp
if not "%1"=="dosdemo" echo /o picker+>>link.rsp
echo /o config /o product+>>link.rsp
if "%1"=="dos301" echo /o sprite+>>link.rsp
rem The retail CD was linked under the shorter name OT. TLINK keeps
rem the name and can also retain the start of the map filename.
set game=oregon
if "%1"=="dos301" set game=ot
echo ,%game%.exe,%game%.map,+>>link.rsp
rem Genus examples put the kernel first. The remaining order follows
rem the groups of calls in the game's resident segments.
if exist gx_cl.lib echo gx_cl+>>link.rsp
if exist gr_cl.lib echo gr_cl+>>link.rsp
if exist pcx_cl.lib echo pcx_cl+>>link.rsp
if exist fx_cl.lib echo fx_cl+>>link.rsp
if exist tx_cl.lib echo tx_cl+>>link.rsp
echo overlay cl>>link.rsp
rem TLINK writes this date into the overlay directory. It can leave a partial
rem file after an error, so only a successful link becomes linked.bin.
set DOS_DATE=%2
"%DOS_RUN%" TLINK.EXE @link.rsp >link.txt || exit /b 1
if not exist %game%.exe exit /b 1
ren %game%.exe linked.bin
