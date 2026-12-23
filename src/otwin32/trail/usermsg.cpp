// USERMSG.CPP. Check wagon capacity and prepare messages for the player and journal.
#include "../app/main.h"
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "usergame.h"
#include "usermsg.h"
#include "../trade/trade_adjustment_list.h"
#include "../trade/supplies.h"

// USERMSG.CPP, lines 224-257. Cash has no carrying limit.
int CSupplyList::CantCarry(short item, short qty)
{
    switch (item) {
    case ox:
        if (qty + CUserGame::usergame->GetOxen() > oxenmax)
            return 1;
        break;
    case clothes:
        if (qty + CUserGame::usergame->GetClothing() > clothesmax)
            return 1;
        break;
    case bullet:
        if (qty + CUserGame::usergame->GetBullets() > bulletsmax)
            return 1;
        break;
    case wheel:
        if (qty + CUserGame::usergame->GetWheels() > wheelmax)
            return 1;
        break;
    case axle:
        if (qty + CUserGame::usergame->GetAxles() > axlemax)
            return 1;
        break;
    case tongue:
        if (qty + CUserGame::usergame->GetTongues() > tonguemax)
            return 1;
        break;
    case food:
        if (qty + CUserGame::usergame->GetTotalFood() > foodmax)
            return 1;
        break;
    }
    return 0;
}

// The dialog addresses the player. The journal speaks for the leader or party.
enum Voice { secondperson, firstperson, firstpersonplural, numvoices };
const int maxreplaceablestrings = 6;

// Each group of words is stored in voice order.
const int kPronoun = 550, kPossessive = 553, kPassive = 556;
const int kDay = 559, kLost = 561, kIs = 564, kHas = 567;
const int kJournalClosing = 832;

// A negative voice makes the first message load its pronoun strings.
CUserMessage::CUserMessage()
    : currentvoice(-1), EndOfJournal(0)
{
}

// USERMSG.CPP, lines 292-322. A party speaks in the plural in the journal.
void CUserMessage::UpdatePronouns(short voice)
{
    short newvoice;

    if (voice < 0)
        return;
    if (voice >= numvoices)
        return;
    if (CUserGame::usergame->PeopleCount() > 1 && voice == firstperson)
        newvoice = firstpersonplural;
    else
        newvoice = voice;
    if (currentvoice == newvoice)
        return;

    LoadString(Main::hInstance, kPronoun + newvoice, pronoun, sizeof pronoun);
    LoadString(Main::hInstance, kPronoun + newvoice, capitalpronoun, sizeof capitalpronoun);
    AnsiUpperBuff(capitalpronoun, 1);
    LoadString(Main::hInstance, kPossessive + newvoice, possessive, sizeof possessive);
    LoadString(Main::hInstance, kPassive + newvoice, passive, sizeof passive);
    LoadString(Main::hInstance, kLost + newvoice, lostword, sizeof lostword);
    LoadString(Main::hInstance, kLost + newvoice, capitallost, sizeof capitallost);
    LoadString(Main::hInstance, kHas + newvoice, hasword, sizeof hasword);
    LoadString(Main::hInstance, kIs + newvoice, isword, sizeof isword);
    AnsiUpperBuff(capitallost, 1);

    currentvoice = newvoice;
    if (CUserGame::usergame->PeopleCount() == 1 && voice == firstperson)
        journalname = pronoun;
    else
        journalname = entity;
}

// Format the @D placeholder. Resource 559 supplies the singular day label,
// including for zero days. Longer delays use the plural in resource 560.
void CUserMessage::SetDelay(short d)
{
    char temp[8];

    LoadString(Main::hInstance, kDay + (d > 1), temp, sizeof temp);
    wsprintf(delay, "%d %s", d, temp);
}

// The two passes fill the dialog prompt and the entry for the journal.
char* CUserMessage::FillInMessage(int strid)
{
    const short strsize = 256;
    short voice;
    const char* arglist[maxreplaceablestrings];
    CSimTime deathtime;
    char formatstr[strsize];

    deathtime = CUserGame::usergame->SimTime;

    for (voice = secondperson; voice <= firstperson; ++voice) {
        char* ws;
        short i;

        UpdatePronouns(voice);
        ws = formatstr;

        if (EndOfJournal == 1 && voice != secondperson) {
            deathtime.NextDay();
            ws += LoadString(Main::hInstance, kJournalClosing, ws, strsize);
            strcat(ws, "On ");
            strcat(ws, deathtime.GetDate());
            strcat(ws, ", ");
            ws += strlen(ws);
            EndOfJournal = 0;
        }

        LoadString(Main::hInstance, strid, ws, strsize);
        i = 0;

        // Replace each two-character token with %s. For a journal entry,
        // @2 ends the text before the dialog-only instructions.
        while ((ws = strchr(ws, '@')) != 0 && i < maxreplaceablestrings) {
            char c = ws[1];
            switch (c) {
            case '2':
                if (currentvoice != secondperson) {
                    ws[0] = '\0';
                    ++ws;
                } else {
                    arglist[i++] = "";
                }
                break;

            case 'W':
                arglist[i++] = pronoun;
                break;

            case 'I':
                arglist[i++] = capitalpronoun;
                break;

            case 'O':
                arglist[i++] = possessive;
                break;

            case 'U':
                arglist[i++] = passive;
                break;

            case 'N':
                arglist[i++] = entity;
                break;

            case 'S':
                arglist[i++] = supply;
                break;

            case 'D':
                arglist[i++] = delay;
                break;

            case 'L':
                arglist[i++] = lostword;
                break;

            case 'M':
                arglist[i++] = capitallost;
                break;

            case 'n':
                arglist[i++] = journalname;
                break;

            // Both verb forms consume a single argument.
            case 'A':
                arglist[i] = isword;
                goto verb_added;

            case 'H':
                arglist[i] = hasword;
            verb_added:
                ++i;
                break;
            }

            *ws++ = '%';
            *ws++ = 's';
        }

        wvsprintf(
            voice == secondperson ? message2ndPerson : message1stPerson,
            formatstr,
            (va_list)arglist);
        AnsiUpperBuff(voice == secondperson ? message2ndPerson : message1stPerson, 1);
    }

    return message2ndPerson;
}
