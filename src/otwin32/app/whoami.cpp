// WHOAMI.CPP. Collect the party names and explain the occupation bonuses.
#include <string.h>
#include <stdlib.h>
#include <windows.h>
#include "../trail/usergame.h"
#include "main.h"
#include "whoami.h"
#include "window_rect.h"
#include "gendlg.h"
#include "application_messages.h"

const int kPartySlots = kPartyName5 - kLeaderName + 1;
const int kOccupationCount = kLastOccupation - kFirstOccupation + 1;

static char kMinimumLeaderName[] = "A";

// WHOAMI.CPP, lines 224-260.
// Skip leading spaces and pack nonempty companion names after the leader.
// The game counts living travelers when it consumes supplies. Mark each
// unused slot dead so that an empty field does not cost the party food.
void GetWhoAmIInfo(HWND hDlg)
{
    char name[sizeof(CUserGame::usergame->name[0])];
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
    while (i < kPartySlots) {
        GetWindowTextA(GetDlgItem(hDlg, kLeaderName + i), name, sizeof(name));
        namePtr = name;
        while (*namePtr == ' ') {
            ++namePtr;
        }
        if (strlen(namePtr)) {
            strncpy(CUserGame::usergame->name[(short)j],
                    namePtr, sizeof(name));
            ++j;
        }
        ++i;
    }

    // Erase any companions left over from the previous party.
    while (j < kPartySlots) {
        strncpy(CUserGame::usergame->name[(short)j],
                "", sizeof(name));
        CUserGame::usergame->SetHealthCondition(j, CUserGame::kDead);
        ++j;
    }

    for (i = 0; i < kOccupationCount; ++i) {
        if (SendMessageA(GetDlgItem(hDlg, kFirstOccupation + i), BM_GETCHECK, 0, 0)) {
            CUserGame::usergame->InitOccupation(i);
        }
    }
}

// WHOAMI.CPP, lines 269-341.
// Select the first occupation and fill in the four companion names.
// Limit all five names to 14 characters and focus the leader field.
void InitWhoAmIDlg(HWND hDlg)
{
    RECT parentRect;
    char text[100];
    int dlgXUnit;
    int dlgYUnit;
    int i;

    GetClientRect(GetParent(hDlg), &parentRect);
    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());
    POINT pt;
    const int margin = 10;
    pt.x = parentRect.left + margin;
    pt.y = parentRect.top + margin;
    SetWindowPos(
        hDlg,
        0,
        pt.x,
        pt.y,
        Width(parentRect) - 2 * margin,
        Height(parentRect) - 2 * margin,
        SWP_NOZORDER);
    GetClientRect(hDlg, &parentRect);

    for (i = kFirstLabel; i <= kLastLabel; ++i) {
        MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
    }
    for (i = 0; i < kOccupationCount; ++i) {
        MapDlgControl(hDlg, i + kFirstOccupation, dlgXUnit, dlgYUnit);
    }
    for (i = 0; i < kPartySlots; ++i) {
        MapDlgControl(hDlg, i + kLeaderName, dlgXUnit, dlgYUnit);
    }
    MapDlgControl(hDlg, kInfo, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_CANCEL, dlgXUnit, dlgYUnit);

    // The occupation labels and buttons are parallel ranges. Resource
    // 160 supplies the text for the first button.
    for (i = 0; i < kOccupationCount; ++i) {
        memset(text, 0, sizeof(text));
        LoadStringA(Main::hInstance, i + kFirstOccupationString, text, sizeof(text));
        SetWindowTextA(GetDlgItem(hDlg, i + kFirstOccupation), text);
    }

    SendMessageA(GetDlgItem(hDlg, kFirstOccupation), BM_SETCHECK, BST_CHECKED, 0);

    // Leave slot zero for the player to enter. The other four fields
    // start with the companion names already in the game record.
    for (i = 1; i < kPartySlots; ++i) {
        SetWindowTextA(GetDlgItem(hDlg, i + kLeaderName), CUserGame::usergame->GetName(i));
    }
    for (i = 0; i < kPartySlots; ++i) {
        PostMessageA(GetDlgItem(hDlg, i + kLeaderName), EM_LIMITTEXT,
                     sizeof(CUserGame::usergame->name[0]) - 1, 0);
    }

    WhoAmIDlgInfo* dlgInfo = new WhoAmIDlgInfo;
    if (dlgInfo == 0) {
        MessageBoxA(
            GetParent(hDlg),
            OT_TEXT_DIALOG_ALLOC,
            "WhoAmIDlgProc", MB_OK);
        PostQuitMessage(0);
        return;
    }

    dlgInfo->explainUp.LoadRes(Main::hInstance, kExplainUp);
    dlgInfo->explainDown.LoadRes(Main::hInstance, kExplainDown);
    dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
    dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
    dlgInfo->cancelUp.LoadRes(Main::hInstance, kCancelUp);
    dlgInfo->cancelDown.LoadRes(Main::hInstance, kCancelDown);
    dlgInfo->backDIB.LoadRes(Main::hInstance, kWhoAmIBackdrop);

    SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
    ResizeControl(hDlg, BTN_OK, dlgInfo->okUp.width, dlgInfo->okUp.height);
    ResizeControl(hDlg, kInfo, dlgInfo->explainUp.width, dlgInfo->explainUp.height);
    ResizeControl(hDlg, BTN_CANCEL, dlgInfo->cancelUp.width, dlgInfo->cancelUp.height);
    SetFocus(GetDlgItem(hDlg, kLeaderName));
}

