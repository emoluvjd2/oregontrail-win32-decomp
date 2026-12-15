// LEGENDS.CPP, lines 34-338 in the Win16 debug records.
#define WINVER 0x030a
#include <windows.h>
#include "main.h"
#include <string.h>
#include <stdlib.h>

#include "oregon.h"
#include "application_messages.h"
#include "legends.h"

#pragma intrinsic(memcpy, memset, strcmp, strlen)

const int ID_SCORE_LIST = 500;

// Load uses persistent keys. Save formats its own local buffers.
char LegendList::iniSectionName[] = "List of Legends";
char LegendList::iniEntryName[] = "legend ";

#pragma optimize("s", off)
#pragma optimize("t", on)

int LegendList::AddScore(const char* name, long newScore)
{
    const char* scoreText = entries[0].score;
    int isHighScore = 0;
    int scoreLoc = 0;
    int j;

    do {
        long score = atol(scoreText);
        if (newScore > score) {
            isHighScore = 1;
        } else {
            scoreText += sizeof(LegendEntry);
            ++scoreLoc;
        }
    } while (scoreLoc < numLegends && isHighScore == 0);

    // Keep the original threshold for an unranked score.
    if (numLegends < 9) {
        isHighScore = 1;
    }

    if (isHighScore != 0) {
        if (numLegends == 10) {
            Delete(numLegends - 1);
        }

        j = ++numLegends;
        --j;
        while (j > scoreLoc) {
            entries[j] = entries[j - 1];
            --j;
        }

        memset(&entries[scoreLoc], 0, sizeof(LegendEntry));
        wsprintfA(entries[scoreLoc].name, "%-20s", name);
        wsprintfA(entries[scoreLoc].score, "%10d", (int)newScore);
        Save();
    }

    return isHighScore;
}

// Close the gap left by the removed score and clear the last slot.
void LegendList::Delete(int indx)
{
    int i;
    if (indx >= numLegends) {
        return;
    }
    for (i = indx; i < numLegends - 1; ++i) {
        entries[i] = entries[i + 1];
    }
    memset(&entries[numLegends - 1], 0, sizeof(LegendEntry));
    --numLegends;
}

LegendList::LegendList()
{
    // Load or Restore supplies the count.
    memset(entries, 0, sizeof(entries));
}


// Read up to ten scores from the INI file. If the count is missing,
// restore the original list and save it as the initial set of scores.
int LegendList::Load()
{
    const char* defaultNum = "no";
    int retval = 1;
    char numLegendsStr[3];
    LegendEntry* entry;
    int i;

    GetPrivateProfileStringA(
        iniSectionName,
        "number",
        defaultNum,
        numLegendsStr,
        3,
        Main::iniFileName);

    if (strcmp(numLegendsStr, defaultNum) == 0) {
        Restore();
        Save();
    } else {
        numLegends = atoi(numLegendsStr);
        if (numLegends > 10) {
            numLegends = 10;
        }

        i = 0;
        if (numLegends > 0) {
            entry = entries;
            do {
                _itoa(i, iniEntryName + 6, 10);
                if (GetPrivateProfileStringA(
                        iniSectionName,
                        iniEntryName,
                        "error",
                        entry->name,
                        sizeof(LegendEntry),
                        Main::iniFileName) == 0) {
                    retval = 0;
                }
                ++entry;
                ++i;
            } while (i < numLegends);
        }
    }

    return retval;
}

int LegendList::Restore()
{
    // The resource holds ten complete name/score pairs, without a count.
    HRSRC hResource = FindResourceA(
        Main::hInstance, MAKEINTRESOURCE(1111), MAKEINTRESOURCE(2004));
    HGLOBAL hGlobal = LoadResource(Main::hInstance, hResource);
    if (hResource != 0 && hGlobal != 0) {
        memcpy(entries, LockResource(hGlobal), sizeof(entries));
        numLegends = 10;
        FreeResource(hGlobal);
        return 1;
    }
    return 0;
}

// Write the count and one INI entry per rank. The first 20 characters
// hold the padded name and the next ten hold the score.
void LegendList::Save()
{
    LegendEntry* entry;
    int i;
    char entryName[8];
    char str[31];
    char sectionName[16];

    memcpy(sectionName, "List of Legends", sizeof(sectionName));
    memcpy(entryName, "legend ", sizeof(entryName));
    memcpy(str, OT_TEXT_LEGEND_COLUMNS, 31);

    _itoa(numLegends, str, 10);
    WritePrivateProfileStringA(
        sectionName,
        "number",
        str,
        Main::iniFileName);

    i = 0;
    if (numLegends > i) {
        entry = entries;
        do {
            _itoa(i, entryName + 6, 10);
            memset(str, 0, 30);
            strncpy(str, entry->name, 20);
            ++entry;
            strncat(str, entry[-1].score, 10);
            WritePrivateProfileStringA(
                sectionName,
                entryName,
                str,
                Main::iniFileName);
            ++i;
        } while (i < numLegends);
    }
}

