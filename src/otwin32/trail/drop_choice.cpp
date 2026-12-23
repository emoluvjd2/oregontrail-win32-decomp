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
    enum { kDropClothing, kDropBullets, kDropWheels, kDropAxles, kDropTongues, kDropFood };
    BOOL retval = TRUE;
    char amount[kDropDigits + 1];
    int num;
    int item;

    GetWindowText(GetDlgItem(hDlg, kDropQuantity), amount, sizeof(amount));
    num = atoi(amount);
    item = 0;
    while (item < 6 &&
           !SendMessage(GetDlgItem(hDlg, kClothingItem + item), BM_GETCHECK, 0, 0))
        ++item;

    // Skip the oxen entry at the start of the supply names.
    switch (item) {
    case kDropClothing:
        if (num > CUserGame::usergame->GetClothing()) {
            DropErrorMessage(kDropClothing + 1, hDlg);
            retval = FALSE;
        } else {
            CUserGame::usergame->SetClothing(CUserGame::usergame->GetClothing() - num);
        }
        break;
    case kDropBullets: {
        // The last box can be partly empty. Dropping every box
        // removes the remaining rounds without going below zero.
        if (num > (CUserGame::usergame->GetBullets() + kRoundsPerBox - 1)
                  / kRoundsPerBox) {
            DropErrorMessage(kDropBullets + 1, hDlg);
            retval = FALSE;
        } else if (num == (CUserGame::usergame->GetBullets() + kRoundsPerBox - 1)
                  / kRoundsPerBox) {
            CUserGame::usergame->SetBullets(0);
        } else {
            CUserGame::usergame->SetBullets(CUserGame::usergame->GetBullets() - num * kRoundsPerBox);
        }
        break;
    }
    case kDropWheels:
        if (num > CUserGame::usergame->GetWheels()) {
            DropErrorMessage(kDropWheels + 1, hDlg);
            retval = FALSE;
        } else {
            CUserGame::usergame->SetWheels(CUserGame::usergame->GetWheels() - num);
        }
        break;
    case kDropAxles:
        if (num > CUserGame::usergame->GetAxles()) {
            DropErrorMessage(kDropAxles + 1, hDlg);
            retval = FALSE;
        } else {
            CUserGame::usergame->SetAxles(CUserGame::usergame->GetAxles() - num);
        }
        break;
    case kDropTongues:
        if (num > CUserGame::usergame->GetTongues()) {
            DropErrorMessage(kDropTongues + 1, hDlg);
            retval = FALSE;
        } else {
            CUserGame::usergame->SetTongues(CUserGame::usergame->GetTongues() - num);
        }
        break;
    case kDropFood:
        if (num > CUserGame::usergame->GetTotalFood()) {
            DropErrorMessage(kDropFood + 1, hDlg);
            retval = FALSE;
        } else {
            // Use perishable food first. The dialog reports the remaining quantity.
            int perishableFood = CUserGame::usergame->PerishableFood;
            if (perishableFood > 0) {
                if (perishableFood > num) {
                    CUserGame::usergame->SetPerishableFood(CUserGame::usergame->GetPerishableFood() - num);
                } else {
                    num -= perishableFood;
                    CUserGame::usergame->SetPerishableFood(0);
                    CUserGame::usergame->SetFood(CUserGame::usergame->GetFood() - num);
                }
            } else {
                CUserGame::usergame->SetFood(CUserGame::usergame->GetFood() - num);
            }
        }
        break;
    default:
        if (num > 0) {
            OTMessageBox(hDlg, OT_TEXT_PICK_ITEM, "", MB_OK);
            retval = FALSE;
        }
        break;
    }
    if (item >= 0 && item < 6 && num > 0)
        dropInfo->item = item + 1;
    else
        dropInfo->item = kNoDrop;
    dropInfo->qty = num;
    return retval;
}
