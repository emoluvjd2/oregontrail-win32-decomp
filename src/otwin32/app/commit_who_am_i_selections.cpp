// Transfer the party names and selected occupation from the Who Am I dialog.
#include "../trail/usergame.h"
#include <windows.h>
#include "whoami.h"
#include <string.h>

#pragma optimize("s", off)
#pragma optimize("t", on)
#pragma intrinsic(strcmp, strcpy, strlen)

static char kMinimumLeaderName[] = "A";

// WHOAMI.CPP, lines 224-260.
// Skip leading spaces and pack nonempty companion names after the leader.
// Clear unused slots and set their health code to 15 before applying the
// selected occupation.
void GetWhoAmIInfo(HWND hDlg)
{
    char name[15];
    char* namePtr;
    int i;
    int j;

    GetWindowTextA(GetDlgItem(hDlg, kLeaderName), name, sizeof(name));
    namePtr = name;
    while (*namePtr == ' ') {
        ++namePtr;
    }
    if (strcmp(namePtr, kMinimumLeaderName) < 0) {
        strcpy(name, "");
        SetWindowTextA(GetDlgItem(hDlg, kLeaderName), name);
    }
    strncpy(CUserGame::usergame->name[0], namePtr, sizeof(name));

    i = 1;
    j = 1;
    while (i < 5) {
        GetWindowTextA(GetDlgItem(hDlg, kLeaderName + i), name, sizeof(name));
        namePtr = name;
        while (*namePtr == ' ') {
            ++namePtr;
        }
        if (strlen(namePtr)) {
            strncpy(CUserGame::usergame->name[static_cast<short>(j)],
                    namePtr, sizeof(name));
            ++j;
        }
        ++i;
    }

    while (j < 5) {
        strncpy(CUserGame::usergame->name[static_cast<short>(j)],
                "", sizeof(name));
        CUserGame::usergame->SetHealthCondition(j, 15);
        ++j;
    }

    for (i = 0; i < 8; ++i) {
        if (SendMessageA(GetDlgItem(hDlg, kFirstOccupation + i), BM_GETCHECK, 0, 0)) {
            CUserGame::usergame->InitOccupation(i);
        }
    }
}

#pragma optimize("", on)