// Draw a left-aligned name and right-aligned score in the row colors.
// Enable Remove only while the list has a selection.
void DrawLegendItem(HWND hDlg, DRAWITEMSTRUCT* di)
{
    LegendList* legendList;
    COLORREF oldText;
    COLORREF oldBack;
    COLORREF newBack;
    HBRUSH hBrush;

    legendList = (LegendList*)GetWindowLongA(hDlg, DWL_USER);
    if (legendList == 0) {
        return;
    }

    oldText = GetTextColor(di->hDC);
    newBack = GetBkColor(di->hDC);
    oldBack = newBack;
    if (di->itemState & ODS_SELECTED) {
        SetTextColor(di->hDC, GetSysColor(COLOR_HIGHLIGHTTEXT));
        newBack = GetSysColor(COLOR_HIGHLIGHT);
        SetBkColor(di->hDC, newBack);
    }

    hBrush = CreateSolidBrush(newBack);
    FillRect(di->hDC, &di->rcItem, hBrush);
    DeleteObject(hBrush);

    if (strlen(legendList->entries[di->itemID].name) < 20) {
        DrawTextA(di->hDC, legendList->entries[di->itemID].name, -1, &di->rcItem, DT_LEFT);
    } else {
        DrawTextA(di->hDC, legendList->entries[di->itemID].name, 20, &di->rcItem, DT_LEFT);
    }
    if (strlen(legendList->entries[di->itemID].score) < 10) {
        DrawTextA(di->hDC, legendList->entries[di->itemID].score, -1, &di->rcItem, DT_RIGHT);
    } else {
        DrawTextA(di->hDC, legendList->entries[di->itemID].score, 10, &di->rcItem, DT_RIGHT);
    }

    SetTextColor(di->hDC, oldText);
    SetBkColor(di->hDC, oldBack);
    EnableWindow(
        GetDlgItem(hDlg, BTN_REMOVE),
        SendMessageA(di->hwndItem, LB_GETSELCOUNT, 0, 0) > 0);
}

// Keep the scores in the dialog's LegendList. The list box holds empty
// rows that DrawLegendItem fills by index, with room for ten text lines.
void InitLegendDlg(HWND hDlg)
{
    RECT dlgRect;
    RECT parentRect;
    POINT centerPt;
    TEXTMETRIC tm;
    LegendList* legendList;
    HDC hDC;
    int i;

    GetWindowRect(hDlg, &dlgRect);
    GetClientRect(GetParent(hDlg), &parentRect);
    centerPt.x = parentRect.left +
        (parentRect.right - parentRect.left) / 2;
    centerPt.y = parentRect.top +
        (parentRect.bottom - parentRect.top) / 2;
    ClientToScreen(GetParent(hDlg), &centerPt);
    SetWindowPos(
        hDlg,
        0,
        centerPt.x + (dlgRect.left - dlgRect.right) / 2,
        centerPt.y + (dlgRect.top - dlgRect.bottom) / 2,
        dlgRect.right - dlgRect.left,
        dlgRect.bottom - dlgRect.top,
        SWP_NOZORDER);

    legendList = new LegendList;
    if (legendList != 0) {
        legendList->Load();
    } else {
        MessageBoxA(
            GetParent(hDlg),
            OT_TEXT_LEGEND_ALLOC,
            "",
            0);
    }
    SetWindowLongA(hDlg, DWL_USER, (long)legendList);

    hDC = GetDC(hDlg);
    GetTextMetricsA(hDC, &tm);
    ReleaseDC(hDlg, hDC);
    SIZE listSize;
    listSize.cx = (dlgRect.right - dlgRect.left) -
        2 * (10 + GetSystemMetrics(SM_CXDLGFRAME));
    listSize.cy = 10 * tm.tmHeight;
    HWND hListBox = CreateWindowExA(
        0,
        "LISTBOX",
        "",
        WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_OWNERDRAWFIXED | LBS_MULTIPLESEL,
        10,
        10,
        listSize.cx,
        listSize.cy,
        hDlg,
        (HMENU)ID_SCORE_LIST,
        Main::hInstance,
        0);

    for (i = 0; i < legendList->numLegends; ++i) {
        SendMessageA(hListBox, LB_ADDSTRING, 0, 0);
    }
}

// Edit a temporary copy of the scores. Each deletion shifts the remaining
// selected rows down one index. Only OK saves and refreshes the parent.
BOOL CALLBACK LegendDlgProc(
    HWND hDlg,
    UINT iMsg,
    WPARAM wParam,
    LPARAM lParam)
{
    HWND hListBox;
    LegendList* legendList;
    int selected[10];
    int numSelected;
    int j;

    switch (iMsg) {
    case WM_INITDIALOG:
        InitLegendDlg(hDlg);
        return 1;

    case WM_DRAWITEM:
        DrawLegendItem(hDlg, (DRAWITEMSTRUCT*)lParam);
        return 1;

    case WM_COMMAND:
        legendList = (LegendList*)GetWindowLongA(hDlg, DWL_USER);
        switch (LOWORD(wParam)) {
        case BTN_OK:
            legendList->Save();
            delete legendList;
            SendMessageA(GetParent(hDlg), OTM_REFRESH_LEGENDS, 0, 0);
            EndDialog(hDlg, 1);
            return 1;

        case BTN_CANCEL:
            delete legendList;
            EndDialog(hDlg, 1);
            return 1;

        case BTN_ORIGINAL: {
            legendList->Restore();
            hListBox = GetDlgItem(hDlg, ID_SCORE_LIST);
            SendMessageA(hListBox, LB_RESETCONTENT, 0, 0);
            for (int i = 0; i < legendList->numLegends; ++i) {
                SendMessageA(hListBox, LB_ADDSTRING, 0, 0);
            }
            return 1;
        }

        case BTN_REMOVE: {
            hListBox = GetDlgItem(hDlg, ID_SCORE_LIST);
            numSelected = (int)SendMessageA(
                hListBox,
                LB_GETSELITEMS,
                10,
                (long)selected);
            for (int i = 0; i < numSelected; ++i) {
                SendMessageA(hListBox, LB_DELETESTRING, selected[i], 0);
                legendList->Delete(selected[i]);
                for (j = i + 1; j < numSelected; ++j) {
                    --selected[j];
                }
            }
            return 1;
        }
        }
        return 1;

    case WM_CTLCOLORDLG:
        return (long)GetStockObject(WHITE_BRUSH);

    default:
        return 0;
    }
}

#pragma optimize("", on)
