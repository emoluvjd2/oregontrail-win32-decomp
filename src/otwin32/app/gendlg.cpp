// GENDLG.CPP. Dialog placement, numeric fields and common message boxes.
#include <stdlib.h>
#include <windows.h>
#include <string.h>
#include "gendlg.h"
#include "main.h"
#include "oregon.h"
#include "../graphics/dialog_bitmap_ids.h"
#include "../graphics/positioned_bitmap_descriptor_state.h"

static char defaultStr[] = "default";
static int theResult = IDOK;
static const char* theTitle;
static const char* theText;
static unsigned int theStyle;
static unsigned int theJustify;

// Remove nondigits from a numeric field in a single pass. Advancing
// after each deletion can skip the next character.
void FilterChars(
    HWND hDlg,
    unsigned int itemID)
{
    char oldText[10];
    char text[10];
    char* textPtr;

    memset(text, 0, sizeof(text));

    GetWindowTextA(
        GetDlgItem(hDlg, (int)itemID),
        oldText,
        9);
    strcpy(text, oldText);

    for (textPtr = text; *textPtr > '\0'; ++textPtr) {
        if (*textPtr > '9' || *textPtr < '0') {
            strcpy(textPtr, textPtr + 1);
        }
    }

    if (strcmp(text, oldText) != 0) {
        SetWindowTextA(
            GetDlgItem(hDlg, (int)itemID),
            text);
        PostMessageA(
            GetDlgItem(hDlg, (int)itemID),
            EM_SCROLLCARET,
            0,
            0);
    }
}

// Read left, top, right and bottom from the dialog's INI entry. A saved
// rectangle must be nonempty and strictly inside all four desktop edges.
int GetLastDlgLoc(
    const char* dlgName,
    RECT* rect)
{
    char coordStr[40];
    RECT screenRect;
    char* ptr;

    GetPrivateProfileStringA(
        dlgName,
        "location",
        defaultStr,
        coordStr,
        sizeof(coordStr) - 1,
        Main::iniFileName);

    if (strcmp(coordStr, defaultStr) == 0) {
        return 0;
    }

    // Each space introduces the next coordinate. A missing separator
    // leaves the remaining fields at their incoming values.
    rect->left = 0;
    rect->left = atoi(coordStr);

    ptr = strchr(coordStr, ' ');
    if (ptr != 0) {
        if (strlen(ptr) > 1) {
            ++ptr;
            rect->top = atoi(ptr);

            ptr = strchr(ptr, ' ');
            if (ptr != 0) {
                if (strlen(ptr) > 1) {
                    ++ptr;
                    rect->right = atoi(ptr);

                    ptr = strchr(ptr, ' ');
                    if (ptr != 0) {
                        if (strlen(ptr) > 1) {
                            ++ptr;
                            rect->bottom = atoi(ptr);
                        }
                    }
                }
            }
        }
    }

    if (IsRectEmpty(rect) != 0) {
        return 0;
    }

    // The desktop may have changed since this position was saved.
    // Returning zero lets the caller choose a new position.
    GetWindowRect(GetDesktopWindow(), &screenRect);

    if (rect->top > screenRect.top &&
        rect->bottom < screenRect.bottom &&
        rect->left > screenRect.left &&
        rect->right < screenRect.right) {
        return 1;
    }

    return 0;
}

// Scale both corners of a control to the game's 10-by-20 base units.
// The scaled coordinates determine its new position and size.
void MapDlgControl(
    HWND hParent,
    int childID,
    int dlgXUnit,
    int dlgYUnit)
{
    RECT rect;
    HWND hChild;

    if (IsWindow(hParent)) {
        hChild = GetDlgItem(hParent, childID);
        if (IsWindow(hChild)) {
            GetWindowRect(GetDlgItem(hParent, childID), &rect);
            ScreenToClient(hParent, (LPPOINT)&rect.left);
            ScreenToClient(hParent, (LPPOINT)&rect.right);

            rect.left = (rect.left * 10) / dlgXUnit;
            rect.right = (rect.right * 10) / dlgXUnit;
            rect.top = (rect.top * 20) / dlgYUnit;
            rect.bottom = (rect.bottom * 20) / dlgYUnit;

            SetWindowPos(
                GetDlgItem(hParent, childID),
                0,
                rect.left,
                rect.top,
                rect.right - rect.left,
                rect.bottom - rect.top,
                SWP_NOZORDER);
        }
    }
}

