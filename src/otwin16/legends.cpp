// Rank completed journeys and save the leaders in the profile.
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <mmsystem.h>
#include "usergame.h"
#include "constants.h"
#include "landmark.h"
#include "oregon.h"
#include "legends.h"
// LEGENDS.CPP. The List of Legends dialog and its saved scores.

// Each row in the profile combines a name and a score. AddScore
// pads the name to twenty characters, then writes the score where
// the name's terminating zero was. The dialog can display either
// column by taking its address within the row.
//
// Load checks the count before reading the numbered keys. A missing
// count restores the initial list and writes it back to the profile.
// A missing row instead signals an incomplete list to the caller.
//
// Save and Load both replace the final character of iniEntryName.
// The space has to be writable even on the first visit to this dialog.

// The last space in the key holds the row number, from 0 through 9.
signed char LegendList::iniSectionName[] = "List of Legends";
signed char LegendList::iniEntryName[] = "legend ";

// Insert a qualifying score and write the new order to the INI file.
// The first strictly lower score gives the insertion point. Players
// with the same score keep their places ahead of the new entry.
// With fewer than nine entries, even the lowest score qualifies.
// The return value tells the score dialog whether the name made the list.
int LegendList::AddScore(signed char *name, long newScore)
{
    int isHighScore = 0;
    unsigned long score;
    int scoreLoc, j;

    scoreLoc = 0;
    do {
        score = atol(entries[scoreLoc].score);
        if (score < newScore)
            isHighScore = 1;
        else
            scoreLoc++;
    } while (scoreLoc < numLegends && !isHighScore);

    if (numLegends < LEGEND_MAX - 1)
    {
        isHighScore = 1;
    }
    if (isHighScore) {
        if (numLegends == LEGEND_MAX)
        {
            Delete(numLegends - 1);
        }
        numLegends++;
        for (j = numLegends - 1; j > scoreLoc; --j)
            memcpy(&entries[j], &entries[j - 1], sizeof(LegendEntry));
        memset(&entries[scoreLoc], 0, sizeof(LegendEntry));
        wsprintf(entries[scoreLoc].name, "%-20s", name);
        // The score starts immediately after the twenty-character name.
        // Formatting it replaces the terminator written by the first call.
        wsprintf(entries[scoreLoc].score, "%9d", newScore);
        Save();
    }

    return isHighScore;
}

// Remove the entry at a zero-based list box index.
// Shift the following entries toward the head of the list and clear
// the vacated slot. The caller can use this for an edit in the dialog
// or to make room for a better score before saving the new list.
void LegendList::Delete(int indx)
{
    int i;

    if (indx >= numLegends)
        return;

    for (i = indx; i < numLegends - 1; ++i)
        memcpy(&entries[i], &entries[i + 1], sizeof(LegendEntry));
    memset(&entries[numLegends - 1], 0, sizeof(LegendEntry));
    --numLegends;
}

// Load or Restore sets the count. Clear the text fields first so a
// short profile entry leaves zeroes in the rest of its score column.
LegendList::LegendList()
{
    memset(entries, 0, sizeof entries);
}

// The profile stores the count under "number" and one string per row.
// Each string spans the adjacent name and score fields of a LegendEntry.
// Keep reading after a missing row, but report the failure to the caller.
int LegendList::Load()
{
    int i;
    signed char numLegendsStr[3];
    int retval = 1;
    signed char *defaultNum = "no";

    // A missing count means the profile has no saved list yet.
    GetPrivateProfileString(iniSectionName, "number", defaultNum,
                            numLegendsStr, sizeof numLegendsStr, Main::iniFileName);
    if (strcmp(numLegendsStr, defaultNum) == 0)
    {
        Restore();
        Save();
    }
    else {
        numLegends = atoi(numLegendsStr);
        if (numLegends > LEGEND_MAX)
            numLegends = LEGEND_MAX;

        for (i = 0; i < numLegends; i++) {
            itoa(i, iniEntryName + 6, 10);
            if (!GetPrivateProfileString(iniSectionName, iniEntryName, "error",
                                         entries[i].name,
                                         sizeof *this,  // Win16 passes the whole list size.
                                         Main::iniFileName))
                retval = 0;
        }
    }

    return retval;
}

