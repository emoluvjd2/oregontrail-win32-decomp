// The travel dialog draws its own buttons. Each action has a bitmap
// for each of the three visual states. A disabled button uses the
// dim image when Windows requests a full repaint.
#if __BORLANDC__ >= 0x500
// Use 16-bit addressing for the BC5 button dispatch tables.
#pragma option -2
#endif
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
    // Both travel controls are dimmed during a river crossing.
    case ID_CONTINUE:
        continueBtnDim.Display(hDC);
        break;
    case ID_TIMEOUT:
        timeoutBtnDim.Display(hDC);
        break;
    }
}

// A selection change can arrive without a full repaint. DrawBtn
// uses these pressed images while ODS_SELECTED is set, even for
// the pace and ration choices that share a position.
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
    // The right column contains three actions, the current pace and Hunt.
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
    // Pressing either control changes its image first. WM_COMMAND changes the simulation.
    case ID_CONTINUE:
        continueBtnDown.Display(hDC);
        break;
    case ID_TIMEOUT:
        timeoutBtnDown.Display(hDC);
        break;
    }
}

// Draw the normal image when a button becomes visible or the
// player releases it. The IDs are control numbers. Init has already
// loaded the matching resource into each bitmap object.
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
    // Only the visible pace needs repainting. The three controls share a position.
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
    // DrawBtn chooses the dim image instead if the command was disabled during the press.
    case ID_CONTINUE:
        continueBtnUp.Display(hDC);
        break;
    case ID_TIMEOUT:
        timeoutBtnUp.Display(hDC);
        break;
    }
}
