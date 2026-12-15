#include "oregon.h"
#include "gamevars.h"
#include "evclass.h"
#include "trail/events.h"
#include "usermsg.h"
#include "trail/messages.h"
#include <string.h>
#include "random.h"

#ifdef OTWIN_GROUPED
#include "landmark.h"
#include "trail/route.h"
#include "graves.h"
#include "graveyard.h"

// An event may be restricted to travel between stops.
int IsAtLandmark();

// The event table has one unused slot before event 1.
CRandomEvent *events[eventtypes];
CurrentEvent Events::currentevent;
static HWND mainwind;
signed char partname[30];
#endif

#include "eventapi.h"

// NewGame needs both bounds before it can clear the pending flags.
// The indexes are inclusive. Unlike the resource IDs, these words
// are also visible outside the event module.
//
// The first handler reports a death. The last handler reports an
// illness. Slot zero is never visited by GenerateRandomEvents.

int EventRange::firstevent = ::firstevent;
int EventRange::lastevent = ::lastevent;

// A raft collision can cost both supplies and lives. A person lost
// here gets the same casualty label as in the river dialog.
char *raftaccident()
{
    short i;
    char drowned[12];
    CSupplyList *slist = new CSupplyList;

    // Each ox has a separate 40 percent chance of being lost.
    // Other goods lose a quantity from zero to the entire stock.
    for (i = 0; i < Game::usergame->GetOxen(); ++i)
        if (random(100) < 40)
            ++slist->sl[ox];
    slist->sl[wheel] = random(Game::usergame->GetWheels() + 1);
    slist->sl[food] = random(Game::usergame->GetTotalFood() + 1);
    slist->sl[axle] = random(Game::usergame->GetAxles() + 1);
    slist->sl[tongue] = random(Game::usergame->GetTongues() + 1);
    slist->sl[bullet] = random(Game::usergame->GetBullets() + 1);
    slist->sl[clothes] = random(Game::usergame->GetClothing() + 1);

    if (Game::usergame->PeopleCount() == 1) {
        if (random(100) < 40)
            slist->sl[people] = 1;
    } else {
        // With companions the leader is safe. Skip slot zero.
        for (i = 1; i < peoplemax; ++i) {
            if (random(100) < 40)
                slist->sl[people + i] = 1;
        }
    }

    // TakeFromWagon excludes travelers who have already died.
    slist->TakeFromWagon();

    // The original asks the support DLL for the drowning label.
    // That string actually belongs to the EXE.
    if (slist->SomethingThere()) {
        LoadString(Main::hSuppInst, 943, drowned, 11);
        Events::currentevent.extralines = slist->FillInSupplies(drowned);
        Messages::usermessage.FillInMessage(940);
    } else {
        // The wagon survived without losing anything.
        Messages::usermessage.FillInMessage(941);
    }
    delete slist;
    return Messages::usermessage.GetFinishedMessage(secondperson);
}

// The event resources and the base class have the same layout.
// The record starts with a blank word where Borland stores the
// pointer to the class's virtual function table. Next come the
// event number, its pending flag and its time of day.
//
// The eight pictures are followed by the small illustration,
// sound IDs, guidebook page and travel restriction. A derived
// constructor replaces the blank pointer after the copy.
//
// The separate build switches from the 286 setting for raftaccident
// to the 386 setting used by the full event module.
#pragma option -3

CRandomEvent::CRandomEvent()
{
    int i;
    for (i = 0; i < scenesperevent; ++i)
        bigbmp[i] = 0;
    eventID = pending = eventtime = littlebmp = soundeffect = midisound = 0;
}

// The resource constructor loads all 38 bytes, including the blank word.
CRandomEvent::CRandomEvent(short eventid)
{
    HGLOBAL hEvent;
    HRSRC evres;
    CRandomEvent *lpEvent;
    DWORD rsize;

    // The event ID selects the record in the resource DLL.
    // FindResource takes the ID before the type.
    evres = FindResource(Main::hSuppInst,
                         MAKEINTRESOURCE(eventid),
                         MAKEINTRESOURCE(1000));
    rsize = sizeof(CRandomEvent);

    hEvent = LoadResource(Main::hSuppInst, evres);
    lpEvent = (CRandomEvent *)LockResource(hEvent);

    memcpy(this, lpEvent, rsize);

    FreeResource(hEvent);
}
