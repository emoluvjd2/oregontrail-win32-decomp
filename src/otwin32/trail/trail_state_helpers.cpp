#include "rndevent.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

#include "usergame.h"
#include "usermsg.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

static inline void DelayWagon(short days)
{
    if (CUserGame::usergame->GetRestingDays() < days) {
        CUserGame::usergame->DowngradeWagonCondition(delayed, days);
    }
}

// Only a longer delay stops travel again. The message always describes
// the requested number of days, even if the existing delay takes priority.
void CRandomEvent::DoDelay(short days)
{
    DelayWagon(days);
    CUserMessage::usermessage.SetDelay(days);
}

#pragma optimize("", on)
