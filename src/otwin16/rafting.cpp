#include "rafting.h"
#include "app/playback_status.h"
#include "gamevars.h"
#include "oregon.h"
#include "rndevent.h"
// A collision uses the event module to report lost supplies.
#include "random.h"
enum RaftResource {
    kRaftBackground = 3000, kFirstRaftImage = 3100, kCliffs = 3105, kCrash = 3106,
    CliffWidth = 72, CliffHeight = 76, LeftBank = 52, RightBank = 412, Top = 19
};
Rafting::Rafting()
{
    int i;

    rock_time = 0;
    collision = 0;
    background = new Image(Main::hSuppInst, raft_back_width, raft_back_height, kRaftBackground);
    hoffscreen = GlobalAlloc(GMEM_ZEROINIT, raft_max_frame_size);
    offscreen = (signed char huge *)GlobalLock(hoffscreen);

    hCrash = LoadResource(Main::hSuppInst,
        FindResource(Main::hSuppInst, MAKEINTRESOURCE(kCrash), RT_RCDATA));
    crash = (signed char huge *)LockResource(hCrash);

    hCliffs = LoadResource(Main::hSuppInst,
        FindResource(Main::hSuppInst, MAKEINTRESOURCE(kCliffs), RT_RCDATA));
    cliffs = (signed char huge *)LockResource(hCliffs);

    hcliffbi = GlobalAlloc(GMEM_FIXED, sizeof(BITMAPINFOHEADER) + 256 * sizeof(RGBQUAD));
    cliffbi = (BITMAPINFOHEADER *)GlobalLock(hcliffbi);

    // DIB_PAL_COLORS places an array of palette indexes after the header.
    WORD *pal;

    // Two rows of eight frames supply the left and right banks.
    cliffbi->biSize = sizeof(BITMAPINFOHEADER);
    cliffbi->biPlanes = 1;
    cliffbi->biBitCount = 8;
    cliffbi->biWidth = 576;
    cliffbi->biHeight = 152;
    cliffbi->biCompression = BI_RGB;
    cliffbi->biSizeImage = 576L * 152;
    cliffbi->biXPelsPerMeter = 0;
    cliffbi->biYPelsPerMeter = 0;
    cliffbi->biClrImportant = 0;
    cliffbi->biClrUsed = 256;

    // The bitmap uses the first 256 colors of the selected palette.
    pal = (WORD *)((char *)cliffbi + cliffbi->biSize);

    for (i = 0; i < 256; ++i) {
        *pal = i;
        pal++;
    }

    cliff_frame = 0;
    cliff_tic = 0;

    for (i = 0; i < (int)raft_num_objects; ++i)
        object[i] = new AnimationObject;

    little_raft = new AnimationObject;

    for (i = kFirstRaftImage; i < kCliffs; ++i) {
        hImage[i - kFirstRaftImage] = 0;
        hImage[i - kFirstRaftImage] = LoadResource(Main::hSuppInst,
            FindResource(Main::hSuppInst, (LPCSTR)i, RT_RCDATA));
        images[i - kFirstRaftImage] = (signed char huge *)LockResource(hImage[i - kFirstRaftImage]);
    }
    int w[5] = { 72, 54, 45, 62, 11 };
    int h[5] = { 61, 24, 23, 28, 11 };
    int f[5] = { 6, 7, 7, 7, 1 };          // frames in each image
    int t[5] = { 50, 125, 125, 125, 800 };  // ms per frame

    for (i = 0; i < (int)raft_num_objects; ++i) {
        object[i]->width = w[i];
        object[i]->height = h[i];
        object[i]->SetBits(images[i]);
        object[i]->SetTotalFrames(f[i]);
        object[i]->SetTicDelta(t[i]);
        object[i]->SetId(i);
        object[i]->SetTransparentColor(raft_trans_color);
        object[i]->SetDirection(0);
        object[i]->SetCurrentFrame(0);
        object[i]->x = 0;
        object[i]->y = 0;
        object[i]->SetStatus(0);
        object[i]->InitFrameBits();
    }

    object[raft]->x = 250;
    object[raft]->y = 210;
    object[raft]->SetStatus(1);
    object[raft]->InitFrameBits();

    little_raft_pos = 0;
    little_raft->y = 362;
    little_raft->x = 0;
    little_raft->SetStatus(1);
    little_raft->width = w[4];
    little_raft->height = h[4];
    little_raft->SetBits(images[4]);
    little_raft->SetTotalFrames(f[4]);
    little_raft->SetTicDelta(t[4]);
    little_raft->SetId(4);
    little_raft->SetTransparentColor(raft_trans_color);
    little_raft->SetDirection(0);
    little_raft->SetCurrentFrame(0);
    little_raft->InitFrameBits();

}
// Stop the crash sound before freeing its buffer and the sprite images.
Rafting::~Rafting()
{
    int i;
    sndPlaySound(NULL, 0);

    for (i = 0; i < (int)raft_num_objects; ++i) {
        delete object[i];
        UnlockResource(hImage[i]);
        FreeResource(hImage[i]);
    }
    delete little_raft;
    UnlockResource(hImage[4]);
    FreeResource(hImage[4]);
    GlobalUnlock(hoffscreen);
    GlobalFree(hoffscreen);
    GlobalUnlock(hcliffbi);
    GlobalFree(hcliffbi);
    UnlockResource(hCliffs);
    FreeResource(hCliffs);
    UnlockResource(hCrash);
    FreeResource(hCrash);
    delete background;
}

