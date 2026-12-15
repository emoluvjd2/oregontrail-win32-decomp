// USERMSG.CPP. Format supply lists, dialog prompts and journal entries.
#include <windows.h>
#include <string.h>
#include "../app/main.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

#include "../trade/trade_adjustment_list.h"
#include "usermsg.h"
#include "usergame.h"

#pragma comment(lib, "user32.lib")
#pragma intrinsic(strcat)
#pragma intrinsic(strlen)

#pragma code_seg(".text")

const int firstperson = 1, pronounsize = 10;

#pragma optimize("s", off)
#pragma optimize("t", on)

// The event dialog and the journal share this buffer.
static char supplylist[320];

#define people 8
#define peoplemax 5

#include "message_supplies.inl"

// The CRT initializes the shared event-text state before WinMain.
CUserMessage::CUserMessage()
    : currentvoice(-1), EndOfJournal(0)
{
}

#include "message_pronouns.inl"

// The two passes fill the dialog prompt and the entry for the journal.
char* CUserMessage::FillInMessage(int strid)
{
    const short strsize = 256;
    short voice;
    const char* arglist[6];
    CSimTime deathtime;
    char formatstr[strsize];

    deathtime = CUserGame::usergame->SimTime;

    for (voice = 0; voice <= firstperson; ++voice) {
        char* ws;
        short i;

        UpdatePronouns(voice);
        ws = formatstr;

        if (EndOfJournal == 1 && voice != 0) {
            deathtime.NextDay();
            ws += LoadString(Main::hInstance, 832, ws, strsize);
            strcat(ws, "On ");
            strcat(ws, deathtime.GetDate());
            strcat(ws, ", ");
            ws += strlen(ws);
            EndOfJournal = 0;
        }

        LoadString(Main::hInstance, strid, ws, strsize);
        i = 0;

        while ((ws = strchr(ws, '@')) != 0 && i < 6) {
            char c = ws[1];
            switch (c) {
            case '2':
                if (currentvoice != 0) {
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
            voice == 0 ? message2ndPerson : message1stPerson,
            formatstr,
            (va_list)arglist);
        AnsiUpperBuff(voice == 0 ? message2ndPerson : message1stPerson, 1);
    }

    return message2ndPerson;
}

typedef char SupplySize[sizeof(CSupplyList) == 26 ? 1 : -1];
CUserMessage CUserMessage::usermessage;

#pragma optimize("", on)
#pragma code_seg()
