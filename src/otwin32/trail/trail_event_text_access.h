#ifndef OTWIN_TRAIL_EVENT_TEXT_ACCESS_H
#define OTWIN_TRAIL_EVENT_TEXT_ACCESS_H

#include "usermsg.h"
enum TrailEventTextSlot {
    kTrailEventPrompt,
    kTrailEventJournalEntry
};

inline char* GetEventText(
    CUserMessage& event,
    TrailEventTextSlot slot)
{
    return slot == kTrailEventPrompt
        ? event.message2ndPerson
        : event.message1stPerson;
}

#endif
