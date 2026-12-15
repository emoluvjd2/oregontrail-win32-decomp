// GENDLG.CPP. Dialog placement, numeric fields and modal prompts.
#include "otctrl.h"
#include <string.h>
#if __BORLANDC__ == 0x410
#include <stdlib.h>
#else
// BC5 uses the signed-character conversion in dialognum.cpp.
int atoi(const signed char *s);
#endif

// The dialog helpers convert saved screen coordinates and resource
// units to pixels. Message boxes share one set of pointers because
// ShowModalDialog does not return control to the caller until the
// current box closes.

// The profile API returns this value when a dialog has no saved location.
static signed char defaultStr[] = "default";

// Keep the original overlapping copy and advance even after a deletion.
// Adjacent non-digits can therefore survive one pass through the edit box.
// When the text changes, move both ends of the selection to the new end.
void FilterChars(HWND hDlg, unsigned int itemID)
{
    signed char oldText[10], text[10], *textPtr;

    memset(text, 0, sizeof(text));
    GetWindowText(GetDlgItem(hDlg, itemID), oldText, 9);
    strcpy(text, oldText);
    textPtr = text;
    while (*textPtr > 0) {
        if (*textPtr > '9' || *textPtr < '0')
            strcpy(textPtr, textPtr + 1);
        textPtr = textPtr + 1;
    }

    if (strcmp(text, oldText)) {
        SetWindowText(GetDlgItem(hDlg, itemID), text);
        // EM_SETSEL takes the selection start and end in one long.
        PostMessage(GetDlgItem(hDlg, itemID), EM_SETSEL, 0, MAKELONG(strlen(text), strlen(text)));
    }
}

// Read the four coordinates written by SaveLastDlgLoc. atoi stops at a
// comma, and each space marks the start of the next coordinate.
// A saved rectangle must lie strictly inside the desktop on all sides.
int GetLastDlgLoc(signed char *dlgName, tagRECT *rect)
{
    char coordStr[40];
    char *ptr;

    GetPrivateProfileString(dlgName, "location", defaultStr, coordStr,
                            sizeof coordStr - 1, Main::iniFileName);
    if (!strcmp(coordStr, defaultStr)) {
        return FALSE;
    } else {
        memset(rect, 0, sizeof rect);   // Only the first four bytes are cleared.
        ptr = coordStr;
        rect->left = atoi(ptr);
        ptr = strchr(ptr, ' ');
        if (ptr && strlen(ptr) > 1) {
            ptr = ptr + 1;
            rect->top = atoi(ptr);
            ptr = strchr(ptr, ' ');
            if (ptr && strlen(ptr) > 1) {
                ptr = ptr + 1;
                rect->right = atoi(ptr);
                ptr = strchr(ptr, ' ');
                if (ptr && strlen(ptr) > 1) {
                    ptr = ptr + 1;
                    rect->bottom = atoi(ptr);
                }
            }
        }
        if (IsRectEmpty(rect))
            // An empty rectangle tells the caller to use its default placement.
            return FALSE;
        else {
            // Both rectangles use screen coordinates.
            RECT screenRect;
            GetWindowRect(GetDesktopWindow(), &screenRect);
            if (rect->top > screenRect.top &&
                rect->bottom < screenRect.bottom &&
                rect->left > screenRect.left &&
                rect->right < screenRect.right)
                return TRUE;
            else
                return FALSE;
        }
    }
}

// Map a child control from the template's 10 by 20 reference units.
// Windows has already scaled the template using the system font.
// Convert both corners separately to preserve the rounding of each edge.
// The OK and Yes/No templates share this routine, so a child may be absent.
void MapDlgControl(HWND hParent, int childID, int dlgXUnit, int dlgYUnit)
{
    tagRECT rect;

    if (!IsWindow(hParent) || !IsWindow(GetDlgItem(hParent, childID)))
        return;

    GetWindowRect(GetDlgItem(hParent, childID), &rect);
    ScreenToClient(hParent, (tagPOINT *)&rect.left);
    ScreenToClient(hParent, (tagPOINT *)&rect.right);

    rect.left = rect.left * 10 / dlgXUnit;
    rect.right = rect.right * 10 / dlgXUnit;
    rect.top = rect.top * 20 / dlgYUnit;
    rect.bottom = rect.bottom * 20 / dlgYUnit;

    SetWindowPos(GetDlgItem(hParent, childID), 0,
                 rect.left, rect.top, Width(rect), Height(rect),
                 SWP_NOZORDER);
}

