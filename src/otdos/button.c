/* A button image has a raised and a depressed column. A radio button
   changes rows to show whether it belongs to the current selection. */
#include "dialog.h"

/* Drag away to cancel, or back inside to restore the pressed state.
   A quick click can already be over when the dialog reacts to it. */
int TrackButton(struct Control *button, struct GXImage **images)
{
    int tracking, inside;
    struct Input input;

    PressButton(button, images);
    tracking = 1;
    inside = 1;
    grSetEventMask(grEALLMOUSE);
    if (!grGetMouseButtons())
        FlashButton(button, images);
    do {
        if (grGetMouseButtons()) {
            grWaitEvent(&input);
            /* The game checks for a release first, then repeats the
               button-state test even on a movement event. */
            if ((input.mask & (grELRELEASE | grERRELEASE)) &&
                !(input.state & MOUSE_BUTTONS))
                tracking = 0;
            if (!(input.state & MOUSE_BUTTONS))
                tracking = 0;
            if (input.mask & grEMOUSEMOVE) {
                if (input.curx >= button->x && input.curx <= button->x + button->width &&
                    input.cury >= button->y && input.cury <= button->y + button->height) {
                    if (!inside) {
                        PressButton(button, images);
                        inside = 1;
                    }
                } else if (inside) {
                    DrawButton(button, images);
                    inside = 0;
                }
            }
        } else
            tracking = 0;
    } while (tracking);

    if (inside)
        DrawButton(button, images);
    grSetEventMask(PRESS_EVENTS);
    grClearEvents();
    return inside;
}

/* Switch all members of a group together so only one looks pressed. */
void SelectRadio(int group, int number, struct Dialog *dialog)
{
    int i;

    for (i = 0; i < dialog->controlCount; i++) {
        if (dialog->controls[i]->kind == RADIO_BUTTON &&
            dialog->controls[i]->group == group) {
            if (dialog->controls[i]->number == number)
                dialog->controls[i]->frame = 1;
            else
                dialog->controls[i]->frame = 0;
            DrawButton(dialog->controls[i], dialog->images);
        }
    }
}

/* A dialog with no checked button returns -1. */
int GetRadio(int group, struct Dialog *dialog)
{
    int i;

    for (i = 0; i < dialog->controlCount; i++) {
        if (dialog->controls[i]->kind == RADIO_BUTTON &&
            dialog->controls[i]->group == group && dialog->controls[i]->frame == 1)
            return dialog->controls[i]->number;
    }
    return -1;
}

/* The normal image occupies the left column. */
int DrawButton(struct Control *button, struct GXImage **images)
{
    grDisplayMouse(grHIDE);
    gxVirtualDisplay(images[button->image], 0, button->frame * button->height,
                   button->x, button->y,
                   button->x + button->width - 1, button->y + button->height - 1,
                   gxSET);
    grDisplayMouse(grSHOW);
    return 0;
}

/* Pressing moves to the right column without changing the selection. */
int PressButton(struct Control *button, struct GXImage **images)
{
    grDisplayMouse(grHIDE);
    gxVirtualDisplay(images[button->image], button->width, button->frame * button->height,
                   button->x, button->y,
                   button->x + button->width - 1, button->y + button->height - 1,
                   gxSET);
    grDisplayMouse(grSHOW);
    return 0;
}

int FlashButton(struct Control *button, struct GXImage **images)
{
    PressButton(button, images);
    gxDelay(100);
    DrawButton(button, images);
    return 1;
}

/* Choose a frame by the control number stored in the dialog file. */
int SetButton(int number, int frame, struct Dialog *dialog)
{
    int i;

    for (i = 0; i < dialog->controlCount; i++) {
        if (dialog->controls[i]->kind == BUTTON &&
            dialog->controls[i]->number == number) {
            dialog->controls[i]->frame = frame;
            DrawButton(dialog->controls[i], dialog->images);
        }
    }
    return 0;
}
