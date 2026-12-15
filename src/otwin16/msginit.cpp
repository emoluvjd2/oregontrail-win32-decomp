// USERMSG.CPP. The event dialog and the journal share the formatted list.
#include "gamevars.h"
#include "usermsg.h"
#ifndef OTWIN_GROUPED
#include "trail/messages.h"
#endif
#include "oregon.h"

#ifdef OTWIN_GROUPED
// CantCarry uses 286 instructions. Resume 386 code for the message methods.
#pragma option -3
#endif

// CUserMessage holds both the prompt and the journal entry.
//
// No pronouns have been loaded at startup. A negative voice forces
// UpdatePronouns to fetch them the first time it formats a message.
// EndOfJournal requests an extra dated line when the leader dies.
// The formatter clears that flag when it writes the journal text.
// There is no pending line at the start of a game.
CUserMessage::CUserMessage()
{
    currentvoice = -1;
    EndOfJournal = 0;
}

#ifndef OTWIN_GROUPED
#include "msglist.inl"
#include "trail/message_supplies.inl"
#endif
