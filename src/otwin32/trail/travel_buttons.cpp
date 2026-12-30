// TRAVEL.CPP. Owner-drawn buttons for the travel dialog.
#define WIN32_LEAN_AND_MEAN
#include "travel.h"
#include "../app/main.h"

TravelClass* TravelClass::traveling;

// TRAVEL.CPP, lines 867-921.
// Disabled controls use a separate bitmap for each travel command.
void TravelClass::DrawBtnDim(HDC hDC, UINT id)
{
    switch (id) {
    case ID_DROP:
        dropBtnDim.Display(hDC);
        break;
    case ID_GUIDE:
        guideBtnDim.Display(hDC);
        break;
    case ID_STATUS:
        statusBtnDim.Display(hDC);
        break;
    case ID_FILLING:
        fillingBtnDim.Display(hDC);
        break;
    case ID_MEAGER:
        meagerBtnDim.Display(hDC);
        break;
    case ID_BARE_BONES:
        bareBonesBtnDim.Display(hDC);
        break;
    case ID_STORE:
        storeBtnDim.Display(hDC);
        break;
    case ID_TRADE:
        tradeBtnDim.Display(hDC);
        break;
    case ID_TALK:
        talkBtnDim.Display(hDC);
        break;
    case ID_REST:
        restBtnDim.Display(hDC);
        break;
    case ID_STEADY:
        steadyBtnDim.Display(hDC);
        break;
    case ID_STRENUOUS:
        strenuousBtnDim.Display(hDC);
        break;
    case ID_GRUELING:
        gruelingBtnDim.Display(hDC);
        break;
    case ID_HUNT:
        huntBtnDim.Display(hDC);
        break;
    case ID_CONTINUE:
        continueBtnDim.Display(hDC);
        break;
    case ID_TIMEOUT:
        timeoutBtnDim.Display(hDC);
        break;
    }
}

// TRAVEL.CPP, lines 926-980.
// Show the pressed bitmap for the selected command until release.
void TravelClass::DrawBtnDown(HDC hDC, UINT id)
{
    switch (id) {
    case ID_DROP:
        dropBtnDown.Display(hDC);
        break;
    case ID_GUIDE:
        guideBtnDown.Display(hDC);
        break;
    case ID_STATUS:
        statusBtnDown.Display(hDC);
        break;
    case ID_FILLING:
        fillingBtnDown.Display(hDC);
        break;
    case ID_MEAGER:
        meagerBtnDown.Display(hDC);
        break;
    case ID_BARE_BONES:
        bareBonesBtnDown.Display(hDC);
        break;
    case ID_STORE:
        storeBtnDown.Display(hDC);
        break;
    case ID_TRADE:
        tradeBtnDown.Display(hDC);
        break;
    case ID_TALK:
        talkBtnDown.Display(hDC);
        break;
    case ID_REST:
        restBtnDown.Display(hDC);
        break;
    case ID_STEADY:
        steadyBtnDown.Display(hDC);
        break;
    case ID_STRENUOUS:
        strenuousBtnDown.Display(hDC);
        break;
    case ID_GRUELING:
        gruelingBtnDown.Display(hDC);
        break;
    case ID_HUNT:
        huntBtnDown.Display(hDC);
        break;
    case ID_CONTINUE:
        continueBtnDown.Display(hDC);
        break;
    case ID_TIMEOUT:
        timeoutBtnDown.Display(hDC);
        break;
    }
}

// TRAVEL.CPP, lines 985-1039.
// Restore the normal bitmap when an enabled button is released or repainted.
void TravelClass::DrawBtnUp(HDC hDC, UINT id)
{
    switch (id) {
    case ID_DROP:
        dropBtnUp.Display(hDC);
        break;
    case ID_GUIDE:
        guideBtnUp.Display(hDC);
        break;
    case ID_STATUS:
        statusBtnUp.Display(hDC);
        break;
    case ID_FILLING:
        fillingBtnUp.Display(hDC);
        break;
    case ID_MEAGER:
        meagerBtnUp.Display(hDC);
        break;
    case ID_BARE_BONES:
        bareBonesBtnUp.Display(hDC);
        break;
    case ID_STORE:
        storeBtnUp.Display(hDC);
        break;
    case ID_TRADE:
        tradeBtnUp.Display(hDC);
        break;
    case ID_TALK:
        talkBtnUp.Display(hDC);
        break;
    case ID_REST:
        restBtnUp.Display(hDC);
        break;
    case ID_STEADY:
        steadyBtnUp.Display(hDC);
        break;
    case ID_STRENUOUS:
        strenuousBtnUp.Display(hDC);
        break;
    case ID_GRUELING:
        gruelingBtnUp.Display(hDC);
        break;
    case ID_HUNT:
        huntBtnUp.Display(hDC);
        break;
    case ID_CONTINUE:
        continueBtnUp.Display(hDC);
        break;
    case ID_TIMEOUT:
        timeoutBtnUp.Display(hDC);
        break;
    }
}

// EnableWindow notifies the control of each change. Only send it once.
// The caller still passes redraw, but this version leaves repainting to Windows.
void TravelClass::EnableButton(HWND hButton, int enable, int redraw)
{
    if ((enable && !IsWindowEnabled(hButton)) || (!enable && IsWindowEnabled(hButton)))
        EnableWindow(hButton, enable);
}
