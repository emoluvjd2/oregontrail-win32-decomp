// Control helpers for the two trail status button groups.

#define WIN32_LEAN_AND_MEAN
#include "../trail/travel.h"

void TravelClass::ChangePace(
    HWND hDlg, int oldPace, int newPace)
{
    ShowWindow(GetDlgItem(hDlg, ID_STEADY + oldPace), SW_HIDE);
    ShowWindow(GetDlgItem(hDlg, ID_STEADY + newPace), SW_SHOW);
}

void TravelClass::ChangeRations(
    HWND hDlg, int oldRations, int newRations)
{
    ShowWindow(GetDlgItem(hDlg, ID_FILLING + oldRations), SW_HIDE);
    ShowWindow(GetDlgItem(hDlg, ID_FILLING + newRations), SW_SHOW);
}
