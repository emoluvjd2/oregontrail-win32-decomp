// SCORE.CPP. Final score at the end of the trail.
#define WINVER 0x030a
#include <stdlib.h>
#include <windows.h>
#include <string.h>
#include "../app/main.h"
#include "../app/application_messages.h"
#include "../app/gendlg.h"
#include "../app/legends.h"
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/dialog_bitmap_ids.h"
#include "usergame.h"
#include "../app/window_rect.h"

const int kSubtotal = 7023, kFinalScore = 7025;

struct ScoreDlgInfo {
    DIBObj okUp, okDown, backDIB;
};

void InitScoreDlg(HWND hDlg);

// SCORE.CPP (Win16 32:0000).
// Paint the score sheet behind its controls and draw the lines above
// the totals. OK sends the party back to the title screen.
BOOL CALLBACK ScoreDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    ScoreDlgInfo* dlgInfo;
    DRAWITEMSTRUCT* dis;

    switch (iMsg) {
    case WM_INITDIALOG: {
        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        Main::hNonModalDlg = hDlg;
        InitScoreDlg(hDlg);
        return TRUE;
    }

    case WM_DESTROY: {
        dlgInfo = (ScoreDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        if (dlgInfo != 0) {
            delete dlgInfo;
        }
        break;
    }

    case WM_SETCURSOR: {
        return SelectDialogCursor(Main::working, (HWND)wParam);
    }

    case WM_ERASEBKGND: {
        return TRUE;
    }

    case WM_CTLCOLORBTN:
    case WM_CTLCOLORSTATIC: {
        HDC hDC = (HDC)wParam;
        unsigned int id;

        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, 0);
        id = GetWindowLongA((HWND)lParam, GWL_ID);

        // The three introductory lines and final score use the larger
        // font. The itemized points and occupation bonus use the small one.
        if (iMsg == WM_CTLCOLORBTN || id == 7001 || id == 7002 || id == 7003 || id == kFinalScore) {
            SelectObject(hDC, Main::hFont);
        } else {
            SelectObject(hDC, Main::hSmallFont);
        }
        return (LONG)Main::hBackBrush;
    }

    case WM_PAINT: {
        RECT controlRect;
        POINT pt;
        PAINTSTRUCT ps;

        Main::working = 1;
        SetCursor(LoadCursorA(0, IDC_WAIT));
        HDC hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        SelectObject(hDC, Main::hFont);
        SetTextColor(hDC, 0);

        dlgInfo = (ScoreDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        dlgInfo->backDIB.Display(hDC);

        // Draw a rule just above the subtotal and another above
        // the final score. The controls give their screen positions,
        // so convert each starting point to dialog coordinates.
        SelectObject(hDC, GetStockObject(BLACK_PEN));
        GetWindowRect(GetDlgItem(hDlg, kSubtotal), &controlRect);
        pt.x = controlRect.left;
        pt.y = controlRect.top - 1;
        ScreenToClient(hDlg, &pt);
        MoveToEx(hDC, pt.x, pt.y, 0);
        LineTo(hDC, pt.x + Width(controlRect), pt.y);

        GetWindowRect(GetDlgItem(hDlg, kFinalScore), &controlRect);
        pt.x = controlRect.left;
        pt.y = controlRect.top - 1;
        ScreenToClient(hDlg, &pt);
        MoveToEx(hDC, pt.x, pt.y, 0);
        LineTo(hDC, pt.x + Width(controlRect), pt.y);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursorA(0, IDC_ARROW));
        return TRUE;
    }

    case WM_DRAWITEM: {
        dis = (LPDRAWITEMSTRUCT)lParam;

        dlgInfo = (ScoreDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);

        // Control 300 is the single button that returns to the title.
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case 300:
                dlgInfo->okUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                switch (wParam) {
                case 300:
                    dlgInfo->okDown.Display(dis->hDC);
                    break;
                }
            } else {
                switch (wParam) {
                case 300:
                    dlgInfo->okUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;
    }

    case WM_COMMAND: {
        if (LOWORD(wParam) == 300) {
            PostMessageA(GetParent(hDlg), OTM_SHOW_TITLE, 0, 0);
            EndDialog(hDlg, 0);
        }
        break;
    }

    default:
        break;
    }
    return FALSE;
}

