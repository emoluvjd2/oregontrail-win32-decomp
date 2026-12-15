// TRAVEL.CPP. Owner-drawn buttons for the travel dialog.
#define WIN32_LEAN_AND_MEAN
#include "travel.h"
#include "../app/main.h"

TravelClass *TravelClass::traveling;

#pragma optimize("s", off)
#pragma optimize("t", on)

#include "travel_buttons.inl"

// TRAVEL.CPP, lines 2226-2249.
// Only a selection change can draw the pressed image. On release or
// a full repaint, choose the disabled or normal image.
void DrawBtn(HWND hDlg, LPDRAWITEMSTRUCT dis, UINT id)
{
    SelectPalette(dis->hDC, Main::hPal, 0);
    RealizePalette(dis->hDC);

    switch (dis->itemAction) {
    case ODA_DRAWENTIRE:
        if (dis->itemState & ODS_DISABLED) {
            TravelClass::traveling->DrawBtnDim(dis->hDC, id);
        } else {
            TravelClass::traveling->DrawBtnUp(dis->hDC, id);
        }
        break;

    case ODA_SELECT:
        if (dis->itemState & ODS_SELECTED) {
            TravelClass::traveling->DrawBtnDown(dis->hDC, id);
            break;
        }
        if (dis->itemState & ODS_DISABLED) {
            TravelClass::traveling->DrawBtnDim(dis->hDC, id);
        } else {
            TravelClass::traveling->DrawBtnUp(dis->hDC, id);
        }
        break;
    }
}

#pragma optimize("", on)
