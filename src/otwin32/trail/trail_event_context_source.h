#ifndef OTWIN_TRAIL_EVENT_CONTEXT_SOURCE_H
#define OTWIN_TRAIL_EVENT_CONTEXT_SOURCE_H

#pragma pack(push, 1)
struct CRandomEvent {
    // Type 1000 resources start with a zero word before the event ID.
    unsigned short reserved;
    unsigned short eventID;
    short pending, eventtime;
    unsigned short title_id, base_id;
    unsigned short bigbmp[8];
    unsigned short littlebmp;
    unsigned short soundeffect;
    unsigned short midisound;
    short guidebookpage, travelingevent;

    CRandomEvent(unsigned int resource_id);
    void DoDelay(short days);
    void TellTheUser();
    virtual void SetPending(int state);
    virtual void DoEvent();
    short GetPending() const { return pending; }
    short GetTime() const { return eventtime; }
    short IsTravelEvent() const { return travelingevent; }
    void CopyDefaults();

    static CRandomEvent* events[35];
};
#pragma pack(pop)

#endif
