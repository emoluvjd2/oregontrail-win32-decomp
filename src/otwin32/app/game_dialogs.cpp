// OREGON.CPP. Report the hunt and confirm whether to save before leaving.
#define WINVER 0x030a
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "gendlg.h"
#include "main.h"
#include "save_game_confirmation.h"

#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/dialog_bitmap_ids.h"
#include "../hunt/hunt_outcome.h"
#include "../hunt/hunt_strings.h"
#include "../trail/usergame.h"
#include <stdlib.h>
#include <string.h>

void PaintHuntResultsDlg(HWND hDlg, const HuntResultsInfo* hr);

#pragma pack(push, 1)
struct HuntResultsDlgInfo {
    DIBObj okUp;
    DIBObj okDown;
    const HuntResultsInfo* hr;
};
#pragma pack(pop)

static inline HuntResultsDlgInfo* GetResults(HWND hDlg)
{
    return (HuntResultsDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
}

// OREGON.CPP, lines 313-419.
// Keep the caller's results in the dialog state for subsequent repaints.
// The dialog owns the two images for the OK button.
BOOL CALLBACK HuntResultsDlgProc(
    HWND hDlg,
    UINT iMsg,
    WPARAM wParam,
    LPARAM lParam)
{
    HuntResultsDlgInfo* dlgInfo;
    RECT dlgRect;
    POINT centerPt;
    RECT parentRect;

    switch (iMsg) {
    default:
    unhandled:
        return 0;

    case WM_PAINT:
        dlgInfo = GetResults(hDlg);
        PaintHuntResultsDlg(hDlg, dlgInfo->hr);
        return 1;

    case WM_DESTROY:
        dlgInfo = GetResults(hDlg);
        if (dlgInfo != 0) {
            delete dlgInfo;
        }
        goto unhandled;

    case WM_ERASEBKGND:
        {
            HDC dc = (HDC)wParam;

            SelectPalette(dc, Main::hPal, 0);
            RealizePalette(dc);
            // Erase only the damaged area using the game palette.
            if (GetUpdateRect(hDlg, &dlgRect, 0) != 0) {
                FillRect(
                    dc,
                    &dlgRect,
                    Main::hBackBrush);
            }
            return 1;
        }

    case WM_DRAWITEM:
        {
            LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;

            dlgInfo = GetResults(hDlg);
            SelectPalette(dis->hDC, Main::hPal, 0);
            RealizePalette(dis->hDC);

            // A full redraw starts with the raised button. Selection
            // changes choose the pressed or released picture.
            switch (dis->itemAction) {
            case ODA_DRAWENTIRE:
                switch (wParam) {
                case BTN_OK:
                    dlgInfo->okUp.Display(dis->hDC);
                    break;
                }
                break;

            case ODA_SELECT:
                if ((dis->itemState & ODS_SELECTED) != 0) {
                    switch (wParam) {
                    case BTN_OK:
                        dlgInfo->okDown.Display(dis->hDC);
                        break;
                    }
                } else {
                    switch (wParam) {
                    case BTN_OK:
                        dlgInfo->okUp.Display(dis->hDC);
                        break;
                    }
                }
                break;

            default:
                break;
            }
            return 1;
        }

    case WM_INITDIALOG:
        {
            // Center the whole dialog over the parent client area.
            // SetWindowPos needs the center in screen coordinates.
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

            dlgInfo = new HuntResultsDlgInfo;
            if (dlgInfo == 0) {
                MessageBoxA(
                    GetParent(hDlg),
                    OT_TEXT_DIALOG_ALLOC,
                    "HuntResultsDlgProc", MB_OK);
                PostQuitMessage(0);
                goto unhandled;
            }

            // The caller owns the results until EndDialog. Size the
            // button to the artwork and save both faces for WM_DRAWITEM.
            dlgInfo->hr = (const HuntResultsInfo*)lParam;
            dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
            dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
            ResizeControl(
                hDlg,
                BTN_OK,
                dlgInfo->okUp.width,
                dlgInfo->okUp.height);
            SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
            SetFocus(GetDlgItem(hDlg, BTN_OK));
            SendMessageA(hDlg, DM_SETDEFID, BTN_OK, 0);
            goto unhandled;
        }

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case BTN_OK:
            EndDialog(hDlg, 0);
            return 1;
        }
        goto unhandled;

    case WM_CTLCOLORDLG:
        {
            HDC dc = (HDC)wParam;

            SelectPalette(dc, Main::hPal, 0);
            RealizePalette(dc);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, 0);
            SelectObject(dc, Main::hFont);
            return (int)Main::hBackBrush;
        }
    }
}

static inline void AppendResourceText(char* text, unsigned int theString)
{
    LoadStringA(
        Main::hInstance,
        theString,
        text + strlen(text),
        200 - strlen(text));
}