// WHOAMI.CPP, lines 348-395.
// Frame the occupation choices and Info button using their actual bounds.
// The font metrics supply the horizontal and vertical margins.
void PaintWhoAmIDlg(HWND hDlg)
{
    HPEN hPen;
    HPEN hOldPen;
    PAINTSTRUCT ps;
    TEXTMETRICA tm;
    RECT rect;
    POINT pt;
    RECT boxRect;
    HDC hDC = BeginPaint(hDlg, &ps);
    SelectPalette(hDC, Main::hPal, 0);
    UnrealizeObject(Main::hPal);
    RealizePalette(hDC);
    WhoAmIDlgInfo* dlgInfo =
        (WhoAmIDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
    dlgInfo->backDIB.Display(hDC);

    GetClientRect(hDlg, &rect);
    GetTextMetricsA(hDC, &tm);
    // GetWindowRect returns screen coordinates. The frame is drawn in
    // the dialog, so convert each corner before adding the margins.
    GetWindowRect(GetDlgItem(hDlg, kFirstOccupation), &rect);
    pt.x = rect.left;
    pt.y = rect.top;
    ScreenToClient(hDlg, &pt);
    boxRect.left = pt.x - tm.tmMaxCharWidth / 2;
    boxRect.top = pt.y - tm.tmHeight / 4;
    GetWindowRect(GetDlgItem(hDlg, kLastOccupation), &rect);
    pt.y = rect.bottom;
    ScreenToClient(hDlg, &pt);
    boxRect.bottom = pt.y + tm.tmHeight / 4;
    GetWindowRect(GetDlgItem(hDlg, kInfo), &rect);
    pt.x = rect.right + tm.tmMaxCharWidth / 2;
    ScreenToClient(hDlg, &pt);
    boxRect.right = pt.x;

    hPen = CreatePen(PS_SOLID, 2, RGB(0, 0, 0));
    hOldPen = (HPEN)SelectObject(hDC, hPen);
    SelectObject(hDC, Main::hBackBrush);
    Rectangle(hDC, boxRect.left, boxRect.top, boxRect.right, boxRect.bottom);
    SelectObject(hDC, hOldPen);
    DeleteObject(hPen);

    // Avoid moving the focus if the user switched applications.
    if (IsChild(hDlg, GetActiveWindow()) || GetActiveWindow() == hDlg) {
        SetFocus(GetDlgItem(hDlg, kLeaderName));
    }
    EndPaint(hDlg, &ps);
}

#define kIntro            1350
#define kJobHeading       1351
#define kCashHeading      1352
#define kAdvantageHeading 1353
#define kBonusHeading     1354
#define kFirstJob         1360
#define kLastJob          1367
#define kFirstCash        1370
#define kLastCash         1377
#define kFirstAdvantage   1380
#define kLastAdvantage    1387
#define kFirstBonus       1390
#define kLastBonus        1397

// The callback owns both images. VC4 unwinds them in reverse construction order.
struct WhoAmIExDlgInfo {
    DIBObj okUp;
    DIBObj okDown;
};

// WHOAMI.CPP (Win16 14:0bb8).
BOOL CALLBACK WhoAmIExplainDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    HDC hDC;
    RECT dlgRect;
    POINT centerPt;
    RECT parentRect;
    char text[20];
    int dlgXUnit;
    int dlgYUnit;
    int i;
    int id;

    switch (iMsg) {
    case WM_DESTROY: {
        WhoAmIExDlgInfo* dlgInfo;
        dlgInfo = (WhoAmIExDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        if (dlgInfo) {
            delete dlgInfo;
        }
        PostMessageA(Main::hNonModalDlg, OTM_RESTART_TIMER, 0, 0);
        return 1;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps;
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        GetClientRect(hDlg, &dlgRect);
        FillRect(hDC, &dlgRect, Main::hBackBrush);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return 1;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_SETCURSOR:
        return SelectDialogCursor(Main::working, (HWND)wParam);

    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (LPDRAWITEMSTRUCT)lParam;
        WhoAmIExDlgInfo* dlgInfo =
            (WhoAmIExDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            if (wParam == BTN_OK) {
                dlgInfo->okUp.Display(dis->hDC);
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                if (wParam == BTN_OK) {
                    dlgInfo->okDown.Display(dis->hDC);
                }
            } else {
                if (wParam == BTN_OK) {
                    dlgInfo->okUp.Display(dis->hDC);
                }
            }
            break;
        }
        return 1;
    }

    case WM_INITDIALOG: {
        WhoAmIExDlgInfo* dlgInfo;

        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        Main::hNonModalChild1 = hDlg;
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());
        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = CenterX(parentRect);
        centerPt.y = CenterY(parentRect);
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(hDlg, 0,
            centerPt.x - Width(dlgRect) / 2,
            centerPt.y - Height(dlgRect) / 2,
            Width(dlgRect), Height(dlgRect), SWP_NOZORDER);

        // The dialog resource groups controls by column.
        for (i = kIntro; i <= kBonusHeading; ++i) {
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        }
        for (i = kFirstJob; i <= kLastJob; ++i) {
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        }
        for (i = kFirstCash; i <= kLastCash; ++i) {
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        }
        for (i = kFirstAdvantage; i <= kLastAdvantage; ++i) {
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        }
        for (i = kFirstBonus; i <= kLastBonus; ++i) {
            MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
        }
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);

        // The first amount supplies the currency symbol for the column.
        memset(text, 0, sizeof(text));
        text[0] = '$';
        itoa(1600, text + 1, 10);
        SetWindowTextA(GetDlgItem(hDlg, kFirstCash), text);
        memset(text, 0, sizeof(text));
        itoa(1200, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, kFirstCash + 1), text);
        memset(text, 0, sizeof(text));
        itoa(1200, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, kFirstCash + 2), text);
        memset(text, 0, sizeof(text));
        itoa(800, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, kFirstCash + 3), text);
        memset(text, 0, sizeof(text));
        itoa(800, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, kFirstCash + 4), text);
        memset(text, 0, sizeof(text));
        itoa(800, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, kFirstCash + 5), text);
        memset(text, 0, sizeof(text));
        itoa(400, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, kFirstCash + 6), text);
        memset(text, 0, sizeof(text));
        itoa(400, text, 10);
        SetWindowTextA(GetDlgItem(hDlg, kLastCash), text);

        dlgInfo = new WhoAmIExDlgInfo;
        if (!dlgInfo) {
            MessageBoxA(
                GetParent(hDlg),
                OT_TEXT_DIALOG_ALLOC,
                "WhoAmIDlgProc", MB_OK);
            PostQuitMessage(0);
            return 0;
        }
        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
        ResizeControl(hDlg, BTN_OK, dlgInfo->okUp.width, dlgInfo->okUp.height);
        SetFocus(GetDlgItem(hDlg, BTN_OK));
        SendMessageA(hDlg, DM_SETDEFID, BTN_OK, 0);
        return 0;
    }

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case BTN_OK:
            DestroyWindow(hDlg);
            Main::hNonModalChild1 = 0;
            break;
        }
        return 1;

    case WM_CTLCOLORSTATIC:
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        id = GetWindowLongA((HWND)lParam, GWL_ID);
        // Leave the introductory text in the smaller face.
        SelectObject(hDC, (id == kJobHeading || id == kCashHeading ||
                           id == kAdvantageHeading || id == kBonusHeading)
            ? Main::hFont : Main::hSmallFont);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, 0);
        return (LONG)Main::hBackBrush;
    }
    return 0;
}