// Resource 1111 contains ten packed entries without the count. Copy them
// while the resource is locked so the dialog can edit the list after
// Windows releases the handle. Both the name and the type are numeric
// identifiers. The default list always supplies all ten positions.
// A missing resource leaves the current list alone.
int LegendList::Restore()
{
    HRSRC hResource;
    HGLOBAL hGlobal;
    void *mem;

    hResource = FindResource(Main::hInstance, MAKEINTRESOURCE(1111), MAKEINTRESOURCE(2004));
    hGlobal = LoadResource(Main::hInstance, hResource);
    if (!hResource || !hGlobal)
        return 0;
    mem = LockResource(hGlobal);
    memcpy(entries, mem, sizeof entries);
    numLegends = LEGEND_MAX;

    UnlockResource(hGlobal);
    FreeResource(hGlobal);
    return 1;
}

// Save the count before writing the rows. A shorter list can leave
// obsolete keys in the profile, which Load ignores.
// Only the first numLegends keys are active after a deletion.
void LegendList::Save()
{
    int i;
    signed char sectionName[] = "List of Legends";
    signed char entryName[] = "legend ";
    signed char str[] = OT_TEXT_LEGEND_COLUMNS;

    itoa(numLegends, str, 10);
    WritePrivateProfileString(sectionName, "number", str, Main::iniFileName);
    for (i = 0; i < numLegends; ++i) {
        itoa(i, entryName + 6, 10);
        memset(str, 0, LEGEND_NAME_LEN + LEGEND_SCORE_LEN);
        strncpy(str, entries[i].name, LEGEND_NAME_LEN);
        strncat(str, entries[i].score, LEGEND_SCORE_LEN);
        WritePrivateProfileString(sectionName, entryName, str, Main::iniFileName);
    }
}

// The score list is a child of the dialog.
// The template supplies the buttons. InitLegendDlg adds this list box.
enum { ID_SCORE_LIST = 500 };

// The list box stores one item per entry, with no string or item data.
// Its row number indexes the LegendList attached through DWL_USER.
//
// A full-width name has no terminator before the score. Supply explicit
// lengths for full columns and let DrawText find the end of shorter ones.
// Both calls use the same row rectangle, aligned to opposite edges.
void DrawLegendItem(HWND hDlg, DRAWITEMSTRUCT *di)
{
    HBRUSH hBrush;
    COLORREF oldText, oldBack, newBack;
    LegendList *legendList;

    legendList = (LegendList *)GetWindowLong(hDlg, DWL_USER);
    if (!legendList)
        return;

    // Save the caller's colors before drawing the selection highlight.
    oldText = GetTextColor(di->hDC);
    oldBack = newBack = GetBkColor(di->hDC);
    if (di->itemState & ODS_SELECTED)
    {
        SetTextColor(di->hDC, GetSysColor(COLOR_HIGHLIGHTTEXT));
        newBack = GetSysColor(COLOR_HIGHLIGHT);
        SetBkColor(di->hDC, newBack);
    }

    hBrush = CreateSolidBrush(newBack);
    FillRect(di->hDC, &di->rcItem, hBrush);
    DeleteObject(hBrush);
    if (strlen(legendList->entries[di->itemID].name) < LEGEND_NAME_LEN)
        DrawText(di->hDC, legendList->entries[di->itemID].name, -1,
                 &di->rcItem, DT_LEFT);
    else
        DrawText(di->hDC, legendList->entries[di->itemID].name, LEGEND_NAME_LEN,
                 &di->rcItem, DT_LEFT);
    if (strlen(legendList->entries[di->itemID].score) < LEGEND_SCORE_LEN)
        DrawText(di->hDC, legendList->entries[di->itemID].score, -1,
                 &di->rcItem, DT_RIGHT);
    else
        DrawText(di->hDC, legendList->entries[di->itemID].score, LEGEND_SCORE_LEN,
                 &di->rcItem, DT_RIGHT);
    SetTextColor(di->hDC, oldText);
    SetBkColor(di->hDC, oldBack);

    // Remove applies to every selected row, including those out of view.
    EnableWindow(GetDlgItem(hDlg, BTN_REMOVE),
                 SendMessage(di->hwndItem, LB_GETSELCOUNT, 0, 0) > 0);
}

