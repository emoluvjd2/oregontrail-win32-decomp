// SCORE.CPP. Tally the party's score at the end of the trail.
#include <stdlib.h>
#include <string.h>
#include "otctrl.h"
#include "gamevars.h"
#include "legends.h"
#include "score.h"
// The score sheet pairs eight descriptions with eight point values.
enum {
    kFirstScoreControl = 7001, kLegendNotice, kArrivalDate,
    kPeopleLine, kWagonLine, kOxenLine, kPartsLine,
    kClothingLine, kBulletLine, kFoodLine, kCashLine,
    kPeoplePoints, kWagonPoints, kOxenPoints, kPartsPoints,
    kClothingPoints, kBulletPoints, kFoodPoints, kCashPoints,
    kOccupationLine = 7021, kSubTotal = 7023, kMultiplier, kTotalScore
};

struct ScoreDlgInfo {
    DIBObj okUp;
    DIBObj okDown;
    DIBObj backDIB;
};
typedef char ScoreDlgSize[sizeof(ScoreDlgInfo) == 84 ? 1 : -1];

void InitScoreDlg(HWND hDlg);

// Draw a rule above the subtotal and final score. The static controls
// display the calculation over a single background bitmap.
// OK requests the title screen before ending the dialog. WM_DESTROY
// releases the two button images and the background.
int far pascal ScoreDlgProc(HWND hDlg, unsigned short iMsg,
                            unsigned short wParam, long lParam)
{
    ScoreDlgInfo *dlgInfo;

    switch (iMsg) {

    case WM_INITDIALOG:
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        Main::hNonModalDlg = hDlg;
        InitScoreDlg(hDlg);
        return TRUE;

    case WM_DESTROY:
        dlgInfo = (ScoreDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        delete dlgInfo;
        break;

    case WM_SETCURSOR:
        if (Main::working) {
            SetCursor(LoadCursor(0, IDC_WAIT));
            return TRUE;
        } else {
            if (GetClassWord(wParam, GCW_HCURSOR)) {
                SetCursor(GetClassWord(wParam, GCW_HCURSOR));
                return TRUE;
            } else
                return FALSE;
        }

    case WM_ERASEBKGND:
        // WM_PAINT covers the client area.
        return TRUE;

    case WM_CTLCOLOR:
        // Use the larger font for the headings and the final score.
        SelectPalette(wParam, Main::hPal, 0);
        RealizePalette(wParam);
        SetBkMode(wParam, TRANSPARENT);
        SetTextColor(wParam, 0);
#if __BORLANDC__ == 0x410
        unsigned int id = GetWindowWord(LOWORD(lParam), GWW_ID);
#else
        // BC5 rejects initializers that later case labels bypass.
        unsigned int id;
        id = GetWindowWord(LOWORD(lParam), GWW_ID);
#endif
        if (HIWORD(lParam) == CTLCOLOR_BTN ||
            id == kFirstScoreControl ||
            id == kLegendNotice ||
            id == kArrivalDate ||
            id == kTotalScore)
            SelectObject(wParam, Main::hFont);
        else
            SelectObject(wParam, Main::hSmallFont);
        return Main::hBackBrush;

    case WM_PAINT:
        HDC hDC;
        HPEN hPen;
        RECT controlRect;
        POINT pt;
        PAINTSTRUCT ps;
        Main::working = 1;
        SetCursor(LoadCursor(0, IDC_WAIT));
        hDC = BeginPaint(hDlg, &ps);
        SelectPalette(hDC, Main::hPal, 0);
        UnrealizeObject(Main::hPal);
        RealizePalette(hDC);
        SelectObject(hDC, Main::hFont);
        SetTextColor(hDC, 0);

        dlgInfo = (ScoreDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        dlgInfo->backDIB.Display(hDC, 0, 0);

        hPen = GetStockObject(BLACK_PEN);
        SelectObject(hDC, hPen);
        GetWindowRect(GetDlgItem(hDlg, kSubTotal), &controlRect);
        pt.x = controlRect.left; pt.y = controlRect.top - 1;
        ScreenToClient(hDlg, &pt);
        MoveTo(hDC, pt.x, pt.y);
        LineTo(hDC, pt.x + Width(controlRect), pt.y);

        GetWindowRect(GetDlgItem(hDlg, kTotalScore), &controlRect);
        pt.x = controlRect.left; pt.y = controlRect.top - 1;
        ScreenToClient(hDlg, &pt);
        MoveTo(hDC, pt.x, pt.y);
        LineTo(hDC, pt.x + Width(controlRect), pt.y);
        EndPaint(hDlg, &ps);
        Main::working = 0;
        SetCursor(LoadCursor(0, IDC_ARROW));
        return TRUE;

    case WM_DRAWITEM:
#if __BORLANDC__ == 0x410
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
#else
        DRAWITEMSTRUCT *dis;
        dis = (LPDRAWITEMSTRUCT)lParam;
#endif
        dlgInfo = (ScoreDlgInfo *)GetWindowLong(hDlg, DWL_USER);
        SelectPalette(dis->hDC, Main::hPal, 0);
        RealizePalette(dis->hDC);
        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case BTN_OK:
                dlgInfo->okUp.Display(dis->hDC, 0, 0);
                break;
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                switch (wParam) {
                case BTN_OK:
                    dlgInfo->okDown.Display(dis->hDC, 0, 0);
                    break;
                }
            } else {
                // Releasing OK restores the raised image.
                switch (wParam) {
                case BTN_OK:
                    dlgInfo->okUp.Display(dis->hDC, 0, 0);
                    break;
                }
            }
            break;
        }
        return TRUE;

    case WM_COMMAND:
        // Let the main window handle the transition after EndDialog.
        if (wParam == BTN_OK) {
            PostMessage(GetParent(hDlg), OTM_SHOW_TITLE, 0, 0);
            EndDialog(hDlg, 0);
        }
    }
    return FALSE;
}