// OREGON.CPP, lines 429-531.
// Use the wrapped height of each paragraph to position the next one.
// The resource strings account for zero, one and plural counts.
void PaintHuntResultsDlg(HWND hDlg, const HuntResultsInfo* hr)
{
    HDC hDC;
    char numStr[20];
    RECT dlgRect;
    char text[200];
    TEXTMETRICA tm;
    PAINTSTRUCT ps;
    unsigned int theString;
    int textHeight;

    hDC = BeginPaint(hDlg, &ps);
    GetClientRect(hDlg, &dlgRect);
    GetTextMetricsA(hDC, &tm);
    SetBkMode(hDC, TRANSPARENT);

    // Begin with the full yield, before either limit. String 950
    // covers zero and strings 951 through 953 form a counted phrase.
    if (hr->poundsShot != 0) {
        memset(numStr, 0, sizeof(numStr));
        itoa(hr->poundsShot, numStr, 10);
        theString = hr->poundsShot == 1 ? POUND : POUNDS;
        LoadStringA(Main::hInstance, kYouShot, text, sizeof(text));
        strcat(text, numStr);
        AppendResourceText(text, theString);
    } else {
        LoadStringA(Main::hInstance, kEmptyHanded, text, sizeof(text));
    }

    // The party first limits what it can carry. The wagon then limits
    // what it can store. If both limits apply, the storage message wins.
    if (hr->poundsShot == hr->poundsAccumulated) {
        strcat(text, ".");
    } else if (hr->poundsAccumulated < hr->poundsCarriedBack) {
        if (hr->poundsAccumulated == 0) {
            AppendResourceText(text, kNoRoom);
        } else {
            memset(numStr, 0, sizeof(numStr));
            itoa(hr->poundsAccumulated, numStr, 10);
            theString = hr->poundsAccumulated == 1 ? kPoundInWagon : kPoundsInWagon;
            AppendResourceText(text, kRoomFor);
            strcat(text, numStr);
            AppendResourceText(text, theString);
        }
    } else if (hr->poundsShot > hr->poundsAccumulated) {
        memset(numStr, 0, sizeof(numStr));
        itoa(hr->poundsAccumulated, numStr, 10);
        AppendResourceText(text, kCarryOnly);
        strcat(text, numStr);
        AppendResourceText(text, kPoundsCarried);

        // Only the carrying limit reduced the yield. Explain it for
        // one traveler or a party, according to who is still alive.
        if (CUserGame::usergame->PeopleCount() > 1) {
            AppendResourceText(text, kWithParty);
        } else {
            AppendResourceText(text, kOnYourOwn);
        }
    }

    textHeight = DrawTextA(
        hDC,
        text,
        strlen(text),
        &dlgRect,
        DT_CENTER | DT_WORDBREAK);
    // Leave one blank line after the wrapped food paragraph. The
    // next paragraph has its own zero, singular and plural forms.
    dlgRect.top += tm.tmHeight + textHeight;

    memset(text, 0, sizeof(text));
    if (hr->bulletsUsed != 0) {
        memset(numStr, 0, sizeof(numStr));
        itoa(hr->bulletsUsed, numStr, 10);
        LoadStringA(Main::hInstance, kYouUsed, text, sizeof(text));
        strcat(text, numStr);
        theString = hr->bulletsUsed == 1 ? kBullet : kBullets;
        AppendResourceText(text, theString);
    } else {
        LoadStringA(Main::hInstance, kNoBullets, text, sizeof(text));
    }

    textHeight = DrawTextA(
        hDC,
        text,
        strlen(text),
        &dlgRect,
        DT_CENTER | DT_WORDBREAK);
    // The final notice depends on the yield, even if the wagon
    // had no room to keep any of it.
    if (hr->poundsShot > 0) {
        dlgRect.top += tm.tmHeight + textHeight;
        memset(text, 0, sizeof(text));
        LoadStringA(Main::hInstance, kScarcityWarning, text, sizeof(text));
        DrawTextA(hDC, text, strlen(text), &dlgRect, DT_CENTER | DT_WORDBREAK);
    }

    EndPaint(hDlg, &ps);
}

// Center the prompt on the desktop and select Yes by default.
BOOL CALLBACK CheckGameSaveDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    RECT dialog_rect;
    RECT desktop_rect;
    int desktop_center_x;
    int desktop_center_y;
    int command;
    int control_id;

    switch (iMsg) {
    case WM_INITDIALOG:
        GetWindowRect(hDlg, &dialog_rect);
        GetWindowRect(GetDesktopWindow(), &desktop_rect);

        desktop_center_x =
            desktop_rect.left +
            ((desktop_rect.right - desktop_rect.left) / 2);
        desktop_center_y =
            desktop_rect.top +
            ((desktop_rect.bottom - desktop_rect.top) / 2);

        SetWindowPos(
            hDlg,
            0,
            desktop_center_x -
                ((dialog_rect.right - dialog_rect.left) / 2),
            desktop_center_y -
                ((dialog_rect.bottom - dialog_rect.top) / 2),
            dialog_rect.right - dialog_rect.left,
            dialog_rect.bottom - dialog_rect.top,
            SWP_NOZORDER);
        SetFocus(GetDlgItem(hDlg, BTN_YES));
        return 0;

    case WM_COMMAND:
        // Match on the button ID but give the caller the entire command.
        command = wParam;
        control_id = LOWORD(command);
        switch (control_id) {
        case BTN_CANCEL:
            EndDialog(hDlg, command);
            return 1;

        case BTN_YES:
        case BTN_NO:
            EndDialog(hDlg, command);
            return 1;
        }
        return 0;

    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
        return (BOOL)GetStockObject(WHITE_BRUSH);
    }

    return 0;
}
