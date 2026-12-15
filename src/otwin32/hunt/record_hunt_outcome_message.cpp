#include "../trail/usergame.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../app/main.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This Product source must be compiled with 32-bit MSVC."
#endif

#include "../app/application_runtime_lifecycle.h"
#include "hunt_outcome.h"
#include "../trail/usermsg.h"

#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "user32.lib")
#pragma intrinsic(strlen, memset)

#pragma optimize("s", off)
#pragma optimize("t", on)

// Choose the dialog and journal wording after the food update (0x00402fc0).
// OTM_HUNT_RESULTS limits the original yield (primary_pounds) first by
// what the party can carry, then by wagon space. The amount actually
// added is secondary_pounds. Two-amount messages use @S for the original
// yield and @N for the amount kept.
void MainWindow::BuildHuntResultsMsg(
    HuntResultsInfo* outcome)
{
    char first_text[200];
    char second_text[200];
    unsigned int secondary_pounds;
    unsigned int primary_pounds = outcome->poundsShot;

    if (primary_pounds == 0) {
        if (CUserGame::usergame->PeopleCount() > 1) {
            CUserMessage::usermessage.FillInMessage(0x3c8);
            return;
        }

        CUserMessage::usermessage.FillInMessage(0x3c9);
        return;
    }

    secondary_pounds = outcome->poundsAccumulated;
    if (primary_pounds == secondary_pounds) {
        memset(first_text, 0, sizeof(first_text));
        _itoa(secondary_pounds, first_text, 10);
        int pounds_string_id =
            outcome->poundsAccumulated == 1 ? 0x3b9 : 0x3b8;
        LoadStringA(
            Main::hInstance,
            pounds_string_id,
            first_text + strlen(first_text),
            sizeof(first_text) - strlen(first_text));
        CUserMessage::usermessage.SetSupply(first_text);
        CUserMessage::usermessage.FillInMessage(0x3cb);
        return;
    }

    // The party left some behind, but everything carried back fit.
    if (outcome->poundsCarriedBack == secondary_pounds) {
        memset(first_text, 0, sizeof(first_text));
        _itoa(primary_pounds, first_text, 10);
        LoadStringA(
            Main::hInstance,
            0x3b8,
            first_text + strlen(first_text),
            sizeof(first_text) - strlen(first_text));
        CUserMessage::usermessage.SetSupply(first_text);

        memset(second_text, 0, sizeof(second_text));
        _itoa(outcome->poundsAccumulated, second_text, 10);
        LoadStringA(
            Main::hInstance,
            0x3b8,
            second_text + strlen(second_text),
            sizeof(second_text) - strlen(second_text));
        CUserMessage::usermessage.SetEntity(second_text);

        if (CUserGame::usergame->PeopleCount() > 1) {
            CUserMessage::usermessage.FillInMessage(0x3cd);
            return;
        }

        CUserMessage::usermessage.FillInMessage(0x3ce);
        return;
    }

    // Only part of the load fit under the wagon's 2,000-pound food limit.
    if (secondary_pounds != 0) {
        memset(first_text, 0, sizeof(first_text));
        _itoa(primary_pounds, first_text, 10);
        LoadStringA(
            Main::hInstance,
            0x3b8,
            first_text + strlen(first_text),
            sizeof(first_text) - strlen(first_text));
        CUserMessage::usermessage.SetSupply(first_text);

        memset(second_text, 0, sizeof(second_text));
        secondary_pounds = outcome->poundsAccumulated;
        int pounds_string_id =
            secondary_pounds == 1 ? 0x3b9 : 0x3b8;
        _itoa(secondary_pounds, second_text, 10);
        LoadStringA(
            Main::hInstance,
            pounds_string_id,
            second_text + strlen(second_text),
            sizeof(second_text) - strlen(second_text));
        CUserMessage::usermessage.SetEntity(second_text);

        if (CUserGame::usergame->PeopleCount() > 1) {
            CUserMessage::usermessage.FillInMessage(0x3d0);
            return;
        }

        CUserMessage::usermessage.FillInMessage(0x3d1);
        return;
    }

    // The wagon was already full. Report only the original yield.
    memset(first_text, 0, sizeof(first_text));
    _itoa(primary_pounds, first_text, 10);
    LoadStringA(
        Main::hInstance,
        0x3b8,
        first_text + strlen(first_text),
        sizeof(first_text) - strlen(first_text));
    CUserMessage::usermessage.SetSupply(first_text);
    CUserMessage::usermessage.FillInMessage(0x3cf);
}

#pragma optimize("", on)