#if __BORLANDC__ >= 0x500
// BC5 needs separate constructor result loads on success and failure.
#pragma option -Od
#endif
// Score the party and supplies, apply the occupation bonus and update
// Legends. Each entry in points supplies one row of the score sheet.
// The multiplier is in tenths. The final division discards any fraction.
void InitScoreDlg(HWND hDlg)
{
    int i;
    int dlgXUnit, dlgYUnit;
    signed char text[100];

    RECT parentRect;
    POINT pt;

    long points[8];
    long subTotal;
    int bonus, peopleBonus;
    long totalScore;
    LegendList legends;
    ScoreDlgInfo *dlgInfo;

    // Inset the score sheet ten pixels from the edges of the
    // main window. The controls scale with the system font.
    GetClientRect(GetParent(hDlg), &parentRect);
    dlgXUnit = LOWORD(GetDialogBaseUnits());
    dlgYUnit = HIWORD(GetDialogBaseUnits());
    pt.x = parentRect.left + 10;
    pt.y = parentRect.top + 10;
    SetWindowPos(hDlg, 0, pt.x, pt.y,
                 Width(parentRect) - 20,
                 Height(parentRect) - 20,
                 SWP_NOZORDER);
    GetClientRect(hDlg, &parentRect);

    // The OK button lies outside the numbered range of scoring controls.
    for (i = kFirstScoreControl; i <= kTotalScore; ++i)
        MapDlgControl(hDlg, i, dlgXUnit, dlgYUnit);
    MapDlgControl(hDlg, BTN_OK, dlgXUnit, dlgYUnit);

    // The score sheet awards points for four health levels.
    if (Game::usergame->GetGroupHealthID() == goodhealth)
        peopleBonus = good_health_score;
    if (Game::usergame->GetGroupHealthID() == fairhealth)
        peopleBonus = fair_health_score;
    if (Game::usergame->GetGroupHealthID() == poorhealth)
        peopleBonus = poor_health_score;
    if (Game::usergame->GetGroupHealthID() == verypoorhealth)
        peopleBonus = very_poor_health_score;
    points[0] = Game::usergame->PeopleCount() * peopleBonus;
    points[1] = wagon_score;
    points[2] = Game::usergame->GetOxen() * oxen_score;
    points[3] = (Game::usergame->GetWheels() + Game::usergame->GetAxles() +
                 Game::usergame->GetTongues()) * spare_parts_score;
    points[4] = Game::usergame->GetClothing() * clothing_score;
    points[5] = Game::usergame->GetBullets() / bullet_score;
    points[6] = Game::usergame->GetTotalFood() / food_score;
    points[7] = (Game::usergame->GetMoney() / 100) / money_score;
    subTotal = 0;
    for (i = 0; i < 8; ++i)
        subTotal += points[i];
    if (Game::usergame->GetOccupation() == banker)
        bonus = banker_bonus;
    else if (Game::usergame->GetOccupation() == blacksmith)
        bonus = blacksmith_bonus;
    else if (Game::usergame->GetOccupation() == carpenter)
        bonus = carpenter_bonus;
    else if (Game::usergame->GetOccupation() == doctor)
        bonus = doctor_bonus;
    else if (Game::usergame->GetOccupation() == farmer)
        bonus = farmer_bonus;
    else if (Game::usergame->GetOccupation() == merchant)
        bonus = merchant_bonus;
    else if (Game::usergame->GetOccupation() == saddlemaker)
        bonus = saddlemaker_bonus;
    else
        bonus = teacher_bonus;
    totalScore = subTotal * bonus / 10;

    if (Main::enableLegends != 0) {
        // Hide the notice if the party falls short of the high scores.
        legends.Load();
        if (legends.AddScore((signed char *)Game::usergame->GetName(0), totalScore) == 0) {
            ShowWindow(GetDlgItem(hDlg, kLegendNotice), SW_HIDE);
        }
    }

    GetWindowText(GetDlgItem(hDlg, kArrivalDate), text, sizeof(text));
    strcat(text, Game::usergame->SimTime.GetDate());
    LoadString(Main::hInstance, 530,
               (LPSTR)text + strlen(text), sizeof(text) - strlen(text) - 1);
    SetWindowText(GetDlgItem(hDlg, kArrivalDate), text);

    // The left column explains the calculation. The right shows the points.
    memset(text, 0, sizeof(text));
    itoa(Game::usergame->PeopleCount(), text, 10);
    LoadString(Main::hInstance, 531,
               (LPSTR)text + strlen(text), sizeof(text) - strlen(text) - 1);
    LoadString(Main::hInstance, Game::usergame->GetGroupHealthID() + 176,
               (LPSTR)text + strlen(text),
               sizeof(text) - strlen(text) - 1);
    LoadString(Main::hInstance, 532,
               (LPSTR)text + strlen(text), sizeof(text) - strlen(text) - 1);
    itoa(peopleBonus, (LPSTR)text + strlen(text), 10);
    strcat(text, "  =  ");
    SetWindowText(GetDlgItem(hDlg, kPeopleLine), text);
    memset(text, 0, sizeof(text));
    itoa(points[0], text, 10);
    SetWindowText(GetDlgItem(hDlg, kPeoplePoints), text);

    // The wagon earns a fixed number of points.
    memset(text, 0, sizeof(text));
    LoadString(Main::hInstance, 538, text, 99);
    itoa(wagon_score, (LPSTR)text + strlen(text), 10);
    strcat(text, "  =  ");
    SetWindowText(GetDlgItem(hDlg, kWagonLine), text);
    itoa(points[1], text, 10);
    SetWindowText(GetDlgItem(hDlg, kWagonPoints), text);

    // The team earns points for individual oxen, including an unpaired ox.
    memset(text, 0, sizeof(text));
    itoa(Game::usergame->GetOxen(), text, 10);
    LoadString(Main::hInstance, 533,
               (LPSTR)text + strlen(text), sizeof(text) - strlen(text) - 1);
    itoa(oxen_score, (LPSTR)text + strlen(text), 10);
    strcat(text, "  =  ");
    SetWindowText(GetDlgItem(hDlg, kOxenLine), text);
    itoa(points[2], text, 10);
    SetWindowText(GetDlgItem(hDlg, kOxenPoints), text);

    // Wheels, axles and tongues all earn the same rate.
    memset(text, 0, sizeof(text));
    itoa(Game::usergame->GetWheels() + Game::usergame->GetAxles() +
         Game::usergame->GetTongues(), text, 10);
    LoadString(Main::hInstance, 534,
               (LPSTR)text + strlen(text), sizeof(text) - strlen(text) - 1);
    itoa(spare_parts_score, (LPSTR)text + strlen(text), 10);
    strcat(text, "  =  ");
    SetWindowText(GetDlgItem(hDlg, kPartsLine), text);
    itoa(points[3], text, 10);
    SetWindowText(GetDlgItem(hDlg, kPartsPoints), text);

    // Clothing is counted in complete sets.
    memset(text, 0, sizeof(text));
    itoa(Game::usergame->GetClothing(), text, 10);
    LoadString(Main::hInstance, 535,
               (LPSTR)text + strlen(text), sizeof(text) - strlen(text) - 1);
    itoa(clothing_score, (LPSTR)text + strlen(text), 10);
    strcat(text, "  =  ");
    SetWindowText(GetDlgItem(hDlg, kClothingLine), text);
    itoa(points[4], text, 10);
    SetWindowText(GetDlgItem(hDlg, kClothingPoints), text);

    // Only complete groups of bullets count.
    memset(text, 0, sizeof(text));
    itoa(Game::usergame->GetBullets(), text, 10);
    LoadString(Main::hInstance, 536,
               (LPSTR)text + strlen(text), sizeof(text) - strlen(text) - 1);
    itoa(bullet_score, (LPSTR)text + strlen(text), 10);
    strcat(text, "  =  ");
    SetWindowText(GetDlgItem(hDlg, kBulletLine), text);
    itoa(points[5], text, 10);
    SetWindowText(GetDlgItem(hDlg, kBulletPoints), text);

    // Combine the food supplies before counting whole groups.
    memset(text, 0, sizeof(text));
    itoa(Game::usergame->GetTotalFood(), text, 10);
    LoadString(Main::hInstance, 537,
               (LPSTR)text + strlen(text), sizeof(text) - strlen(text) - 1);
    itoa(food_score, (LPSTR)text + strlen(text), 10);
    strcat(text, "  =  ");
    SetWindowText(GetDlgItem(hDlg, kFoodLine), text);
    itoa(points[6], text, 10);
    SetWindowText(GetDlgItem(hDlg, kFoodPoints), text);

    // Money is stored in cents. The original prints the remainder without padding.
    memset(text, 0, sizeof(text));
    text[0] = '$';
    itoa(Game::usergame->GetMoney() / 100, text + 1, 10);
    strcat(text, ".");
    itoa(Game::usergame->GetMoney() % 100, (LPSTR)text + strlen(text), 10);
    strcat(text, " / ");
    itoa(money_score, (LPSTR)text + strlen(text), 10);
    strcat(text, "  =  ");
    SetWindowText(GetDlgItem(hDlg, kCashLine), text);
    itoa(points[7], text, 10);
    SetWindowText(GetDlgItem(hDlg, kCashPoints), text);

    // Show the unadjusted sum above the occupation multiplier.
    memset(text, 0, sizeof(text));
    itoa(subTotal, text, 10);
    SetWindowText(GetDlgItem(hDlg, kSubTotal), text);

    // Multipliers are in tenths. Omit the decimal point for whole numbers.
    memset(text, 0, sizeof(text));
    LoadString(Main::hInstance, Game::usergame->GetOccupationName(),
               text, 99);
    strcat(text, " bonus x ");
    SetWindowText(GetDlgItem(hDlg, kOccupationLine), text);
    memset(text, 0, sizeof(text));
    itoa(bonus / 10, text, 10);
    if (bonus % 10 != 0) {
        strcat(text, ".");
        itoa(bonus % 10, (LPSTR)text + strlen(text), 10);
    }
    SetWindowText(GetDlgItem(hDlg, kMultiplier), text);

    // Display the same integer score submitted to Legends.
    memset(text, 0, sizeof(text));
    itoa(totalScore, text, 10);
    SetWindowText(GetDlgItem(hDlg, kTotalScore), text);

    // The allocation error in both releases names the Willamette Valley dialog.
    dlgInfo = new ScoreDlgInfo;
    if (dlgInfo == 0) {
        MessageBox(GetParent(hDlg), OT_TEXT_DIALOG_ALLOC,
                   "WillVallDlgProc", MB_OK);
        PostQuitMessage(0);
        return;
    }
    dlgInfo->okUp.LoadRes(Main::hInstance, kOKUp);
    dlgInfo->okDown.LoadRes(Main::hInstance, kOKDown);
    dlgInfo->backDIB.LoadRes(Main::hSuppInst, 1401);
    SetWindowLong(hDlg, DWL_USER, (LONG)dlgInfo);

    SetFocus(GetDlgItem(hDlg, BTN_OK));
    SendMessage(hDlg, DM_SETDEFID, BTN_OK, 0);
}
