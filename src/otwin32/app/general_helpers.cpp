#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "gendlg.h"
#include "main.h"
// Dialog placement, display, cursor and trail helpers.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#include "../trail/trail_event_context_source.h"

#include "../trail/usermsg.h"

#include "../trail/trail_event_dialog_runtime.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

#include "../trail/usergame.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// 0040d530
//
// Selects the busy cursor during state transitions, otherwise restores the
// dialog class cursor and reports whether a valid cursor was available.
int SelectDialogCursor(
    int force_busy_cursor,
    void* window)
{
    if (force_busy_cursor != 0) {
        SetCursor(
            LoadCursor(NULL, IDC_WAIT));
        return 1;
    }

    long cursor = GetClassLongA(window, -12);
    if (cursor != 0) {
        SetCursor((HCURSOR)cursor);
    }

    return static_cast<unsigned long>(cursor) >= 1;
}

// 004163c0
//
// Copies the active trail-event descriptor fields into the global text context
// consumed by the event dialog.
void CRandomEvent::CopyDefaults()
{
    CurrentEvent::currentevent.answer = 0;
    CurrentEvent::currentevent.eventID = eventID;
    CurrentEvent::currentevent.smallbmp = littlebmp;

    CurrentEvent::currentevent.guidebookpage = guidebookpage;

    short scene = CUserGame::usergame->Accumsnow != 0;
    if (CUserGame::usergame->Weather != 0) {
        scene += 2;
    }

    CurrentEvent::currentevent.bigbmp = bigbmp[scene];
    CurrentEvent::currentevent.digiID = soundeffect;
    CurrentEvent::currentevent.midiID = midisound;
    unsigned int id = eventID;
    CurrentEvent::currentevent.summary = CUserMessage::usermessage.GetFinishedMessage(0);
    CurrentEvent::currentevent.logsummary = CUserMessage::usermessage.GetFinishedMessage(1);
    CurrentEvent::currentevent.eventnamestring = id + 600;
}

#pragma optimize("", on)
