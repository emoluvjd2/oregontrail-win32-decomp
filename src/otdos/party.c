/* Choose a profession and name the five travelers. */
#include <string.h>
#include <ottext.h>
#include "dialog.h"
#include "screen.h"
#include "game.h"

enum { firstName = 10, profession = 42, firstProfession = 50 };
enum { accept = 5, help = 6, quit = 99 };
enum { NAME_CHOICES = 10 };

int ChooseParty(struct Game *game)
{
    int i, index, started = 0, choice;
    int selected[PARTY_SIZE - 1] = { -1, -1, -1, -1 };
    struct Dialog *panel, *message;
    int j, used, done;
    struct Input input;
    /* Starting cash in cents, in the same order as the occupations. */
    long money[] = {
        160000L, 80000L, 80000L, 120000L, 40000L, 120000L, 80000L, 40000L
    };
    char *names[] = { OT_PARTY_NAMES };

    grSetMouseStyle(grCTIME, colors[WHITE]);
    panel = LoadDialog("WHOAMI.CTR");

    /* Leave the leader blank and suggest distinct names for everyone else. */
    for (i = 1; i < PARTY_SIZE; i++) {
        do {
            index = gxGetRandom(NAME_CHOICES);
            used = 0;
            for (j = 0; j < PARTY_SIZE - 1; j++)
                if (selected[j] == index)
                    used++;
            if (!used) {
                selected[i - 1] = index;
                SetFieldText(i + firstName, panel, names[index]);
            }
        } while (used);
    }

    done = 0;
    do {
        grDisplayMouse(grHIDE);
        ShowImage("WHOAMI.PCC", 31, 31);
        grDisplayMouse(grSHOW);
        ShowDialog(panel);
        if (!started) {
            SelectRadio(profession, firstProfession, panel);
            started = 1;
        }

        grSetMouseStyle(grCARROW, colors[WHITE]);
        grSetEventMask(PRESS_EVENTS);
        /* In the originals an empty queue leaves choice untouched.
           The first poll can therefore test an uninitialized value. */
        do {
            if (!grGetEvent(&input))
                choice = DialogChoice(&input, panel);
            BlinkCursor(panel);
        } while (choice != accept && choice != help &&
                 choice != EXIT_GAME && choice != QUIT_TO_DOS);

        switch (choice) {
        case help:
            grSetMouseStyle(grCTIME, colors[WHITE]);
            message = LoadDialog("WHOHELP.CTR");
            grSetMouseStyle(grCARROW, colors[WHITE]);
            choice = RunDialog(message);
            CloseDialog(message);
            if (choice == EXIT_GAME || choice == QUIT_TO_DOS)
                done = quit;
            else {
                done = 0;
                choice = 0;
            }
            break;
        case accept:
            if (strlen(FieldText(firstName, panel))) {
                game->occupation = GetRadio(profession, panel) - firstProfession;
                game->money = money[game->occupation];
                for (i = 0; i < PARTY_SIZE; i++)
                    strcpy(game->name[i], FieldText(i + firstName, panel));
                done = 1;
            } else {
                grSetMouseStyle(grCTIME, colors[WHITE]);
                message = LoadDialog("NONAME.CTR");
                grSetMouseStyle(grCARROW, colors[WHITE]);
                choice = RunDialog(message);
                CloseDialog(message);
                if (choice == EXIT_GAME || choice == QUIT_TO_DOS)
                    done = quit;
                else {
                    done = 0;
                    choice = 0;
                }
            }
            break;
        case EXIT_GAME:
        case QUIT_TO_DOS:
            done = quit;
            break;
        }
    } while (!done);
    CloseDialog(panel);
    grSetEventMask(grENOEVENTS);
    if (done == quit)
        return choice;
    return 0;
}
