@echo off
rem A separate segment keeps each module's code and public names together.
rem All modules use the same 386 processor setting as the IDE project.
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCINTRO_TEXT INTRO.CPP >INTRO.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCABOUT_TEXT ABOUT.CPP >ABOUT.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCUSERGAME_TEXT USERGAME.CPP >USERGAME.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCLANDMARK_TEXT LANDMARK.CPP >LANDMARK.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCUSERMSG_TEXT USERMSG.CPP >USERMSG.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCRNDEVENT_TEXT RNDEVENT.CPP >RNDEVENT.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCGENDLG_TEXT GENDLG.CPP >GENDLG.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCMCIWRAP_TEXT MCIWRAP.CPP >MCIWRAP.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCOTCTRL_TEXT OTCTRL.CPP >OTCTRL.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCLEGENDS_TEXT LEGENDS.CPP >LEGENDS.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCTITLE_TEXT TITLE.CPP >TITLE.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCWELCOME_TEXT WELCOME.CPP >WELCOME.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCWHOAMI_TEXT WHOAMI.CPP >WHOAMI.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCSTRTDATE_TEXT STRTDATE.CPP >STRTDATE.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCSTORE_TEXT STORE.CPP >STORE.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCLOG_TEXT LOG.CPP >LOG.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCTRVBOX_TEXT TRVBOX.CPP >TRVBOX.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCTRDMODEL_TEXT TRDMODEL.CPP >TRDMODEL.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCTRADE_TEXT TRADE.CPP >TRADE.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCTRVDLG_TEXT TRVDLG.CPP >TRVDLG.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCGB_TEXT GB.CPP >GB.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCRIVMODEL_TEXT RIVMODEL.CPP >RIVMODEL.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCRIVER_TEXT RIVER.CPP >RIVER.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCGRAVES_TEXT GRAVES.CPP >GRAVES.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCTRAVEL_TEXT TRAVEL.CPP >TRAVEL.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCANIMATE_TEXT ANIMATE.CPP >ANIMATE.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCHUNTING_TEXT HUNTING.CPP >HUNTING.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCRAFTING_TEXT RAFTING.CPP >RAFTING.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCDEATH_TEXT DEATH.CPP >DEATH.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCWILLVALL_TEXT WILLVALL.CPP >WILLVALL.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCSCORE_TEXT SCORE.CPP >SCORE.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCLOADSAVE_TEXT LOADSAVE.CPP >LOADSAVE.txt
if errorlevel 1 goto failed
bcc -c -a- -ml -v -R -IC:\BORLANDC\INCLUDE -W -3 -O- -zCOREGON_TEXT OREGON.CPP >OREGON.txt
if errorlevel 1 goto failed
echo ok>compile.ok
:failed