// Convert the dialog rectangle to parent coordinates before rescaling
// both corners to the same 10-by-20 units as the controls.
void MapDlg(
    HWND hParent,
    HWND hDlg,
    int dlgXUnit,
    int dlgYUnit)
{
    RECT rect;

    if (IsWindow(hParent) != 0) {
        if (IsWindow(hDlg) != 0) {
            GetWindowRect(hDlg, &rect);
            ScreenToClient(hParent, (LPPOINT)&rect.left);
            ScreenToClient(hParent, (LPPOINT)&rect.right);

            rect.left = (rect.left * 10) / dlgXUnit;
            rect.right = (rect.right * 10) / dlgXUnit;
            rect.top = (rect.top * 20) / dlgYUnit;
            rect.bottom = (rect.bottom * 20) / dlgYUnit;

            SetWindowPos(
                hDlg,
                0,
                rect.left,
                rect.top,
                rect.right - rect.left,
                rect.bottom - rect.top,
                SWP_NOZORDER);
        }
    }
}

// GENDLG.CPP, Win16 8:0467.
// Save the four screen coordinates as a single INI value. GetLastDlgLoc
// uses the spaces after the commas to find the next number.
void SaveLastDlgLoc(
    const char* dlgName,
    const RECT* rect)
{
    char coordStr[40];

    wsprintfA(
        coordStr,
        "%d, %d, %d, %d",
        rect->left,
        rect->top,
        rect->right,
        rect->bottom);
    WritePrivateProfileStringA(
        dlgName,
        "location",
        coordStr,
        Main::iniFileName);
}

// Move a control to the given client coordinates, preserving its size
// and its position in the stacking order.
void SetDlgControl(
    HWND hParent,
    int childID,
    int xcoord,
    int ycoord)
{
    if (!IsWindow(hParent)) {
        return;
    }

    HWND hChild = GetDlgItem(hParent, childID);
    if (!IsWindow(hChild)) {
        return;
    }

    RECT rect;
    GetWindowRect(GetDlgItem(hParent, childID), &rect);
    ScreenToClient(hParent, (LPPOINT)&rect.left);
    ScreenToClient(hParent, (LPPOINT)&rect.right);

    const LONG width = rect.right - rect.left;
    const LONG height = rect.bottom - rect.top;
    rect.left = xcoord;
    rect.top = ycoord;
    rect.right = rect.left + width;
    rect.bottom = rect.top + height;

    SetWindowPos(
        GetDlgItem(hParent, childID),
        0,
        xcoord,
        ycoord,
        rect.right - xcoord,
        rect.bottom - ycoord,
        SWP_NOZORDER);
}

// Launches a shared modal dialog, normalizes the historical -1 initialization
// sentinel, and refreshes the owner after the dialog closes.
int ShowModalDialog(
    HINSTANCE hInstance,
    HWND hDlg,
    void* dlgProc,
    LPCSTR dlgTemplate,
    LPARAM lParam)
{
    int retval;

    if (lParam == -1) {
        retval = DialogBoxParamA(
            hInstance,
            dlgTemplate,
            hDlg,
            (DLGPROC)dlgProc,
            0);
    } else {
        retval = DialogBoxParamA(
            hInstance,
            dlgTemplate,
            hDlg,
            (DLGPROC)dlgProc,
            lParam);
    }

    UpdateWindow(hDlg);
    return retval;
}

const int margin = 12;

struct OTMsgDlgInfo {
    DIBObj okUp;
    DIBObj okDown;
    DIBObj yesUp;
    DIBObj yesDown;
    DIBObj noUp;
    DIBObj noDown;
};

static inline void DrawButton(DIBObj* button, HDC hDC)
{
    button->Display(hDC);
}

