#ifndef OTWIN16_USERMSG_H
#define OTWIN16_USERMSG_H

#include "usergame.h"
#include "constant.h"
// USERMSG.H. FillInMessage reads the same resource twice. The dialog
// addresses the player directly. The journal speaks for one traveler
// or for the whole party, depending on how many people are alive.
//
// The formatter replaces up to six markers with string arguments.
// @W and @I select the pronoun and its capitalized form.
// @O and @U select the possessive and object forms.
// @N names the person involved. The journal can substitute a pronoun
// for the same name at @n when only one traveler remains.
// @L and @M give the verb for a loss, @A and @H the forms of be and have.
// @D describes a delay and @S supplies the formatted list of losses.
//
// @2 starts a suffix that belongs only in the dialog. The formatter
// terminates the journal text at that marker.
const int secondperson = 0;
const int firstperson = 1;
const int defaultvoice = secondperson;

const int pronounsize = 10;
const int maxmessagesize = 400;

// Goods occupy slots 0-6, whole dollars slot 7 and party members 8-12.
class CSupplyList {
public:
    short sl[people + peoplemax];

    CSupplyList();
    int SomethingThere();
    void AddToWagon();
    void TakeFromWagon();
    int FillInSupplies(signed char *note);
    int CantCarry(short item, short qty);
};

// The two finished messages have separate storage so the event and
// journal can keep their pointers until the next call to FillInMessage.
class CUserMessage {
    signed char far *entity;
    signed char far *journalname;
    signed char far *supply;
    signed char far *other;
    short currentvoice;
    signed char delay[pronounsize];
    signed char pronoun[pronounsize];
    signed char capitalpronoun[pronounsize];
    signed char possessive[pronounsize];
    signed char passive[pronounsize];
    signed char lostword[pronounsize];
    signed char capitallost[pronounsize];
    signed char isword[pronounsize];
    signed char hasword[pronounsize];
    signed char message2ndPerson[maxmessagesize];
    signed char message1stPerson[maxmessagesize];

    void UpdatePronouns(short voice);

public:
    short EndOfJournal;
    CUserMessage();
    signed char *FillInMessage(unsigned int strid);
    signed char *GetFinishedMessage(short which);
    void SetEntity(signed char far *ent);
    void SetSupply(signed char far *sup);
    inline void SetOther(signed char far *);
    void SetDelay(short d);
};
// The dialog and the journal use different forms of the same message.
inline signed char *CUserMessage::GetFinishedMessage(short which)
{
    if (which == secondperson)
        return message2ndPerson;
    else {
        return message1stPerson;
    }
}

// The formatter borrows both pointers until it builds the messages.
inline void CUserMessage::SetEntity(signed char far *ent)
{
    entity = ent;
}

// Supply text can be a list of several goods.
inline void CUserMessage::SetSupply(signed char far *sup)
{
    supply = sup;
}

// A single message holds both the dialog text and the journal entry.
extern CUserMessage usermessage;

#endif
