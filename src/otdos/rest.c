/* Rest accepts a number of days in the third control. A blank or zero
   entry opens a warning and sends the player back to the form. */
#include <stdlib.h>
/* Call the 16-bit atoi function. Borland otherwise substitutes atol. */
#undef atoi
#include "dialog.h"
#include "game.h"

enum { cancel = 1, accept, daysField };
static int warning;

int ChooseRest(struct Input *input, struct Dialog **panel, struct Game *game);
int OpenRest(struct Dialog **panel);

int ChooseRest(struct Input *input, struct Dialog **panel, struct Game *game)
{
    int done = 0;
    int choice, days;

    if (input) {
        choice = DialogChoice(input, *panel);
        if (warning) {
            if (choice > 0) {
                CloseDialog(*panel);
                OpenRest(panel);
            }
        } else if (choice == accept) {
            days = atoi(FieldText(daysField, *panel));
            if (days) {
                done = 1;
                /* TravelDay decrements the counter before checking it. */
                game->rest = days + 1;
            } else {
                warning = 1;
                CloseDialog(*panel);
                *panel = LoadDialog("RESTWARN.CTR");
                ShowDialog(*panel);
            }
        } else if (choice == cancel)
            done = 1;
    }
    if (!warning)
        BlinkCursor(*panel);
    return done;
}

/* Reopening the form also clears the warning and restores typing. */
int OpenRest(struct Dialog **panel)
{
    *panel = LoadDialog("REST.CTR");
    ShowDialog(*panel);
    SelectField(daysField, *panel);
    warning = 0;
    return 0;
}

int CloseRest(struct Dialog *panel)
{
    CloseDialog(panel);
    return 0;
}
