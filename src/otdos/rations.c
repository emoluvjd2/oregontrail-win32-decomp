#include <string.h>
#include <ottext.h>
#include "game.h"
#include "dialog.h"

static int showingHelp;

int ChooseRations(struct Input *input, struct Dialog **panel,
                 struct Game *game, void *journal);
int OpenRations(struct Dialog **panel);

/* The fourth control replaces the choices with a help page. Dismissing
   help returns to the same menu without making a selection. */
int ChooseRations(struct Input *input, struct Dialog **panel,
                 struct Game *game, void *journal)
{
    int done = 0;
    int choice, rations;
    char entry[100];
    char *names[] = { "filling", "meager", "bare bones" };

    if (input) {
        if ((choice = DialogChoice(input, *panel)) > 0) {
            if (showingHelp) {
                CloseDialog(*panel);
                OpenRations(panel);
            } else if (choice == 4) {
                showingHelp = 1;
                CloseDialog(*panel);
                *panel = LoadDialog("RATHELP.CTR");
                ShowDialog(*panel);
            } else {
                done = 1;
                /* Control numbers start at one. Journal only a change. */
                if (game->rations != (rations = choice - 1)) {
                    game->rations = rations;
                    strcpy(entry, OT_CHANGE_RATIONS);
                    strcat(entry, names[game->rations]);
                    strcat(entry, ".");
                    AddJournal(game, journal, entry, 0);
                }
            }
        }
    }
    return done;
}

int OpenRations(struct Dialog **panel)
{
    *panel = LoadDialog("RATION.CTR");
    ShowDialog(*panel);
    showingHelp = 0;
    return 0;
}

int CloseRations(struct Dialog *panel)
{
    CloseDialog(panel);
    return 0;
}
