// TRVDLG.CPP. Trail events and grave inscriptions.
#ifndef OTWIN_GROUPED
#include "trvhelp.h"
#endif
#include "gamevars.h"
#include "graves.h"
#include "graveyard.h"
#include "rndevent.h"

#include "trail/events.h"
#include "oregon.h"
#include "trail/trail_event_table.h"
#include <string.h>

enum { kEventGuide = 314, kEventText = 0x12c1 };

struct EventDlgInfo {
    DIBObj yesUp, yesDown, noUp, noDown;
    DIBObj okUp, okDown, guideUp, guideDown;
    DIBObj image;
};
typedef char EventDlgSize[sizeof(EventDlgInfo) == 252 ? 1 : -1];

#ifndef OTWIN_GROUPED
HGLOBAL hSoundRes;
LPSTR sndRes;
#endif

int far pascal GuideDlgProc(HWND, unsigned short, unsigned short, long);
void InitEventDlg(HWND hDlg);
void PaintEventDlg(HWND hDlg);

// Return the selected response to the event handler. On close, save the
// window position and release the event artwork and sounds.
int far pascal EventDlgProc(HWND hDlg, unsigned short iMsg,
                            unsigned short wParam, long lParam)
{
    // Keep the last position even when a longer event has resized
    // the dialog to make room for the full description.
    RECT dlgRect;

    // WM_DESTROY releases the images loaded by InitEventDlg.
    EventDlgInfo *dlgInfo;

    switch (iMsg) {
    case MM_MCINOTIFY:
        return FALSE;

    case WM_INITDIALOG:
        Main::working = TRUE;
        SetCursor(LoadCursor(0, IDC_WAIT));
        InitEventDlg(hDlg);
        return FALSE;

    case WM_DESTROY:
        dlgInfo = (EventDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        GetWindowRect(hDlg, &dlgRect);
        if (Main::musicOn) {
            if (Main::cdROMversion)
                CloseMCI();
            else
                CloseMidi();
        }
        if (Main::soundOn)
            sndPlaySound(0, 0);
        if (hSoundRes) {
            UnlockResource(hSoundRes);
            FreeResource(hSoundRes);
        }
        GetWindowRect(hDlg, &dlgRect);
        SaveLastDlgLoc("Event Dialog", &dlgRect);
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

#include "trvbase.inl"

    case WM_ERASEBKGND:
#include "trverase.inl"

    case WM_CTLCOLOR:
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
        if (HIWORD(lParam) == CTLCOLOR_STATIC)
            SelectObject(wParam, Main::hSmallFont);
        else
            SelectObject(wParam, Main::hFont);
        return Main::hBackBrush;

    case WM_PAINT:
        Main::working = TRUE;
        SetCursor(LoadCursor(0, IDC_WAIT));
        PaintEventDlg(hDlg);
        Main::working = FALSE;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_DRAWITEM:
        // The dialog owns the images for the two button states.
#include "trvdraw.inl"
        dlgInfo = (EventDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, FALSE);
        RealizePalette(dis->hDC);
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
            case kEventGuide:
                dlgInfo->guideUp.Display(dis->hDC);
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
                case kEventGuide:
                    dlgInfo->guideDown.Display(dis->hDC);
                    break;
                }
            } else {
                // Restore the raised image on release.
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
                case kEventGuide:
                    dlgInfo->guideUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;

    case WM_COMMAND:
        switch (wParam) {
        case BTN_YES:
            Events::currentevent.answer = IDYES;
            EndDialog(hDlg, TRUE);
            break;
        case BTN_NO:
            Events::currentevent.answer = IDNO;
            EndDialog(hDlg, TRUE);
            break;
        case BTN_OK:
            if (Game::usergame->PeopleCount() == 0)
                // Finish the event before the parent displays the death screen.
                PostMessage(GetParent(hDlg), OTM_SHOW_DEATH, 0, 0);
            EndDialog(hDlg, TRUE);
            break;
        case kEventGuide: {
            DLGPROC dlgProcInstance = MakeProcInstance(
                (FARPROC)GuideDlgProc,
                Main::hInstance);
            DialogBoxParam(Main::hSuppInst, MAKEINTRESOURCE(250),
                           hDlg, dlgProcInstance,
                           Events::currentevent.guidebookpage);
            FreeProcInstance(dlgProcInstance);
            break; }
        }
        return TRUE;
    }
    return FALSE;
}