// SCORE.CPP (Win16 32:0407).
void InitScoreDlg(HWND hDlg)
{
    LegendList legends;
    RECT parentRect;
    long points[8];
    char text[100];
    int peopleBonus;
    long totalScore;
    int i;

    GetClientRect(GetParent(hDlg), &parentRect);
    int dlgXUnit = LOWORD(GetDialogBaseUnits());
    int dlgYUnit = HIWORD(GetDialogBaseUnits());
    POINT pt;
    pt.x = parentRect.left + 10;
    pt.y = parentRect.top + 10;
    SetWindowPos(hDlg, 0, pt.x, pt.y, Width(parentRect) - 20,
                 Height(parentRect) - 20, SWP_NOZORDER);
    GetClientRect(hDlg, &parentRect);

    for (i = 7001; i <= kFinalScore; ++i) {
        MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
    }
    MapDlgControl(hDlg, 300, dlgXUnit, dlgYUnit);

    // The score sheet awards points for four health levels.
    {
        short health = (short)CUserGame::usergame->GetGroupHealthID();
        if (health == 0) {
            peopleBonus = 500;
        }
        if (health == 1) {
            peopleBonus = 400;
        }
        if (health == 2) {
            peopleBonus = 300;
        }
        if (health == 3) {
            peopleBonus = 200;
        }
    }

    points[0] = CUserGame::usergame->PeopleCount() * peopleBonus;
    points[1] = 50;
    points[2] = CUserGame::usergame->GetOxen() * 4;
    points[3] = (CUserGame::usergame->GetWheels() + CUserGame::usergame->GetAxles() + CUserGame::usergame->GetTongues()) * 2;
    points[4] = CUserGame::usergame->GetClothing() * 2;
    points[5] = CUserGame::usergame->GetBullets() / 50;
    points[6] = CUserGame::usergame->GetTotalFood() / 25;
    points[7] = (CUserGame::usergame->GetMoney() / 100) / 5;

    long subTotal = 0;
    for (i = 0; i < 8; ++i) {
        subTotal += points[i];
    }

    // Occupation bonuses are in tenths, including half-point multipliers.
    int bonus;
    {
        short occupation = CUserGame::usergame->GetOccupation();
        if (occupation == 0) {
            bonus = 10;
        } else if (occupation == 1) {
            bonus = 20;
        } else if (occupation == 2) {
            bonus = 20;
        } else if (occupation == 3) {
            bonus = 10;
        } else if (occupation == 4) {
            bonus = 30;
        } else if (occupation == 5) {
            bonus = 15;
        } else if (occupation == 6) {
            bonus = 25;
        } else {
            bonus = 35;
        }
    }
    totalScore = subTotal * bonus / 10;

    if (Main::enableLegends != 0) {
        legends.Load();
        if (legends.AddScore(CUserGame::usergame->GetName(0), totalScore) == 0) {
            ShowWindow(GetDlgItem(hDlg, 7002), SW_HIDE);
        }
    }

    GetWindowTextA(GetDlgItem(hDlg, 7003), text, sizeof(text));
    strcat(text, CUserGame::usergame->SimTime.GetDate());
    LoadStringA(Main::hInstance, 530, text + strlen(text), 99 - strlen(text));
    SetWindowTextA(GetDlgItem(hDlg, 7003), text);

    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->PeopleCount(), text, 10);
    LoadStringA(Main::hInstance, 531, text + strlen(text), 99 - strlen(text));
    LoadStringA(Main::hInstance, (short)CUserGame::usergame->GetGroupHealthID() + 176,
                text + strlen(text), 99 - strlen(text));
    LoadStringA(Main::hInstance, 532, text + strlen(text), 99 - strlen(text));
    _itoa(peopleBonus, text + strlen(text), 10);
    strcat(text, "  =  ");
    SetWindowTextA(GetDlgItem(hDlg, 7004), text);

    memset(text, 0, sizeof(text));
    _itoa(points[0], text, 10);
    SetWindowTextA(GetDlgItem(hDlg, 7012), text);

    memset(text, 0, sizeof(text));
    LoadStringA(Main::hInstance, 538, text, 99);
    _itoa(50, text + strlen(text), 10);
    strcat(text, "  =  ");
    SetWindowTextA(GetDlgItem(hDlg, 7005), text);
    _itoa(points[1], text, 10);
    SetWindowTextA(GetDlgItem(hDlg, 7013), text);

    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->GetOxen(), text, 10);
    LoadStringA(Main::hInstance, 533, text + strlen(text), 99 - strlen(text));
    _itoa(4, text + strlen(text), 10);
    strcat(text, "  =  ");
    SetWindowTextA(GetDlgItem(hDlg, 7006), text);
    _itoa(points[2], text, 10);
    SetWindowTextA(GetDlgItem(hDlg, 7014), text);

    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->GetWheels() + CUserGame::usergame->GetAxles() + CUserGame::usergame->GetTongues(),
          text, 10);
    LoadStringA(Main::hInstance, 534, text + strlen(text), 99 - strlen(text));
    _itoa(2, text + strlen(text), 10);
    strcat(text, "  =  ");
    SetWindowTextA(GetDlgItem(hDlg, 7007), text);
    _itoa(points[3], text, 10);
    SetWindowTextA(GetDlgItem(hDlg, 7015), text);

    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->GetClothing(), text, 10);
    LoadStringA(Main::hInstance, 535, text + strlen(text), 99 - strlen(text));
    _itoa(2, text + strlen(text), 10);
    strcat(text, "  =  ");
    SetWindowTextA(GetDlgItem(hDlg, 7008), text);
    _itoa(points[4], text, 10);
    SetWindowTextA(GetDlgItem(hDlg, 7016), text);

    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->GetBullets(), text, 10);
    LoadStringA(Main::hInstance, 536, text + strlen(text), 99 - strlen(text));
    _itoa(50, text + strlen(text), 10);
    strcat(text, "  =  ");
    SetWindowTextA(GetDlgItem(hDlg, 7009), text);
    _itoa(points[5], text, 10);
    SetWindowTextA(GetDlgItem(hDlg, 7017), text);

    memset(text, 0, sizeof(text));
    _itoa(CUserGame::usergame->GetTotalFood(), text, 10);
    LoadStringA(Main::hInstance, 537, text + strlen(text), 99 - strlen(text));
    _itoa(25, text + strlen(text), 10);
    strcat(text, "  =  ");
    SetWindowTextA(GetDlgItem(hDlg, 7010), text);
    _itoa(points[6], text, 10);
    SetWindowTextA(GetDlgItem(hDlg, 7018), text);

    memset(text, 0, sizeof(text));
    text[0] = '$';
    _itoa(CUserGame::usergame->GetMoney() / 100, text + 1, 10);
    strcat(text, ".");
    _itoa(CUserGame::usergame->GetMoney() % 100, text + strlen(text), 10);
    strcat(text, " / ");
    _itoa(5, text + strlen(text), 10);
    strcat(text, "  =  ");
    SetWindowTextA(GetDlgItem(hDlg, 7011), text);
    _itoa(points[7], text, 10);
    SetWindowTextA(GetDlgItem(hDlg, 7019), text);

    memset(text, 0, sizeof(text));
    _itoa(subTotal, text, 10);
    SetWindowTextA(GetDlgItem(hDlg, kSubtotal), text);

    memset(text, 0, sizeof(text));
    LoadStringA(Main::hInstance, CUserGame::usergame->GetOccupation() + 160, text, 99);
    strcat(text, " bonus x ");
    SetWindowTextA(GetDlgItem(hDlg, 7021), text);

    memset(text, 0, sizeof(text));
    _itoa(bonus / 10, text, 10);
    if (bonus % 10 != 0) {
        strcat(text, ".");
        _itoa(bonus % 10, text + strlen(text), 10);
    }
    SetWindowTextA(GetDlgItem(hDlg, 7024), text);

    memset(text, 0, sizeof(text));
    _itoa(totalScore, text, 10);
    SetWindowTextA(GetDlgItem(hDlg, kFinalScore), text);

    ScoreDlgInfo* dlgInfo = new ScoreDlgInfo;
    if (dlgInfo == 0) {
        MessageBoxA(
            GetParent(hDlg),
            OT_TEXT_DIALOG_ALLOC,
            "WillVallDlgProc", MB_OK);
        PostQuitMessage(0);
        return;
    }

    dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
    dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
    dlgInfo->backDIB.LoadRes(Main::hSuppInst, 1401);

    SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
    ResizeControl(hDlg, 300, dlgInfo->okUp.width, dlgInfo->okUp.height);
    SetFocus(GetDlgItem(hDlg, 300));
    SendMessageA(hDlg, DM_SETDEFID, 300, 0);
}