// Rebuild the rectangle at the old position before drawing the new frame.
void Rafting::RefreshObjects(HDC raftDC, int obj)
{
    int j;

    object[obj]->ClearOffscreen(*background, offscreen);

    for (j = raft_num_objects - 1; j >= 0; j--) {
        if (object[j]->GetStatus())
            object[j]->CopyObject(*object[obj], offscreen, *background);
    }

    object[obj]->DrawAnimationObject(raftDC, *background, offscreen);

}
// Steer five pixels per tick while the pointer lies outside the raft.
void Rafting::MoveRaft(HDC raftDC, int mouse_x)
{
    unsigned long timer = (long)timeGetTime();
    unsigned long tic = (long)object[raft]->GetLastTimeDrawn();
    if (timer - tic < object[raft]->GetTicDelta())
        return;

    object[raft]->SetLastTimeDrawn(timer);

    if (mouse_x < 0 && object[raft]->x > 20) {
        object[raft]->x -= 5;
        object[raft]->SetCurrentFrame(2);
#if __BORLANDC__ >= 0x500
        // BC5 otherwise folds the two left turns into a single branch.
        goto redraw;
    }
#else
    } else
#endif
    if (mouse_x >= 0 && object[raft]->x + object[raft]->width < mouse_x && object[raft]->x + object[raft]->width < 420) {
        object[raft]->x += 5;
        object[raft]->SetCurrentFrame(0);
#if __BORLANDC__ >= 0x500
        goto redraw;
    }
    if (mouse_x >= 0 && object[raft]->x > mouse_x && object[raft]->x > 20) {
#else
    } else if (mouse_x >= 0 && object[raft]->x > mouse_x && object[raft]->x > 20) {
#endif
        object[raft]->x -= 5;
        object[raft]->SetCurrentFrame(2);
    } else
        object[raft]->SetCurrentFrame(1);
    // Check for collisions even when the raft holds its course.
#if __BORLANDC__ >= 0x500
redraw:
#endif
    collision = CheckHit(raftDC);
    RefreshObjects(raftDC, raft);

}

