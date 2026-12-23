#include <string.h>
#include <ottext.h>
#include "game.h"
#include "dialog.h"

static int showingHelp;

int ChoosePace(struct Input *input, struct Dialog **panel,
               struct Game *game, void *journal);
int OpenPace(struct Dialog **panel);

/* The fourth control replaces the choices with a help page. Dismissing
   help returns to the same menu without making a selection. */
int ChoosePace(struct Input *input, struct Dialog **panel,
               struct Game *game, void *journal)
{
    int done = 0;
    int choice, pace;
    char entry[100];
    char *names[] = { "steady", "strenuous", "grueling" };

    if (input) {
        if ((choice = DialogChoice(input, *panel)) > 0) {
            if (showingHelp) {
                CloseDialog(*panel);
                OpenPace(panel);
            } else if (choice == 4) {
                showingHelp = 1;
                CloseDialog(*panel);
                *panel = LoadDialog("PACEHELP.CTR");
                ShowDialog(*panel);
            } else {
                done = 1;
                /* Control numbers start at one. Journal only a change. */
                if (game->pace != (pace = choice - 1)) {
                    game->pace = pace;
                    strcpy(entry, OT_CHANGE_PACE);
                    strcat(entry, names[game->pace]);
                    strcat(entry, ".");
                    AddJournal(game, journal, entry, 0);
                }
            }
        }
    }
    return done;
}

int OpenPace(struct Dialog **panel)
{
    *panel = LoadDialog("PACE.CTR");
    ShowDialog(*panel);
    showingHelp = 0;
    return 0;
}

int ClosePace(struct Dialog *panel)
{
    CloseDialog(panel);
    return 0;
}