// GENDLG.CPP (Win16 8:0615).
BOOL CALLBACK OTMsgBoxProc(
    HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    PAINTSTRUCT ps;
    TEXTMETRICA tm;
    RECT textRect;
    RECT parentRect;
    RECT dlgClientRect;
    POINT centerPt;
    RECT buttonRect;
    RECT dlgRect;
    DRAWITEMSTRUCT* dis;
    HDC hDC;
    HWND hButton;
    int textHeight;

    switch (iMsg) {
    case WM_DESTROY:
        delete (OTMsgDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        return TRUE;

    case WM_PAINT:
        hDC = BeginPaint(hDlg, &ps);
        GetClientRect(hDlg, &dlgRect);
        dlgRect.left += margin;
        dlgRect.top += margin;
        dlgRect.right -= margin;
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, RGB(0, 0, 0));
        DrawTextA(hDC, theText, -1, &dlgRect,
                  theJustify | DT_WORDBREAK | DT_NOCLIP);
        EndPaint(hDlg, &ps);
        return TRUE;

    case WM_ERASEBKGND:
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, FALSE);
        RealizePalette(hDC);
        if (GetUpdateRect(hDlg, &dlgRect, FALSE))
            FillRect(hDC, &dlgRect, Main::hBackBrush);
        return TRUE;

    case WM_DRAWITEM: {
        dis = (DRAWITEMSTRUCT*)lParam;
        OTMsgDlgInfo* dlgInfo =
            (OTMsgDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case BTN_OK:
                DrawButton(&dlgInfo->okUp, dis->hDC);
                break;
            case BTN_YES:
                DrawButton(&dlgInfo->yesUp, dis->hDC);
                break;
            case BTN_NO:
                DrawButton(&dlgInfo->noUp, dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                switch (wParam) {
                case BTN_OK:
                    DrawButton(&dlgInfo->okDown, dis->hDC);
                    break;
                case BTN_YES:
                    DrawButton(&dlgInfo->yesDown, dis->hDC);
                    break;
                case BTN_NO:
                    DrawButton(&dlgInfo->noDown, dis->hDC);
                    break;
                }
            } else {
                switch (wParam) {
                case BTN_OK:
                    DrawButton(&dlgInfo->okUp, dis->hDC);
                    break;
                case BTN_YES:
                    DrawButton(&dlgInfo->yesUp, dis->hDC);
                    break;
                case BTN_NO:
                    DrawButton(&dlgInfo->noUp, dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;
    }

    case WM_INITDIALOG: {
        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = parentRect.left +
            (parentRect.right - parentRect.left) / 2;
        centerPt.y = parentRect.top +
            (parentRect.bottom - parentRect.top) / 2;
        ClientToScreen(GetParent(hDlg), &centerPt);

        hDC = GetDC(hDlg);
        GetClientRect(hDlg, &dlgClientRect);
        textRect.left = margin;
        textRect.right = dlgClientRect.right - margin;
        textRect.top = margin;
        textHeight = DrawTextA(
            hDC,
            theText,
            -1,
            &textRect,
            DT_CALCRECT | DT_CENTER | DT_WORDBREAK);
        GetTextMetricsA(hDC, &tm);
        // Keep short messages centered and align longer text to the left.
        if (textHeight > tm.tmHeight * 3)
            theJustify = DT_LEFT;
        else
            theJustify = DT_CENTER;
        dlgRect.bottom += textHeight + margin;
        ReleaseDC(hDlg, hDC);

        SetWindowPos(
            hDlg,
            0,
            centerPt.x + (dlgRect.left - dlgRect.right) / 2,
            centerPt.y + (dlgRect.top - dlgRect.bottom) / 2,
            dlgRect.right - dlgRect.left,
            dlgRect.bottom - dlgRect.top,
            SWP_NOZORDER);

        GetClientRect(hDlg, &dlgClientRect);
        SetWindowTextA(hDlg, theTitle);
        int dlgXUnit = LOWORD(GetDialogBaseUnits());
        int dlgYUnit = HIWORD(GetDialogBaseUnits());

        MapDlgControl(
            hDlg,
            BTN_OK,
            dlgXUnit,
            dlgYUnit);
        hButton = GetDlgItem(hDlg, BTN_OK);
        if (IsWindow(hButton) != 0) {
            GetClientRect(hButton, &buttonRect);
            SetWindowPos(
                hButton,
                0,
                (dlgClientRect.right - buttonRect.right) / 2,
                dlgClientRect.bottom - buttonRect.bottom - margin,
                0,
                0,
                SWP_NOSIZE);
            SetFocus(GetDlgItem(hDlg, BTN_OK));
            SendMessageA(hDlg, DM_SETDEFID, BTN_OK, 0);
        }

        MapDlgControl(
            hDlg,
            BTN_YES,
            dlgXUnit,
            dlgYUnit);
        hButton = GetDlgItem(hDlg, BTN_YES);
        if (IsWindow(hButton) != 0) {
            GetClientRect(hButton, &buttonRect);
            SetWindowPos(
                hButton,
                0,
                dlgClientRect.right / 2 - buttonRect.right / 4 - buttonRect.right,
                dlgClientRect.bottom - buttonRect.bottom - margin,
                0,
                0,
                SWP_NOSIZE);
        }

        MapDlgControl(
            hDlg,
            BTN_NO,
            dlgXUnit,
            dlgYUnit);
        hButton = GetDlgItem(hDlg, BTN_NO);
        if (IsWindow(hButton) != 0) {
            GetClientRect(hButton, &buttonRect);
            SetWindowPos(
                hButton,
                0,
                (buttonRect.right / 4) + dlgClientRect.right / 2,
                dlgClientRect.bottom - buttonRect.bottom - margin,
                0,
                0,
                SWP_NOSIZE);
        }

        OTMsgDlgInfo* dlgInfo = new OTMsgDlgInfo;
        if (dlgInfo == 0) {
            MessageBoxA(
                GetParent(hDlg),
                OT_TEXT_LOCAL_ALLOC,
                "OTMsgInfo",
                0);
            PostQuitMessage(0);
            return FALSE;
        }
        dlgInfo->yesUp.LoadRes(Main::hInstance, kYesUp);
        dlgInfo->yesDown.LoadRes(Main::hInstance, kYesDown);
        dlgInfo->noUp.LoadRes(Main::hInstance, kNoUp);
        dlgInfo->noDown.LoadRes(Main::hInstance, kNoDown);
        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);

        SetWindowLongA(hDlg, DWL_USER, (LONG)dlgInfo);
        ResizeControl(
            hDlg,
            BTN_OK,
            dlgInfo->okUp.width,
            dlgInfo->okUp.height);
        ResizeControl(
            hDlg,
            BTN_NO,
            dlgInfo->noUp.width,
            dlgInfo->noUp.height);
        ResizeControl(
            hDlg,
            BTN_YES,
            dlgInfo->yesUp.width,
            dlgInfo->yesUp.height);
        return FALSE;
    }

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case BTN_OK:
            EndDialog(hDlg, 0);
            theResult = IDOK;
            return TRUE;
        case BTN_YES:
            EndDialog(hDlg, 0);
            theResult = IDYES;
            return TRUE;
        case BTN_NO:
            EndDialog(hDlg, 0);
            theResult = IDNO;
            return TRUE;
        default:
            return FALSE;
        }

    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
        hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, FALSE);
        RealizePalette(hDC);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, RGB(0, 0, 0));
        SelectObject(hDC, Main::hFont);
        return (BOOL)Main::hBackBrush;
    }
    return FALSE;
}

// Stages the dialog state, selects the one-button or two-button resource, and
// returns the button code written by the shared callback.
int OTMessageBox(
    HWND theWindow,
    const char* lpszText,
    const char* lpszTitle,
    int fuStyle)
{
    theText = lpszText;
    theTitle = lpszTitle;
    theStyle = fuStyle;

    if (fuStyle == 0) {
        DialogBoxParamA(
            Main::hInstance,
            MAKEINTRESOURCE(DLG_OT_OK_MSGBOX),
            theWindow,
            (DLGPROC)OTMsgBoxProc,
            0);
        return theResult;
    }

    DialogBoxParamA(
        Main::hInstance,
        MAKEINTRESOURCE(DLG_OT_YESNO_MSGBOX),
        theWindow,
        (DLGPROC)OTMsgBoxProc,
        0);
    return theResult;
}

// Resizes a child dialog control without moving it or changing z-order.
void ResizeControl(
    void* dialog,
    int control_id,
    int width,
    int height)
{
    void* control = GetDlgItem(dialog, control_id);
    if (control != 0) {
        SetWindowPos(control, 0, 0, 0, width, height, SWP_NOMOVE | SWP_NOZORDER);
    }
}