int Rafting::MoveLittleRaft(HDC raftDC)
{
    int little_raft_path[60] = {
        540, 540, 540, 541, 541, 541, 542, 542, 542, 543,
        543, 544, 544, 544, 544, 546, 546, 546, 546, 548,
        548, 548, 550, 550, 548, 548, 547, 546, 545, 545,
        543, 543, 541, 539, 539, 537, 535, 535, 533, 533,
        530, 530, 528, 528, 527, 527, 525, 525, 524, 523,
        523, 524, 525, 525, 525, 526, 526, 526, 526, 526 };

    unsigned long timer = (long)timeGetTime();
    unsigned long tic = (long)little_raft->GetLastTimeDrawn();
    if (timer - tic < little_raft->GetTicDelta())
        return 0;

    little_raft->SetLastTimeDrawn(timer);
    little_raft->y -= 6;
    little_raft->x = little_raft_path[little_raft_pos] - raft_back_x + 1;
    ++little_raft_pos;

    little_raft->ClearOffscreen(*background, offscreen);

    little_raft->CopyObject(*little_raft, offscreen, *background);

    little_raft->DrawAnimationObject(raftDC, *background, offscreen);

    if (little_raft_pos == 57)
        return 1;

    // Earlier updates leave the marker in motion.
    return 0;

}
// Both banks advance together through eight columns of the cliff bitmap.
void Rafting::MoveCliffs(HDC raftDC)
{
    unsigned long timer = (long)timeGetTime();
#if __BORLANDC__ >= 0x500
    // BC5 uses a near conditional jump across a long block. The explicit
    // exits here and in the rock loops keep the short test used by BC3.1.
    if (timer - cliff_tic <= 300)
        return;
    {
#else
    if (timer - cliff_tic > 300) {
#endif
        cliff_tic = timer;
        StretchDIBits(raftDC, LeftBank, Top, CliffWidth, CliffHeight, cliff_frame * CliffWidth,
                      CliffHeight, CliffWidth, CliffHeight, cliffs, (BITMAPINFO *)cliffbi, DIB_PAL_COLORS, SRCCOPY);
        StretchDIBits(raftDC, RightBank, Top, CliffWidth, CliffHeight, cliff_frame * CliffWidth,
                      0, CliffWidth, CliffHeight, cliffs, (BITMAPINFO *)cliffbi, DIB_PAL_COLORS, SRCCOPY);

        ++cliff_frame;
        if (cliff_frame > 7)
            cliff_frame = 0;
    }
}

void Rafting::AddRock()
{
    int i, pos = -1;

    unsigned long timer = (long)timeGetTime();

    if (little_raft_pos > 50 || timer - rock_time < random(1000) + 2000)
        return;

    rock_time = timer;

    for (i = rock1; i < (int)raft_num_objects; ++i) {
        if (!object[i]->GetStatus())
            pos = i;
    }

#if __BORLANDC__ >= 0x500
    if (pos != -1) {
#else
    if (pos == -1)
        return;
#endif

    // endy holds the path number until this slot leaves the screen.
    int path = random(12);
    object[pos]->x = 0;
    object[pos]->endy = path;
    object[pos]->y = 10;
    object[pos]->SetStatus(1);
    object[pos]->SetDirection(random(2));
    object[pos]->InitFrameBits();
#if __BORLANDC__ >= 0x500
    }
#endif

}
#pragma option -Od  // Keep the separate frame updates for each height.
void Rafting::MoveRocks(HDC raftDC)
{
    int i;
    unsigned long timer = (long)timeGetTime();
    unsigned long tic;
    long startx[12] = { 175, 200, 225, 240, 250, 255, 265, 270, 280, 290, 310, 340 };
    long endx[12] = { 55, 85, 115, 145, 175, 240, 280, 295, 325, 355, 385, 415 };
    long slope, inter;

    for (i = rock1; i <= rock3; ++i) {
#if __BORLANDC__ >= 0x500
        if (!object[i]->GetStatus())
            continue;
        {
#else
        if (object[i]->GetStatus()) {
#endif
            tic = (long)object[i]->GetLastTimeDrawn();
#if __BORLANDC__ >= 0x500
            if (timer - tic <= object[i]->GetTicDelta())
                continue;
            {
#else
            if (timer - tic > object[i]->GetTicDelta()) {
#endif
                object[i]->SetLastTimeDrawn(timer);

                if (object[i]->y < 70) {
                    object[i]->y += 3;
                    object[i]->SetCurrentFrame(6);
                } else
                if (object[i]->y < 90) {
                    object[i]->y += 4;
                    object[i]->SetCurrentFrame(5);
                } else
                if (object[i]->y < 110) {
                    object[i]->y += 5;
                    object[i]->SetCurrentFrame(4);
                } else
                if (object[i]->y < 125) {
                    object[i]->y += 6;
                    object[i]->SetCurrentFrame(3);
                } else
                if (object[i]->y < 135) {
                    object[i]->y += 7;
                    object[i]->SetCurrentFrame(2);
                } else {
#if __BORLANDC__ >= 0x500
                    int frame = object[i]->y < 145 ? 1 : 0;
                    object[i]->y += 7;
                    object[i]->SetCurrentFrame(frame);
#else
                    if (object[i]->y < 145) {
                        object[i]->y += 7;
                        object[i]->SetCurrentFrame(1);
                    } else {
                        object[i]->y += 7;
                        object[i]->SetCurrentFrame(0);
                    }
#endif
                }

                // Each path joins a point near the horizon to the bottom edge.
                // The start and end arrays are in screen coordinates. The
                // playfield starts 55 pixels to the right of the window edge.
                // Work in hundredths of a pixel to keep the slope integral.
                slope = -27500L / ((endx[object[i]->endy] - 55) - (startx[object[i]->endy] - 55));
                inter = -1000L - slope * (startx[object[i]->endy] - 55);

                object[i]->x = (int)((-object[i]->y * 100L - inter) / slope);

                if (object[i]->x + object[i]->width > 430)
                    object[i]->x = 430 - object[i]->width;

                if (object[i]->y > 275) {
                    object[i]->SetStatus(0);
                    rock_time = (long)timeGetTime();
                    object[i]->ClearOffscreen(*background, offscreen);
                    for (int j = 0; j < (int)raft_num_objects; ++j)
                        if (object[j]->GetStatus() && i != j)
                            object[j]->CopyObject(*object[i], offscreen, *background);
                    // Repaint the other sprites under the departing rock.

                    object[i]->DrawAnimationObject(raftDC, *background, offscreen);
                } else {
                    collision = CheckHit(raftDC);
                    RefreshObjects(raftDC, i);
                }
            }
        }
    }
}
#pragma option -O-

int Rafting::CheckHit(HDC raftDC)
{
    int hit = 0, i;
    // Each horizontal inset follows the narrower outline near the top of the rock.
    int rx, ry, rw, rh;
    int bx, by, bh, bw;

    rx = object[raft]->x;
    ry = object[raft]->y;
    rw = object[raft]->width;
    rh = object[raft]->height;

    for (i = rock1; i <= rock3; ++i) {
#if __BORLANDC__ >= 0x500
        if (!object[i]->GetStatus())
            continue;
        {
#else
        if (object[i]->GetStatus()) {
#endif
            bx = object[i]->x;
            by = object[i]->y;
            bw = object[i]->width;
            bh = object[i]->height;
            if (ry + rh - 1 < by + 10 || by + bh - 10 < ry)
                continue;
            if (ry + rh - 1 < by + 20 && (rx + rw - 1 < bx + 30 || bx + bw - 31 < rx))
                continue;
            if (ry + rh - 1 < by + 30 && (rx + rw - 1 < bx + 20 || bx + bw - 21 < rx))
                continue;
            if (ry + rh - 1 < by + 35 && (rx + rw - 1 < bx + 15 || bx + bw - 16 < rx))
                continue;
            if (by + bh - 21 > ry && (rx + rw - 1 < bx + 10 || bx + bw - 11 < rx))
                continue;
            if (by + bh - 21 <= ry)
                continue;
            if (rx + rw / 2 < bx + bw / 2)
                object[raft]->SetCurrentFrame(3);
            else
                object[raft]->SetCurrentFrame(5);

            RefreshObjects(raftDC, raft);
            hit = i;
            if (Main::soundOn) {
                if (Main::cdROMversion)
                    CloseMCI();
                sndPlaySound(NULL, 0);
                sndPlaySound((LPCSTR)crash, SND_ASYNC | SND_MEMORY);
            }

            // Keep testing the other rocks. If two overlap the raft,
            // the last occupied slot becomes the collision reported
            // to the message loop.
        }
    }

    // Zero means the raft cleared all active rocks.
    // The active slots start at rock1.
    return hit;

}

// The playfield and the small raft at the side advance on separate clocks.
// A collision pauses both until the player dismisses the report.

// Dispatch messages until the marker reaches the last bend or the party dies.
// Leave WM_QUIT in the queue for the main window.
int Rafting::RaftMessageLoop(HWND hNonModalDlg)
{
    MSG msg;
    int flag = 1;

    PALETTEENTRY cycle[num_water_colors];
    PALETTEENTRY temp;
    int i;
    int just_crashed = 0;

    // Rotate the entries without changing the bitmap pixels.
    GetPaletteEntries(Main::hPal, clr_water_cycle, num_water_colors, cycle);
    cycle_tic = 0;

    if (Main::cdROMversion && Main::soundOn) {
        OpenMCI(hNonModalDlg, "wtrrush.wav");
        PlayMCI();
    }
    while (!raft_done) {
        if (PeekMessage(&msg, 0, 0, 0, PM_NOREMOVE)) {
            if (msg.message == WM_QUIT) {
                raft_done = 1;
                flag = 0;
            } else {
                PeekMessage(&msg, 0, 0, 0, PM_REMOVE);
                if (!TranslateAccelerator(msg.hwnd, Main::hAccelerators, &msg))
                    if (!IsDialogMessage(hNonModalDlg, &msg)) {
                        TranslateMessage(&msg);
                        DispatchMessage(&msg);
                    }
            }

        } else
        if (animate == 1) {
            unsigned long timer = (long)timeGetTime();

            if (timer - cycle_tic > 120) {
                cycle_tic = timer;
                temp = cycle[0];
                for (i = 0; i < num_water_colors - 1; ++i)
                    cycle[i] = cycle[i + 1];

                cycle[num_water_colors - 1] = temp;
                AnimatePalette(Main::hPal, clr_water_cycle, num_water_colors, cycle);
            }
            if (!collision) {
                MoveRaft(raftDC, raft_x - raft_back_x);
                MoveCliffs(raftDC);
                raft_done = MoveLittleRaft(raftDC);
                AddRock();
                MoveRocks(raftDC);
                just_crashed = 0;
            } else
            if (!just_crashed) {
                just_crashed = 1;
                signed char *stuff = (signed char *)raftaccident();
                OTMessageBox(hNonModalDlg, stuff, OT_TEXT_ROCK_HIT, MB_OK);
                sndPlaySound(NULL, 0);
                if (Game::usergame->GetHealthCondition(0) != dead) {
                    if (Main::cdROMversion && Main::soundOn) {
                        OpenMCI(hNonModalDlg, "wtrrush.wav");
                        PlayMCI();
                    }
                    object[raft]->SetCurrentFrame(1);
                    object[collision]->SetStatus(0);
                    object[collision]->ClearOffscreen(*background, offscreen);
                    object[raft]->CopyObject(*object[collision], offscreen, *background);
                    object[collision]->DrawAnimationObject(raftDC, *background, offscreen);
                    rock_time = (long)timeGetTime();
                } else
                    raft_done = 1;

                collision = 0;
            }
        }
    }

    // The dialog stays open while its owner handles the result.
    // Stop the loop before returning to that window.

    sndPlaySound(NULL, SND_ASYNC | SND_LOOP);
    if (Main::cdROMversion)
        CloseMCI();
    return flag;
}


void InitRaftDlg(HWND hDlg);
void PaintRaftDlg(HWND hDlg, Rafting *rafting);

// Track the horizontal mouse position and pause the river animation and
// audio together when the game is interrupted.
// Keep a device context between paints for the idle loop.
// WM_PAINT reacquires it after the background is restored.

int far pascal RaftDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam)
{
    int i;

    Rafting *rafting;

    switch (iMsg) {
    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        Main::hNonModalDlg = hDlg;
        InitRaftDlg(hDlg);
        return FALSE;

    case WM_DESTROY:
        rafting = (Rafting *)GetWindowLong(hDlg, DWL_USER);
        ReleaseDC(hDlg, rafting->raftDC);
        delete rafting;
        return TRUE;

    case WM_SETCURSOR:
        if (Main::working) {
            SetCursor(LoadCursor(0, IDC_WAIT));
            return TRUE;
        } else
        if (GetClassWord(wParam, GCW_HCURSOR)) {
            SetCursor(GetClassWord(wParam, GCW_HCURSOR));
            return TRUE;
        } else
            return FALSE;

    // MM_MCINOTIFY also arrives when a previous play request ends.
    // Resume only when sound is still enabled.
    case MM_MCINOTIFY:
        rafting = (Rafting *)GetWindowLong(hDlg, DWL_USER);
        if (Main::cdROMversion && Main::soundOn)
            PlayMCI();

        return TRUE;
    // Moving the pointer steers horizontally. The animation advances the river.
    case WM_MOUSEMOVE:
        rafting = (Rafting *)GetWindowLong(hDlg, DWL_USER);
        rafting->raft_x = LOWORD(lParam);
        return FALSE;

    case OTM_PAUSE:
    case OTM_PAUSE_AUDIO:
        rafting = (Rafting *)GetWindowLong(hDlg, DWL_USER);
        rafting->animate = 0;
        if (Main::cdROMversion)
            CloseMCI();
        sndPlaySound(NULL, 0);
        return TRUE;
    // Resume animation immediately. Restart the river sound only if the game is visible.
    case OTM_MENU_CLOSE:
    case OTM_RESTART_TIMER:
        rafting = (Rafting *)GetWindowLong(hDlg, DWL_USER);
        rafting->animate = 1;
        if (IsWindowVisible(hDlg) &&
            !IsIconic(GetParent(hDlg)) &&
            Main::cdROMversion &&
            Main::soundOn &&
            !PlaybackStatus::mci_playing) {
            OpenMCI(hDlg, "wtrrush.wav");
            PlayMCI();
        }
        return TRUE;

    case WM_ERASEBKGND:
        RECT rect;
        SelectPalette(wParam, Main::hPal, FALSE);
        RealizePalette(wParam);
        GetClientRect(hDlg, &rect);
        FillRect(wParam, &rect, Main::hBackBrush);
        return TRUE;

    case WM_PAINT:
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        rafting = (Rafting *)GetWindowLong(hDlg, DWL_USER);
        ReleaseDC(hDlg, rafting->raftDC);
        PaintRaftDlg(hDlg, rafting);
        rafting->raftDC = GetDC(hDlg);
        SelectPalette(rafting->raftDC, Main::hPal, FALSE);
        UnrealizeObject(Main::hPal);
        RealizePalette(rafting->raftDC);
        for (i = 0; i < (int)raft_num_objects; ++i)
            rafting->RefreshObjects(rafting->raftDC, i);
        // The small raft has a separate update rectangle outside the regular sprite list.
        rafting->little_raft->ClearOffscreen(*rafting->background,
                                             rafting->offscreen);
        rafting->little_raft->CopyObject(*rafting->little_raft,
                                         rafting->offscreen,
                                         *rafting->background);
        rafting->little_raft->DrawAnimationObject(rafting->raftDC,
                                                 *rafting->background,
                                                 rafting->offscreen);
        Main::working = 0;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_COMMAND:
#if __BORLANDC__ == 0x410
        switch (wParam) {
        default:
            break;
        }
#endif
        return TRUE;
    // Completion always returns to the parent. Only survivors get the success dialog.
    case OTM_START_RAFTING:
        rafting = (Rafting *)GetWindowLong(hDlg, DWL_USER);
        if (rafting->RaftMessageLoop(hDlg)) {
            if (Game::usergame->PeopleCount() > 0)
                OTMessageBox(hDlg, OT_TEXT_RAFT_SUCCESS, "Rafting End", MB_OK);

            PostMessage(GetParent(hDlg), OTM_RAFTING_FINISHED, 0, 0);
        }
        return TRUE;
    }

    return FALSE;
}

// Size the dialog before creating its animation. The stored window
// pointer then remains available to the idle loop and paint handler.
#if __BORLANDC__ >= 0x500
// Starting the function in 386 mode changes the BC5 string offset.
#pragma option -2
#endif

void InitRaftDlg(HWND hDlg)
{
    int dlgXUnit, dlgYUnit;
    RECT parentRect;
    POINT pt;

    Rafting *rafting;
#if __BORLANDC__ >= 0x500
#pragma option -3
#endif

    GetClientRect(GetParent(hDlg), &parentRect);
    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());

    // Inset the playfield by ten pixels on each side.
    // Client coordinates are already in pixels. The base units read
    // above do not scale these margins.
    pt.x = parentRect.left + 10;
    pt.y = parentRect.top + 10;
    SetWindowPos(hDlg, 0, pt.x, pt.y,
                 Width(parentRect) - 20,
                 Height(parentRect) - 20,
                 SWP_NOZORDER);
    GetClientRect(hDlg, &parentRect);

    // The CD passes the null constructor pointer as two word pushes.
#pragma option -2
    if ((rafting = new Rafting) == 0) {
        MessageBox(GetParent(hDlg), OT_TEXT_RAFT_ALLOC,
                   "InitRaftDlg", 0);
        PostQuitMessage(0);
        return;
    }
#pragma option -3
    rafting->start_animation = 0;
    timeBeginPeriod(15);

    rafting->raftDC = GetDC(hDlg);
    SelectPalette(rafting->raftDC, Main::hPal, 0);
    RealizePalette(rafting->raftDC);
    rafting->animate = 1;
    rafting->raft_done = 0;

    SetWindowLong(hDlg, DWL_USER, (LONG)rafting);
}


// Restore the full playfield before the next animation update.
// The caller redraws the individual objects over this background.
void PaintRaftDlg(HWND hDlg, Rafting *rafting)
{
    tagPAINTSTRUCT ps;
    HDC hDC;

    hDC = BeginPaint(hDlg, &ps);
    SelectPalette(hDC, Main::hPal, 0);
    RealizePalette(hDC);

    rafting->background->DrawImage(hDC, raft_back_x, raft_back_y);

    rafting->start_animation = 1;

    EndPaint(hDlg, &ps);
}
