// USERMSG.CPP. Format dialog messages and the trail journal.
#include "oregon.h"
#include "gamevars.h"
#include "usermsg.h"
#include <string.h>

#ifndef OTWIN_GROUPED
#include "trail/message_format.inl"
#endif

#include "trail/message_pronouns.inl"

// Format the delay for the @D substitution.
// The caller passes a day count. The resource holds only the word
// after the number, so keep the formatted result in the message
// object until both versions of the message have been written.
//
// Resource 559 supplies the singular and 560 the plural. The CD
// switches only above one, so zero takes the singular form too.
//
// For a ferry crossing, SetupRiverCrossing supplies the wait here
// before offering the fare to the player. The reported delay can
// therefore appear in a question even if the player declines.

void CUserMessage::SetDelay(short d)
{
    signed char temp[8];

    LoadString(Main::hInstance, 559 + (d > 1), temp, sizeof temp);
    wsprintf((char *)delay, "%d %s", d, temp);
}

// Substitution codes in the resource text
//
//   @W  pronoun             @I  capitalized pronoun
//   @O  possessive          @U  object pronoun
//   @N  named entity        @n  journal name or first-person pronoun
//   @S  supply text         @D  formatted delay
//   @L  loss wording        @M  capitalized loss wording
//   @A  form of "be"        @H  form of "have"
//
// For each code, save a pointer in arglist and replace the two
// characters with %s. wvsprintf reads the pointers in that order.
// @2 starts a suffix shown only in the dialog. In the prompt it
// contributes an empty string. In the journal the text ends there.
//
// EndOfJournal adds a dated introduction to the first-person text.
// Advance a copy of the date so writing it cannot move the wagon
// forward by a day.
//
// The dialog buffer is returned directly. The journal buffer stays
// available through GetFinishedMessage until the next call.

// The 286 target keeps the long conditional branches used in this routine.
#pragma option -2
signed char *CUserMessage::FillInMessage(unsigned int strid)
{
    const short strsize = 256;
    signed char formatstr[strsize];
    signed char c;
    void *arglist[maxreplaceablestrings];
    signed char *ws;
    short i;
    short voice;
    CSimTime deathtime = Game::usergame->SimTime;

    for (voice = secondperson; voice <= firstperson; ++voice) {
        UpdatePronouns(voice);
        ws = formatstr;
        if (EndOfJournal == 1 && voice != secondperson) {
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
        while ((ws = (signed char *)strchr((char *)ws, '@')) != 0 && i < maxreplaceablestrings) {
            c = ws[1];
            switch (c) {
            case '2':
                if (currentvoice != secondperson) {
                    ws[0] = '\0';
                    ++ws;
                } else
                    arglist[i++] = "";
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
            case 'A':
                arglist[i++] = isword;
                break;
            case 'H':
                arglist[i++] = hasword;
                break;
            }
            // wvsprintf will consume one string for each substitution.
            *ws++ = '%';
            *ws++ = 's';
        }
        // Capitalize the first letter of each version independently.
        wvsprintf(GetFinishedMessage(voice), formatstr, (LPSTR)arglist);
        AnsiUpperBuff(GetFinishedMessage(voice), 1);
    }
    return message2ndPerson;
}

#ifdef OTWIN_GROUPED
// Borland emits the deferred USERMSG accessors after the last method.
// They use 386 instructions even though FillInMessage uses 286 code.
#pragma option -3
#endif