// Apply the same scaling to the dialog as to its individual controls.
// The screen rectangle includes the title bar and border. Measure both
// corners in the parent's client area so the dialog moves with its owner.
// Callers can then use the new width and height to center the dialog.
void MapDlg(HWND hParent, HWND hDlg, int dlgXUnit, int dlgYUnit)
{
    tagRECT rect;

    if (!IsWindow(hParent) || !IsWindow(hDlg))
        return;

    GetWindowRect(hDlg, &rect);
    ScreenToClient(hParent, (tagPOINT *)&rect.left);
    ScreenToClient(hParent, (tagPOINT *)&rect.right);

    rect.left = rect.left * 10 / dlgXUnit;
    rect.right = rect.right * 10 / dlgXUnit;
    rect.top = rect.top * 20 / dlgYUnit;
    rect.bottom = rect.bottom * 20 / dlgYUnit;

    SetWindowPos(hDlg, 0,
                 rect.left, rect.top, Width(rect), Height(rect),
                 SWP_NOZORDER);
}

// Each dialog has its own section in the game's INI file.
// Save both corners so GetLastDlgLoc can check the whole window.
// The space after each comma is significant to that parser.
void SaveLastDlgLoc(signed char *dlgName, tagRECT *rect)
{
    char coordStr[40];
    wsprintf(coordStr, "%d, %d, %d, %d",
             rect->left, rect->top, rect->right, rect->bottom);
    WritePrivateProfileString((char *)dlgName, "location", coordStr, Main::iniFileName);
}

// Move an existing control to a position in its parent's client area.
// Callers supply the new upper left corner in pixels. The control
// keeps its current size, including any changes made by MapDlgControl.
// Save both dimensions before replacing either corner.
void SetDlgControl(HWND hParent, int childID, int xcoord, int ycoord)
{
    tagRECT rect;
    int width, height;

    if (!IsWindow(hParent) || !IsWindow(GetDlgItem(hParent, childID)))
        return;

    GetWindowRect(GetDlgItem(hParent, childID), &rect);
    ScreenToClient(hParent, (tagPOINT *)&rect.left);
    ScreenToClient(hParent, (tagPOINT *)&rect.right);

    width = Width(rect);
    height = Height(rect);

    rect.left = xcoord;
    rect.top = ycoord;
    rect.right = rect.left + width;
    rect.bottom = rect.top + height;

    SetWindowPos(GetDlgItem(hParent, childID), 0,
                 rect.left, rect.top, Width(rect), Height(rect),
                 SWP_NOZORDER);
}

// Windows calls a procedure instance bound to the application's data.
// hInstance identifies the module that owns the dialog template.
// A parameter of -1 requests a dialog without initialization data.
int ShowModalDialog(unsigned int hInstance, HWND hDlg,
                    DLGPROC dlgProc, unsigned int dlgTemplate, long lParam)
{
    DLGPROC dlgProcInstance;
    int retval;

    dlgProcInstance = MakeProcInstance(dlgProc, Main::hInstance);
    if (lParam == -1)
        retval = DialogBox(hInstance, (const char far *)dlgTemplate,
                           hDlg, dlgProcInstance);
    else
        retval = DialogBoxParam(hInstance, (const char far *)dlgTemplate,
                                hDlg, dlgProcInstance, lParam);

    UpdateWindow(hDlg);
    // Windows no longer needs the callback once the dialog closes.
    FreeProcInstance(dlgProcInstance);

    return retval;
}

// OTMessageBox supplies the text and button layout for OTMsgBoxProc.
// The dialog runs synchronously, so it borrows both strings.
// The command handler stores the selected ID for the caller.
static LPCSTR theText;
static LPCSTR theTitle;
static unsigned int theStyle;
static int theResult = IDOK;
static unsigned int theJustify;

