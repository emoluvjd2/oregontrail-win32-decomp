#ifndef OTWIN16_EVCLASS_H
#define OTWIN16_EVCLASS_H
#include "rndevent.h"
#include "usergame.h"
// Only RNDEVENT.CPP owns the event handlers. The user interface and the
// river model receive a CurrentEvent after a handler has made its changes.

const int scenesperevent = 8;
const int firstevent = 1;
const int lastevent = 34;

// Trigger tests each threshold against a roll from 0 through 999.
const int snakechance = 7;
const int indianchance = 50;
const int fruitchance = 40;
const int spoilchance = 100;
const int stormchance = 150;
const int fogchance = 60;
const int losttrailchance = 20;
const int roughtrailchance = 50;
const int prehallbrokenchance = 40;
const int posthallbrokenchance = 70;
const int lostchance = 10;
const int abandonedchance = 10;
const int badwaterchance = 500;
const int evenchance = 500;

// These are the endpoints of the extra breakage risk in pounds.
const int safeweight = 2750;
const int maxweight = 4330;

// Offsets into an event's eight illustration slots.
const int summerscene = 0;
const int winterscene = 1;
const int clouds = 2;

// Every resource of type 1000 describes one event. CopyDefaults
// prepares its message, illustration and sound for the travel window.
// The handlers below change the party before notifying the window.

// RNDEVENT.CPP. In the Win16 dispatch table SetPending precedes DoEvent.
class CRandomEvent {
protected:
    unsigned int eventID;
    int pending, eventtime;
    unsigned int title_id, base_id, bigbmp[scenesperevent], littlebmp;
    unsigned int soundeffect, midisound;
    int guidebookpage, travelingevent;

public:
    CRandomEvent();
    CRandomEvent(short eventid);
    virtual void SetPending(int state);
    int GetPending();
    int GetTime();
    // The CD records these resource getters as declarations only.
    OTWIN_MODULE_INLINE unsigned int GetLittleBmp();
    OTWIN_MODULE_INLINE unsigned int GetWav();
    OTWIN_MODULE_INLINE unsigned int GetMidi();
    virtual void DoEvent();
    unsigned int GetBigBmp();
    void TellTheUser();
    void CopyDefaults();
    void DoDelay(short days);
    int IsTravelEvent();
};

typedef char EventSize[sizeof(CRandomEvent) == 38 ? 1 : -1];

#endif