// Open an editable copy of the saved list. The dialog owns the copy
// until OK or Cancel, and each owner-draw request finds it by handle.
// The list box itself needs only the number of rows and their dimensions.
void InitLegendDlg(HWND hDlg)
{
    int i;
    int listBoxWidth, listBoxHeight;
    HDC hDC;
    HWND hListBox;
    RECT dlgRect, parentRect;
    POINT centerPt;
    TEXTMETRIC tm;
    LegendList *legendList;

    // Center the entire dialog, including its border, over the client
    // area of the parent. SetWindowPos takes the result in screen pixels.
    GetWindowRect(hDlg, &dlgRect);
    GetClientRect(GetParent(hDlg), &parentRect);
    centerPt.x = CenterX(parentRect);
    centerPt.y = CenterY(parentRect);
    ClientToScreen(GetParent(hDlg), &centerPt);
    SetWindowPos(hDlg, 0,
                 centerPt.x - Width(dlgRect) / 2,
                 centerPt.y - Height(dlgRect) / 2,
                 Width(dlgRect), Height(dlgRect), SWP_NOZORDER);

    // Install the list before CreateWindow can ask for an item to be drawn.
    legendList = new LegendList;
    if (legendList)
        legendList->Load();
    else
        MessageBox(GetParent(hDlg), OT_TEXT_LEGEND_ALLOC, "", MB_OK);

    long savePtr = (long)legendList;
    SetWindowLong(hDlg, DWL_USER, savePtr);

    // Leave ten pixels on either side, excluding the dialog frame.
    // The box reserves one line of text for each possible entry.
    hDC = GetDC(hDlg);
    GetTextMetrics(hDC, &tm);
    ReleaseDC(hDlg, hDC);
    listBoxWidth = Width(dlgRect) - (20 + 2 * GetSystemMetrics(SM_CXDLGFRAME));
    listBoxHeight = LEGEND_MAX * tm.tmHeight;
    hListBox = CreateWindow("LISTBOX", "",
                            WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL |
                            LBS_OWNERDRAWFIXED | LBS_MULTIPLESEL,
                            10, 10, listBoxWidth, listBoxHeight,
                            hDlg, ID_SCORE_LIST,
                            Main::hInstance, 0);

    // WM_DRAWITEM supplies both columns by index.
    for (i = 0; i < legendList->numLegends; ++i)
        SendMessage(hListBox, LB_ADDSTRING, 0, 0);
}

// Original and Remove change only the working list. OK saves it.
// After each removal, the later selected indices must move up one
// position in both the list box and the array.
int far pascal LegendDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam)
{
    int i, j;
    LegendList *legendList;
    HWND hListBox;
    int numSelected, selected[LEGEND_MAX];

    switch (iMsg) {
    case WM_INITDIALOG:
        InitLegendDlg(hDlg);
        return TRUE;
    // List items hold no strings. Each paint looks up the current name and score by row.
    case WM_DRAWITEM:
        DrawLegendItem(hDlg, (DRAWITEMSTRUCT *)lParam);
        return TRUE;

    case WM_COMMAND:
        legendList = (LegendList *)GetWindowLong(hDlg, DWL_USER);
        switch (wParam) {
        case BTN_OK:
            legendList->Save();
            delete legendList;
            EndDialog(hDlg, TRUE);
            return TRUE;
        case BTN_CANCEL:
            delete legendList;
            EndDialog(hDlg, TRUE);
            return TRUE;
        case BTN_ORIGINAL:
            legendList->Restore();
            hListBox = GetDlgItem(hDlg, ID_SCORE_LIST);
            SendMessage(hListBox, LB_RESETCONTENT, 0, 0);  // Drop the old row count before repopulating.
            for (i = 0; i < legendList->numLegends; ++i)
                SendMessage(hListBox, LB_ADDSTRING, 0, 0);
            return TRUE;
        case BTN_REMOVE:
            hListBox = GetDlgItem(hDlg, ID_SCORE_LIST);
            numSelected = (int)SendMessage(hListBox, LB_GETSELITEMS, LEGEND_MAX,
                                           (long)selected);
            for (i = 0; i < numSelected; ++i) {  // Deleting a row shifts every later selection.
                SendMessage(hListBox, LB_DELETESTRING, selected[i], 0);
                legendList->Delete(selected[i]);
                for (j = i + 1; j < numSelected; ++j)
                    --selected[j];
            }
            return TRUE;
        }
        return TRUE;
    }
    return FALSE;
}
