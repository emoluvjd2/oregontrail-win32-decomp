// Win95 stores the two default filenames just before Main's static fields.
#include "main.h"

void* Main::hInstance = 0;
void* Main::hSuppInst = 0;
void* Main::hPrevInstance = 0;
void* Main::hAccelerators = 0;
int Main::nCmdShow = 0;
void* Main::hPal = 0;
void* Main::hBackBrush = 0;
void* Main::hEditBrush = 0;
void* Main::hNonModalDlg = 0;
void* Main::hNonModalChild1 = 0;
void* Main::hNonModalChild2 = 0;
void* Main::hFont = 0;
void* Main::hSmallFont = 0;
const char* Main::iniFileName = "oregon.ini";
int Main::simSpeed = 0;
int Main::huntTime = 0;
int Main::soundOn = 0;
int Main::musicOn = 0;
int Main::enableLegends = 0;
int Main::enableEpitaphs = 0;
int Main::newGameData = 0;
int Main::newLogData = 0;
int Main::working = 0;
char* Main::helpFilePath = "oregon.hlp";
int Main::cdROMversion = 0;
