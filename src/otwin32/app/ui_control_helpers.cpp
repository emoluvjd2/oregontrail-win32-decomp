// Control helpers for the two trail status button groups.

#define WIN32_LEAN_AND_MEAN
#include "../trail/travel_class.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

void TravelClass::ChangePace(
    HWND hDlg, int oldPace, int newPace)
{
    ShowWindow(GetDlgItem(hDlg, oldPace + ID_STEADY), SW_HIDE);
    ShowWindow(GetDlgItem(hDlg, newPace + ID_STEADY), SW_SHOW);
}

void TravelClass::ChangeRations(
    HWND hDlg, int oldRations, int newRations)
{
    ShowWindow(GetDlgItem(hDlg, oldRations + ID_FILLING), SW_HIDE);
    ShowWindow(GetDlgItem(hDlg, newRations + ID_FILLING), SW_SHOW);
}

#pragma optimize("", on)