// Use the saved position when it still fits on screen. The event record
// supplies the title, illustration, sound and choice of response buttons.
// Longer descriptions also move the OK button down.
void InitEventDlg(HWND hDlg)
{
    // Dialog base units follow the system font.
    int dlgXUnit, dlgYUnit;
    signed char text[150];
    RECT parentRect, dlgRect, ctlRect, newRect;
    POINT centerPt;
    EventDlgInfo *dlgInfo;

    // Determine the size before applying the saved position.
    // The saved rectangle supplies only the upper left corner.
    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());
    MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
    GetWindowRect(hDlg, &dlgRect);

    // Center the first event over its parent window.
    if (!GetLastDlgLoc("Event Dialog", &newRect)) {
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = CenterX(parentRect);
        centerPt.y = CenterY(parentRect);
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(hDlg, 0, centerPt.x - Width(dlgRect) / 2,
                     centerPt.y - Height(dlgRect) / 2,
                     Width(dlgRect), Height(dlgRect), SWP_NOZORDER);
    } else {
        SetWindowPos(hDlg, 0, newRect.left, newRect.top,
                     Width(dlgRect), Height(dlgRect), SWP_NOZORDER);
    }

    // Each event uses a subset of the same four buttons.
    MapDlgControl(hDlg, kEventText, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, kEventGuide, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_YES, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_NO, dlgXUnit, dlgYUnit);

    if (Events::currentevent.extralines > 0) {
        // Each additional line reserves sixteen pixels.
        GetWindowRect(hDlg, &dlgRect);
        dlgRect.bottom += Events::currentevent.extralines * 16;
        SetWindowPos(hDlg, 0, dlgRect.left, dlgRect.top,
                     Width(dlgRect), Height(dlgRect), SWP_NOZORDER);

        // Keep the button ten pixels above the new bottom edge.
        GetClientRect(hDlg, &dlgRect);

        int btnHeight;
        GetWindowRect(GetDlgItem(hDlg, BTN_OK), &ctlRect);
        ScreenToClient(hDlg, (LPPOINT)&ctlRect.left);
        ScreenToClient(hDlg, (LPPOINT)&ctlRect.right);
        btnHeight = Height(ctlRect);
        ctlRect.top = Height(dlgRect) - (btnHeight + 10);
        ctlRect.bottom = ctlRect.top + btnHeight;
        SetWindowPos(GetDlgItem(hDlg, BTN_OK), 0, ctlRect.left, ctlRect.top,
                     Width(ctlRect), Height(ctlRect), SWP_NOZORDER);

        GetWindowRect(GetDlgItem(hDlg, kEventText), &ctlRect);
        ScreenToClient(hDlg, (LPPOINT)&ctlRect.left);
        ScreenToClient(hDlg, (LPPOINT)&ctlRect.right);
        ctlRect.bottom = Height(dlgRect) - (btnHeight + 15);
        SetWindowPos(GetDlgItem(hDlg, kEventText), 0, ctlRect.left, ctlRect.top,
                     Width(ctlRect), Height(ctlRect), SWP_NOZORDER);
    }

    LoadString(Main::hInstance, Events::currentevent.eventnamestring,
               text, sizeof text);
    SetWindowText(hDlg, text);
    SetWindowText(GetDlgItem(hDlg, kEventText), Events::currentevent.summary);

    // The background artwork and button images share the dialog lifetime.
    dlgInfo = new EventDlgInfo;
    if (dlgInfo == 0) {
        MessageBox(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC_PERIOD, "Trail Divides", 0);
        PostQuitMessage(0);
    }
    dlgInfo->yesUp.LoadRes(Main::hInstance, kYesUp);
    dlgInfo->yesDown.LoadRes(Main::hInstance, kYesDown);
    dlgInfo->noUp.LoadRes(Main::hInstance, kNoUp);
    dlgInfo->noDown.LoadRes(Main::hInstance, kNoDown);
    dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
    dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
    dlgInfo->guideUp.LoadRes(Main::hInstance, 0x2836);
    dlgInfo->guideDown.LoadRes(Main::hInstance, 0x2837);

    if (Events::currentevent.eventID == kPartyDeathEvent)
        dlgInfo->image.LoadRes(Main::hInstance, 0x12c3);
    else
        dlgInfo->image.LoadRes(Main::hInstance, 0x12c0);
    dlgInfo->image.LoadDIB(Main::hSuppInst, (unsigned short)Events::currentevent.bigbmp, 0, 0, 0, 0);

    SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);

    if (Main::musicOn && Events::currentevent.midiID) {
        if (Main::cdROMversion != 0) {
            // CD audio uses the selected resource string as a filename.
            CloseMCI();
            hSoundRes = 0;

            if (Events::currentevent.eventID == kPartyDeathEvent)
                LoadString((HINSTANCE)Main::hInstance, 0x4ba, text, 0x13);
            else
                LoadString((HINSTANCE)Main::hInstance, 0x4bb, text, 0x13);
            OpenMCI(hDlg, text);
            PlayMCI();
        } else {
            CloseMidi();
            hSoundRes = 0;
            if (Events::currentevent.eventID == kPartyDeathEvent)
                OpenMidi(hDlg, "dirge.mid");
            else
                OpenMidi(hDlg, "bury.mid");
            PlayMidi(0);
        }
    } else if (Main::soundOn && Events::currentevent.digiID) {
        // Stop the previous sound before locking the next one.
        sndPlaySound(0, 0);
        hSoundRes = LoadResource((HINSTANCE)Main::hInstance,
                                 FindResource((HINSTANCE)Main::hInstance,
                                              (LPCSTR)Events::currentevent.digiID,
                                              RT_RCDATA));
        if (hSoundRes != 0) {
            sndRes = (LPSTR)LockResource(hSoundRes);
            sndPlaySound(sndRes, SND_ASYNC | SND_MEMORY);
        }
    } else {
        // No resource needs to be unlocked when the dialog closes.
        hSoundRes = 0;
    }

    SetFocus(GetDlgItem(hDlg, BTN_OK));
    SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
}

