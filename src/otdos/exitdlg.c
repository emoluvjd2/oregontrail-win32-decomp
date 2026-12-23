/* Ask whether to save the game before leaving the trail. */

#include "dialog.h"

int ExitChoice(struct Input *input, struct Dialog *dialog)
{
    int choice = 0;
    int button;

    if (input) {
        /* All three editions test Alt+E twice here. The second test leaves
           Alt+Q active, even though this prompt is already open. */
        if ((button = DialogChoice(input, dialog)) > 0 &&
            button != EXIT_GAME && button != EXIT_GAME)
            choice = button;
    }
    return choice;
}

int OpenExitDialog(struct Dialog **dialog)
{
    *dialog = LoadDialog("EXIT.CTR");
    ShowDialog(*dialog);
    return 0;
}

int CloseExitDialog(struct Dialog *dialog)
{
    CloseDialog(dialog);
    return 0;
}