// Each button has a raised image and a pressed image. The OK template
// shows one pair, and the Yes/No template shows the other two.
//
// DWL_USER keeps the six images together from WM_INITDIALOG to WM_DESTROY.
// WM_DRAWITEM selects a pair by control ID and a state by ODS_SELECTED.
struct OTMsgDlgInfo {
    DIBObj okUp, okDown;
    DIBObj yesUp, yesDown;
    DIBObj noUp, noDown;
};
typedef char OTMsgDlgInfoSize[sizeof(OTMsgDlgInfo) == 168 ? 1 : -1];

// Measure the message with the dialog's device context, then center the
// resized window over its parent. The message wraps at the client margins
// and the buttons sit along the lower edge of the enlarged dialog.
int far pascal OTMsgBoxProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam)
{
    int dlgXUnit, dlgYUnit;
    RECT dlgRect, dlgClientRect, parentRect, textRect, buttonRect;
    POINT centerPt;
    HDC hDC;
    PAINTSTRUCT ps;
    int textHeight;
    const int margin = 12;
    HWND hButton;
    TEXTMETRIC tm;
    OTMsgDlgInfo *dlgInfo;

    // The dialog manager owns the controls. The application draws their faces.
    switch (iMsg) {
    case WM_INITDIALOG: {
        // Find the center inside the parent's client rectangle.
        // Convert that point to screen coordinates before moving the dialog.
        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = CenterX(parentRect);
        centerPt.y = CenterY(parentRect);
        ClientToScreen(GetParent(hDlg), &centerPt);

        // Measure the text at the template width before increasing the height.
        hDC = GetDC(hDlg);

        GetClientRect(hDlg, &dlgClientRect);
        textRect.left = margin;
        textRect.right = dlgClientRect.right - margin;
        textRect.top = margin;
        textHeight = DrawText(hDC, theText, -1, &textRect,
                              DT_CALCRECT | DT_CENTER | DT_WORDBREAK);

        // Center short prompts and left-align messages over three lines.
        GetTextMetrics(hDC, &tm);
        if (tm.tmHeight * 3 < textHeight)
            theJustify = DT_LEFT;
        else
            theJustify = DT_CENTER;

        dlgRect.bottom += textHeight + margin;
        ReleaseDC(hDlg, hDC);

        // The template already reserves room for the buttons. Center the
        // complete rectangle, including the title bar, then use the new
        // client dimensions when positioning the controls.
        SetWindowPos(hDlg, 0,
                     centerPt.x - Width(dlgRect) / 2,
                     centerPt.y - Height(dlgRect) / 2,
                     Width(dlgRect), Height(dlgRect), SWP_NOZORDER);

        GetClientRect(hDlg, &dlgClientRect);

        // WM_PAINT draws the message separately from the window caption.
        SetWindowText(hDlg, theTitle);

        dlgXUnit = LOWORD(GetDialogBaseUnits());
        dlgYUnit = HIWORD(GetDialogBaseUnits());

        // Center OK. The Yes and No buttons straddle the same center line.
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);
        hButton = GetDlgItem(hDlg, BTN_OK);
        if (IsWindow(hButton)) {
            GetClientRect(hButton, &buttonRect);
            SetWindowPos(hButton, 0, (dlgClientRect.right - buttonRect.right) / 2,
                         dlgClientRect.bottom - buttonRect.bottom - margin, 0, 0, SWP_NOSIZE);

            SetFocus(GetDlgItem(hDlg, BTN_OK));
            SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0L);
        }

        MapDlgControl(hDlg, BTN_YES, dlgXUnit, dlgYUnit);
        hButton = GetDlgItem(hDlg, BTN_YES);
        if (IsWindow(hButton)) {
            GetClientRect(hButton, &buttonRect);
            SetWindowPos(hButton, 0, dlgClientRect.right / 2 - buttonRect.right / 4 - buttonRect.right,
                         dlgClientRect.bottom - buttonRect.bottom - margin, 0, 0, SWP_NOSIZE);
        }

        MapDlgControl(hDlg, BTN_NO, dlgXUnit, dlgYUnit);
        hButton = GetDlgItem(hDlg, BTN_NO);
        if (IsWindow(hButton)) {
            GetClientRect(hButton, &buttonRect);
            SetWindowPos(hButton, 0, dlgClientRect.right / 2 + buttonRect.right / 4,
                         dlgClientRect.bottom - buttonRect.bottom - margin, 0, 0, SWP_NOSIZE);
        }

        // Keep the loaded images alive across paints and selection changes.
        dlgInfo = new OTMsgDlgInfo;
        if (!dlgInfo) {
            MessageBox(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC, "OTMsgInfo", MB_OK);
            PostQuitMessage(0);
            return FALSE;
        }
        dlgInfo->yesUp.LoadRes(Main::hInstance, kYesUp);
        dlgInfo->yesDown.LoadRes(Main::hInstance, kYesDown);
        dlgInfo->noUp.LoadRes(Main::hInstance, kNoUp);
        dlgInfo->noDown.LoadRes(Main::hInstance, kNoDown);
        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);
        return FALSE;
    }
    case WM_DESTROY:
        dlgInfo = (OTMsgDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        return TRUE;

    case WM_ERASEBKGND:
        SelectPalette((HDC)wParam, Main::hPal, FALSE);
        RealizePalette((HDC)wParam);
        if (GetUpdateRect(hDlg, &dlgRect, FALSE))
            FillRect((HDC)wParam, &dlgRect, Main::hBackBrush);
        return TRUE;

    case WM_CTLCOLOR:
        SelectPalette((HDC)wParam, Main::hPal, FALSE);
        SetBkMode((HDC)wParam, TRANSPARENT);
        SetTextColor((HDC)wParam, RGB(0, 0, 0));

        return Main::hBackBrush;

    case WM_PAINT: {
        hDC = BeginPaint(hDlg, &ps);
        GetClientRect(hDlg, &dlgRect);
        dlgRect.left += margin;
        dlgRect.top += margin;
        dlgRect.right -= margin;

        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, RGB(0, 0, 0));
        textHeight = DrawText(hDC, theText, -1, &dlgRect,
                              theJustify | DT_WORDBREAK | DT_NOCLIP);
        EndPaint(hDlg, &ps);
        return TRUE;
    }
    // Assign separately so WM_COMMAND can bypass this case in BC5.
    case WM_DRAWITEM:
        DRAWITEMSTRUCT *dis; dis = (DRAWITEMSTRUCT *)lParam;
        dlgInfo = (OTMsgDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case BTN_YES:
                dlgInfo->yesUp.Display(dis->hDC);
                break;
            case BTN_NO:
                dlgInfo->noUp.Display(dis->hDC);
                break;
            case BTN_OK:
                dlgInfo->okUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                switch (wParam) {
                case BTN_YES:
                    dlgInfo->yesDown.Display(dis->hDC);
                    break;
                case BTN_NO:
                    dlgInfo->noDown.Display(dis->hDC);
                    break;
                case BTN_OK:
                    dlgInfo->okDown.Display(dis->hDC);
                    break;
                }
            } else {
                // Releasing the button restores the unpressed image.
                switch (wParam) {
                case BTN_YES:
                    dlgInfo->yesUp.Display(dis->hDC);
                    break;
                case BTN_NO:
                    dlgInfo->noUp.Display(dis->hDC);
                    break;
                case BTN_OK:
                    dlgInfo->okUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;

    case WM_COMMAND:
        switch (wParam) {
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
        }
        return FALSE;
    }
    return FALSE;
}

// The command handler records the button ID separately because
// EndDialog receives zero for every button.
int OTMessageBox(HWND theWindow, const signed char *lpszText, const signed char *lpszTitle, unsigned int fuStyle)
{
    theText = lpszText;
    theTitle = lpszTitle;
    theStyle = fuStyle;

    DLGPROC thisDlgProcInstance = MakeProcInstance((FARPROC)OTMsgBoxProc, Main::hInstance);
    if (fuStyle == MB_OK)
        DialogBoxParam(Main::hInstance, MAKEINTRESOURCE(DLG_OT_OK_MSGBOX), theWindow, thisDlgProcInstance, 0L);
    else
        DialogBoxParam(Main::hInstance, MAKEINTRESOURCE(DLG_OT_YESNO_MSGBOX), theWindow, thisDlgProcInstance, 0L);

    FreeProcInstance(thisDlgProcInstance);
    return theResult;
}
