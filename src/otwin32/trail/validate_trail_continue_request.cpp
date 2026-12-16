#include "travel_class.h"
#include "../app/gendlg.h"

// Trail travel requires a healthy ox, an intact wagon and a living party member.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#include "usergame.h"

// Report only the first obstacle, checking oxen before the wheel, axle
// and tongue. An empty party also stops travel without a message.
int TravelClass::CheckContinue(HWND parent_window)
{
    int can_continue = 0;
    unsigned short flags = CUserGame::usergame->GetWagonCondition();

    // The low bit can stop the wagon even with an ox in the inventory.
    // Check the head count first to distinguish sickness from absence.
    if ((flags & 1) != 0 || CUserGame::usergame->Oxen <= 0) {
        if (CUserGame::usergame->Oxen <= 0) {
            OTMessageBox(
                parent_window,
                OT_TEXT_NO_OXEN,
                "Can't Continue",
                can_continue);
        } else {
            OTMessageBox(
                parent_window,
                OT_TEXT_SICK_OX,
                "Can't Continue",
                can_continue);
        }
    } else {
        // The next three bits identify missing wagon parts. Test them in
        // repair order so only one request reaches the player at a time.
        if ((flags & 2) != 0) {
            OTMessageBox(
                parent_window,
                OT_TEXT_NEED_WHEEL,
                "Can't Continue",
                can_continue);
        } else if ((flags & 4) != 0) {
            OTMessageBox(
                parent_window,
                OT_TEXT_NEED_AXLE,
                "Can't Continue",
                can_continue);
        } else if ((flags & 8) != 0) {
            OTMessageBox(
                parent_window,
                OT_TEXT_NEED_TONGUE,
                "Can't Continue",
                can_continue);
        } else if (CUserGame::usergame->PeopleCount() > 0) {
            can_continue = 1;
        }
    }

    return can_continue;
}