// Paint the event picture. At a grave site, overlay the name and
// epitaph from the grave record in the space on the headstone.
//
// The first pass draws the shadow. The black lettering is shifted
// one pixel up and left, so the shadow remains visible along the
// lower and right edges.
void PaintEventDlg(HWND hDlg)
{
    HDC hDC;
    signed char text[100];
    RECT rect;
    PAINTSTRUCT ps;
    EventDlgInfo *dlgInfo;

    hDC = BeginPaint(hDlg, &ps);
    SelectPalette(hDC, Main::hPal, FALSE);
    UnrealizeObject(Main::hPal);
    RealizePalette(hDC);
    dlgInfo = (EventDlgInfo *)GetWindowLong(hDlg, DWL_USER);
    dlgInfo->image.Display(hDC);

    if (Events::currentevent.eventID == kGraveSiteEvent) {
        memset(text, 0, sizeof(text));
        strcpy(text, OT_TEXT_EPITAPH);
        Graveyard::grave->GetName(text + strlen(text));
        strcat(text, "\n\n");
        Graveyard::grave->GetEpitaph(text + strlen(text));
        rect.top = 40;
        rect.left = 85;
        rect.bottom = 170;
        rect.right = 210;
        SetBkMode(hDC, TRANSPARENT);
        SelectObject(hDC, Main::hSmallFont);
        SetTextColor(hDC, RGB(128, 128, 0));
        DrawText(hDC, text, -1, &rect, DT_CENTER | DT_WORDBREAK);
        --rect.left; --rect.top;
        SetTextColor(hDC, RGB(0, 0, 0));
        DrawText(hDC, text, -1, &rect, DT_CENTER | DT_WORDBREAK);
    }

    EndPaint(hDlg, &ps);
}
