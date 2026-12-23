/* Step through the three pages introducing the game. */

#include "dialog.h"

enum { previous = 1, close, next };
enum { lastPage = 2 };

int ShowIntro(void);
int OpenIntro(int page, struct Dialog **panel);

/* Keep the current page open when the player tries to go past either
   end. Return the choice that closed the introduction to the caller. */
int ShowIntro(void)
{
    int done = 0;
    int page = 0, choice, changed;
    struct Dialog *panel;
    struct Input input;

    grSetEventMask(PRESS_EVENTS);
    grClearEvents();
    OpenIntro(page, &panel);
    while (!done) {
        if (!grGetEvent(&input)) {
            choice = DialogChoice(&input, panel);
            if (choice > 0) {
                changed = 1;
                switch (choice) {
                case previous:
                    page--;
                    if (page < 0) {
                        page = 0;
                        changed = 0;
                    }
                    break;
                case close:
                case EXIT_GAME:
                case QUIT_TO_DOS:
                    done = 1;
                    break;
                case next:
                    page++;
                    if (page > lastPage) {
                        page = lastPage;
                        changed = 0;
                    }
                    break;
                }
                if (!done && changed) {
                    CloseDialog(panel);
                    OpenIntro(page, &panel);
                }
            }
        }
    }
    CloseDialog(panel);
    grSetEventMask(grENOEVENTS);
    return choice;
}

/* The first page is resource INTRO1.CTR. */
int OpenIntro(int page, struct Dialog **panel)
{
    char name[] = "INTRO0.CTR";

    name[5] = '1' + page;
    *panel = LoadDialog(name);
    ShowDialog(*panel);
    return 0;
}
