// ABOUT.CPP
#include "../audio/playback.h"
#include <windows.h>
#include "main.h"
#include "window_rect.h"
#include "../graphics/positioned_bitmap_descriptor_state.h"
#include "../graphics/dialog_bitmap_ids.h"
#include "../graphics/raw_indexed_bitmap_runtime.h"
#include "../graphics/sprite_blitter_runtime.h"
#include <string.h>
#include <mmsystem.h>
#include "gendlg.h"
#include "random.h"
#include "oregon.h"

#pragma intrinsic(memset)

struct AboutDlgInfo {
    DIBObj okUp;
    DIBObj okDown;
};

typedef char AboutDlgInfoSize[sizeof(AboutDlgInfo) == 0x50 ? 1 : -1];

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "kernel32.lib")

static AnimationObject *buffalo_guy;
static unsigned char *buf;
static unsigned char *offscreen;
static Image *back;
static int played_bloop;
static HGLOBAL hbuf;
static HGLOBAL hoffscreen;
static int which_credit;

enum AboutResource {
    kBuffaloBitmap = 0x07d3,
    kBuffaloWidth = 58,
    kBuffaloHeight = 38,
    kBuffaloRight = 180,
    kCreditTimer = 0x7531,
    kAnimationTimer = 0x7535,
    kCreditText = 30000,
    kAboutText = 0x7532
};

// The product starts with VC4 /O1. Prefer speed for this dialog, then
// restore the command-line settings at the end of the file.
#pragma optimize("s", off)
#pragma optimize("t", on)

static inline void PlayAboutWave(HWND hDlg, const char* filename)
{
    OpenMCI(hDlg, filename);
    PlayMCI();
}

