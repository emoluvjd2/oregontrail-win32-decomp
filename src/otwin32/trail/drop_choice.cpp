// TRVDLG.CPP. Validate a Drop Supplies request and apply it to the current journey.
#include <windows.h>
#include <stdlib.h>
#include "trvdlg.h"
#include "usergame.h"
#include "../app/gendlg.h"

void DropErrorMessage(unsigned int supplytype, HWND hDlg);

// TRVDLG.CPP, lines 1012-1117.
int GetDropChoice(HWND hDlg, DropInfo* dropInfo)
{
#include "drop_choice.inl"
}