// ABOUT.CPP (Win16 3:0000).
// Run the credits and buffalo animation on separate timers. Music and
// sound effects advance on playback notifications, independent of the timers.
BOOL CALLBACK AboutDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
    AboutDlgInfo* dlgInfo;
    DIBObj* dib;
    PAINTSTRUCT ps;
    HGLOBAL hText;
    const char* text;

    switch (iMsg)
    {
    case MM_MCINOTIFY:
        if (Main::cdROMversion == 1)
        {
            if (wParam != MCI_NOTIFY_SUCCESSFUL)
            {
                CloseMCI();
            }
            else
            {
                if (played_bloop == 0)
                {
                    CloseMCI();
                    if (Main::soundOn != 0)
                    {
                        PlayAboutWave(hDlg, "blup.wav");
                    }
                    played_bloop = 1;
                }
                else
                {
                    CloseMCI();
                    if (Main::musicOn != 0)
                    {
                        PlayAboutWave(hDlg, "theme.wav");
                    }
                }
            }
        }
        return TRUE;

    case WM_INITDIALOG:
    {
        int dlgXUnit;
        int dlgYUnit;
        HRSRC resource_info;

        Main::working = 1;
        buffalo_guy = new AnimationObject;
        back = new Image(Main::hSuppInst, 0x00fa, 0x003c, 0);
        hoffscreen = GlobalAlloc(0, 5000);
        offscreen = (unsigned char*)GlobalLock(hoffscreen);
        resource_info = FindResourceA(Main::hSuppInst, MAKEINTRESOURCE(kBuffaloBitmap), RT_RCDATA);
        hbuf = LoadResource(Main::hSuppInst, resource_info);

        buf = (unsigned char*)LockResource(hbuf);
        back->x = 0;
        back->y = 0x00be;
        buffalo_guy->SetCurrentFrame(0);
        buffalo_guy->SetBits(buf);
        buffalo_guy->SetDirection(0);
        buffalo_guy->SetTransparentColor(0xe1);
        buffalo_guy->SetTotalFrames(9);
        buffalo_guy->width = kBuffaloWidth;
        buffalo_guy->height = kBuffaloHeight;
        buffalo_guy->x = -70;
        buffalo_guy->y = 0;
        buffalo_guy->InitFrameBits();
        played_bloop = 0;

        dlgYUnit = HIWORD(GetDialogBaseUnits());
        dlgXUnit = LOWORD(GetDialogBaseUnits());
        MapDlg(GetParent(hDlg), hDlg, dlgXUnit, dlgYUnit);
        POINT centerPt;
        RECT dlgRect;
        RECT parentRect;
        GetWindowRect(hDlg, &dlgRect);
        GetClientRect(GetParent(hDlg), &parentRect);
        centerPt.x = CenterX(parentRect);
        centerPt.y = CenterY(parentRect);
        ClientToScreen(GetParent(hDlg), &centerPt);
        SetWindowPos(hDlg, 0, centerPt.x - Width(dlgRect) / 2,
                     centerPt.y - Height(dlgRect) / 2, Width(dlgRect),
                     Height(dlgRect), SWP_NOZORDER);
        MapDlgControl(hDlg, kCreditText, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, kAboutText, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);
        MapDlgControl(hDlg, 0x7536, dlgXUnit, dlgYUnit);

        which_credit = 0;
        {
            hText = LoadResource(
                Main::hSuppInst, FindResourceA(Main::hSuppInst, (LPCSTR)(0x7533), RT_RCDATA));
            text = (const char*)LockResource(hText);
            SetWindowTextA(GetDlgItem(hDlg, kAboutText), text);
            FreeResource(hText);
        }
        {
            hText = LoadResource(
                Main::hSuppInst,
                FindResourceA(Main::hSuppInst,
                              (LPCSTR)(0x5dc0 + which_credit), RT_RCDATA));
            text = (const char*)LockResource(hText);
            SetWindowTextA(GetDlgItem(hDlg, kCreditText), text);
            FreeResource(hText);
        }
        if (Main::cdROMversion != 0 && Main::musicOn != 0)
        {
            PlayAboutWave(hDlg, "theme.wav");
        }
        SetTimer(hDlg, kCreditTimer, 7000, 0);
        SetTimer(hDlg, kAnimationTimer, 200, 0);

        dlgInfo = new AboutDlgInfo;
        if (dlgInfo == 0)
        {
            MessageBoxA(GetParent(hDlg), OT_TEXT_LOCAL_ALLOC,
                        "AboutDlgProc", 0);
            PostQuitMessage(0);
            return FALSE;
        }

        dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
        dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
        ResizeControl(hDlg, BTN_OK, dlgInfo->okUp.width, dlgInfo->okUp.height);
        SetWindowLongA(hDlg, DWL_USER, (long)dlgInfo);
        SetFocus(GetDlgItem(hDlg, BTN_OK));
        SendMessageA(hDlg, DM_SETDEFID, BTN_OK, 0);
    }
        return FALSE;

    case WM_DESTROY:
    {
        dlgInfo = (AboutDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        if (dlgInfo != 0)
        {
            delete dlgInfo;
        }
        return TRUE;
    }

    case 0x0464:
        if (Main::cdROMversion != 0)
        {
            CloseMCI();
        }
        KillTimer(hDlg, kCreditTimer);
        KillTimer(hDlg, kAnimationTimer);
        return TRUE;

    case 0x0466:
        if (Main::cdROMversion != 0 && Main::musicOn != 0)
        {
            PlayAboutWave(hDlg, "theme.wav");
        }
        SetTimer(hDlg, kCreditTimer, 7000, 0);
        SetTimer(hDlg, kAnimationTimer, 200, 0);
        return TRUE;
    case WM_TIMER:
        if (wParam == kAnimationTimer)
        {
            HDC dc;
            int frame;

            // ClearOffscreen also computes the union of the old and new frames.
            // The credits use a solid palette color behind the moving sprite.
            buffalo_guy->ClearOffscreen(
                back, offscreen);
            memset(offscreen, 0x57, 5000);
            buffalo_guy->CopyObject(
                buffalo_guy, offscreen,
                back);
            dc = GetDC(hDlg);
            SelectPalette(dc, Main::hPal, 0);
            RealizePalette(dc);
            buffalo_guy->DrawAnimationObject(
                dc, back, offscreen);
            ReleaseDC(hDlg, dc);

            buffalo_guy->x += 10;
            frame = buffalo_guy->current_frame;
            if (frame < 4)
            {
                ++frame;
                if (frame > 3)
                {
                    frame = 0;
                }
                buffalo_guy->SetCurrentFrame((unsigned short)frame);
            }
            if (buffalo_guy->x > kBuffaloRight)
            {
                buffalo_guy->x = kBuffaloRight;
                if (random(10) == 0)
                {
                    buffalo_guy->SetCurrentFrame((unsigned short)(8 - random(3)));
                }
            }
        }
        else
        {
            // The slower timer cycles through 14 consecutive text resources.
            ++which_credit;
            if (which_credit > 13)
            {
                which_credit = 0;
            }
            {
                hText = LoadResource(
                    Main::hSuppInst,
                    FindResourceA(Main::hSuppInst,
                                  (LPCSTR)(0x5dc0 + which_credit),
                                  RT_RCDATA));
                text = (const char*)LockResource(hText);
                SetWindowTextA(GetDlgItem(hDlg, kCreditText), text);
                FreeResource(hText);
            }
        }
        return TRUE;

    case WM_ERASEBKGND:
    {
        HDC hDC = (HDC)wParam;
        RECT rect;
        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        if (GetUpdateRect(hDlg, &rect, 0) != 0)
        {
            FillRect(hDC, &rect, Main::hBackBrush);
        }
        return TRUE;
    }

    case WM_CTLCOLORDLG:
    {
        HDC hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, 0);
        SelectObject(hDC, Main::hFont);
        return (long)Main::hBackBrush;
    }

    case WM_CTLCOLORSTATIC:
    {
        HDC hDC = (HDC)wParam;
        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        SetBkMode(hDC, TRANSPARENT);
        SetTextColor(hDC, 0);
        SelectObject(hDC, Main::hSmallFont);
        return (long)Main::hBackBrush;
    }

    case WM_PAINT:
    {
        HDC hDC;
        Main::working = 1;
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        RealizePalette(hDC);
        dib = new DIBObj;
        dib->LoadRes(Main::hSuppInst, 30000);
        dib->Display(hDC);
        delete dib;
        dib = new DIBObj;
        dib->LoadRes(Main::hSuppInst, kCreditTimer);
        dib->Display(hDC);
        delete dib;
        EndPaint(hDlg, &ps);
        Main::working = 0;
    }
        return TRUE;

    case WM_DRAWITEM:
    {
        DRAWITEMSTRUCT* dis = (LPDRAWITEMSTRUCT)lParam;
        dlgInfo = (AboutDlgInfo*)GetWindowLongA(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);
        switch (dis->itemAction)
        {
        case ODA_DRAWENTIRE:
            switch (wParam)
            {
            case BTN_OK:
                dlgInfo->okUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if ((dis->itemState & ODS_SELECTED) != 0)
            {
                switch (wParam)
                {
                case BTN_OK:
                    dlgInfo->okDown.Display(dis->hDC);
                    break;
                }
            }
            else
            {
                switch (wParam)
                {
                case BTN_OK:
                    dlgInfo->okUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
        return TRUE;
    }

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case BTN_OK:
            GlobalUnlock(hoffscreen);
            GlobalFree(hoffscreen);
            FreeResource(hbuf);
            delete back;
            delete buffalo_guy;
            KillTimer(hDlg, kCreditTimer);
            KillTimer(hDlg, kAnimationTimer);
            if (Main::cdROMversion != 0)
            {
                CloseMCI();
            }
            EndDialog(hDlg, 1);
            break;
        }
        return TRUE;
    }

    return FALSE;
}

#pragma optimize("", on)
