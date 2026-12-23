/* Dialogs are built from commands in .CTR files in the graphics library. */

#include <stdlib.h>
/* Call the 16-bit atoi function. Borland otherwise substitutes atol. */
#undef atoi
#include <string.h>
#include "dialog.h"
#include "screen.h"
#include "otalloc.h"
#include "sound.h"

enum {
    SKIP_LINE = 0, IMAGES = 1, FONTS = 2, DIALOG_NAMES = 3,
    HEIGHT = 4, WIDTH = 5, LEFT = 6, TOP = 7,
    LIST_ALIAS = 13,
    BACKGROUND = 16, COMMENT = 17, TEXT_STYLE = 18,
    MOVE_X = 19, MOVE_Y = 20
};

#define SEPARATORS " ,\t\n\r"
#define NEXT_NUMBER() atoi(_fstrtok(NULL, SEPARATORS))

/* Commands set the position, size and type style for all following
   controls. Only labels and comments consume the rest of a line. */
struct Dialog *LoadDialog(char *name)
{
    int i;
    char *buffer, *text;
    int height, width, x, y;
    int ink, paper, alignment, font;
    char *value, *command;
    int count, controlCount, imageCount, nameCount, hasField;
    struct Dialog *dialog;
    struct ArchiveEntry entry;
    /* Capacities inferred from the consecutive arrays in the DOS stack
       frame. The reader trusts the counts in the game's own files. */
    struct Control *controls[63];
    struct GXImage *images[10];
    char *names[10];

    hasField = 0;
    imageCount = 0;
    nameCount = 0;
    controlCount = 0;
    gxFindFile(&archive, name, &entry, gxFIRST);
    buffer = AllocateMemory(entry.size + 1);
    buffer[entry.size] = '\0';
    gxLibBuffer(&archive, name, 0L, entry.size, buffer);

    command = _fstrtok(buffer, SEPARATORS);
    while (command) {
        switch (atoi(command)) {
        case IMAGES:
            count = NEXT_NUMBER();
            for (i = 0; i < count; i++) {
                value = _fstrtok(NULL, SEPARATORS);
                LoadImage(&images[imageCount], value);
                imageCount++;
            }
            break;
        case FONTS:
            /* The game already loaded its fonts at startup. */
            count = NEXT_NUMBER();
            for (i = 0; i < count; i++)
                value = _fstrtok(NULL, SEPARATORS);
            break;
        case BACKGROUND:
            (void)NEXT_NUMBER();
            break;
        case DIALOG_NAMES:
            count = NEXT_NUMBER();
            for (i = 0; i < count; i++) {
                value = _fstrtok(NULL, SEPARATORS);
                names[nameCount] = AllocateMemory(strlen(value) + 1);
                strcpy(names[nameCount], value);
                nameCount++;
            }
            break;
        case HEIGHT:
            height = NEXT_NUMBER();
            break;
        case WIDTH:
            width = NEXT_NUMBER();
            break;
        case LEFT:
            x = NEXT_NUMBER();
            break;
        case TOP:
            y = NEXT_NUMBER();
            break;
        case BUTTON:
            controls[controlCount] = AllocateMemory(sizeof(struct Control));
            controls[controlCount]->x = x;
            controls[controlCount]->y = y;
            controls[controlCount]->height = height;
            controls[controlCount]->width = width;
            controls[controlCount]->image = NEXT_NUMBER();
            controls[controlCount]->frame = NEXT_NUMBER();
            controls[controlCount]->number = NEXT_NUMBER();
            controls[controlCount]->scan = NEXT_NUMBER();
            controls[controlCount]->kind = BUTTON;
            controlCount++;
            break;
        case RADIO_BUTTON:
            controls[controlCount] = AllocateMemory(sizeof(struct Control));
            controls[controlCount]->x = x;
            controls[controlCount]->y = y;
            controls[controlCount]->height = height;
            controls[controlCount]->width = width;
            controls[controlCount]->image = NEXT_NUMBER();
            controls[controlCount]->group = NEXT_NUMBER();
            controls[controlCount]->number = NEXT_NUMBER();
            controls[controlCount]->scan = NEXT_NUMBER();
            controls[controlCount]->kind = RADIO_BUTTON;
            controls[controlCount]->frame = 0;
            controlCount++;
            break;
        case LABEL:
            controls[controlCount] = AllocateMemory(sizeof(struct Control));
            controls[controlCount]->x = x;
            controls[controlCount]->y = y;
            /* The reader copies the coordinates into the unused size
               fields. DrawLabel measures the string in its own font. */
            controls[controlCount]->height = y;
            controls[controlCount]->width = x;
            controls[controlCount]->font = font;
            controls[controlCount]->ink = ink;
            controls[controlCount]->paper = paper;
            controls[controlCount]->frame = alignment;
            controls[controlCount]->kind = LABEL;
            value = _fstrtok(NULL, "\n\r");
            controls[controlCount]->content.text =
                AllocateMemory(strlen(value) + 1);
            strcpy(controls[controlCount]->content.text, value);
            controlCount++;
            break;
        case EDIT_FIELD:
            controls[controlCount] = AllocateMemory(sizeof(struct Control));
            controls[controlCount]->x = x;
            controls[controlCount]->y = y;
            controls[controlCount]->height = height;
            controls[controlCount]->width = width;
            controls[controlCount]->font = font;
            controls[controlCount]->ink = ink;
            controls[controlCount]->paper = paper;
            controls[controlCount]->frame = alignment;
            controls[controlCount]->limit = NEXT_NUMBER();
            controls[controlCount]->content.text =
                AllocateMemory(controls[controlCount]->limit + 1);
            text = controls[controlCount]->content.text;
            for (i = 0; i <= controls[controlCount]->limit; i++)
                text[i] = '\0';
            controls[controlCount]->scan = NEXT_NUMBER();
            controls[controlCount]->number = NEXT_NUMBER();
            controls[controlCount]->cursor = 0;
            if (!hasField)
                controls[controlCount]->active = 1;
            else
                controls[controlCount]->active = 0;
            hasField = 1;
            controls[controlCount]->accept = NULL;
            controls[controlCount]->kind = EDIT_FIELD;
            controlCount++;
            break;
        case RECTANGLE:
            controls[controlCount] = AllocateMemory(sizeof(struct Control));
            controls[controlCount]->x = x;
            controls[controlCount]->y = y;
            controls[controlCount]->height = height;
            controls[controlCount]->width = width;
            controls[controlCount]->scan = NEXT_NUMBER();
            controls[controlCount]->ink = NEXT_NUMBER();
            controls[controlCount]->kind = RECTANGLE;
            controlCount++;
            break;
        case LIST_ALIAS:
        case LIST_BOX:
            controls[controlCount] = AllocateMemory(sizeof(struct Control));
            controls[controlCount]->x = x;
            controls[controlCount]->y = y;
            controls[controlCount]->height = height;
            controls[controlCount]->width = width;
            controls[controlCount]->ink = ink;
            controls[controlCount]->paper = paper;
            controls[controlCount]->image = NEXT_NUMBER();
            controls[controlCount]->font = NEXT_NUMBER();
            controls[controlCount]->number = NEXT_NUMBER();
            controls[controlCount]->active = NEXT_NUMBER();
            controls[controlCount]->scrollPosition = 0;
            controls[controlCount]->kind = LIST_BOX;
            controlCount++;
            break;
        case SKIP_LINE:
        case COMMENT:
            _fstrtok(NULL, "\n\r");
            break;
        case TEXT_STYLE:
            font = NEXT_NUMBER();
            ink = NEXT_NUMBER();
            paper = NEXT_NUMBER();
            alignment = NEXT_NUMBER();
            break;
        case MOVE_X:
            x += NEXT_NUMBER();
            break;
        case MOVE_Y:
            y += NEXT_NUMBER();
            break;
        default:
            break;
        }
        command = _fstrtok(NULL, SEPARATORS);
    }
    FreeMemory(buffer);

    /* Keep only the occupied entries once the temporary file is gone. */
    dialog = AllocateMemory(sizeof *dialog);
    if ((dialog->controlCount = controlCount) != 0) {
        dialog->controls = AllocateMemory(controlCount * sizeof *dialog->controls);
        for (i = 0; i < controlCount; i++)
            dialog->controls[i] = controls[i];
    }
    if ((dialog->imageCount = imageCount) != 0) {
        dialog->images = AllocateMemory(imageCount * sizeof *dialog->images);
        for (i = 0; i < imageCount; i++)
            dialog->images[i] = images[i];
    }
    if ((dialog->nameCount = nameCount) != 0) {
        dialog->names = AllocateMemory(nameCount * sizeof *dialog->names);
        for (i = 0; i < nameCount; i++)
            dialog->names[i] = names[i];
    }
    return dialog;
}

int CloseDialog(struct Dialog *dialog)
{
    int i;

    if (dialog->controlCount) {
        for (i = 0; i < dialog->controlCount; i++) {
            if (dialog->controls[i]->kind == LABEL ||
                dialog->controls[i]->kind == EDIT_FIELD)
                FreeMemory(dialog->controls[i]->content.text);
            FreeMemory(dialog->controls[i]);
        }
        FreeMemory(dialog->controls);
    }

    /* Buttons share images. Release each image once, then its descriptor. */
    if (dialog->imageCount) {
        for (i = 0; i < dialog->imageCount; i++) {
            gxDestroyVirtual(dialog->images[i]);
            FreeMemory(dialog->images[i]);
        }
        FreeMemory(dialog->images);
    }

    if (dialog->nameCount) {
        for (i = 0; i < dialog->nameCount; i++)
            FreeMemory(dialog->names[i]);
        FreeMemory(dialog->names);
    }
    FreeMemory(dialog);
    return 0;
}

/* Paint in file order so labels and buttons sit on top of their panels. */
int ShowDialog(struct Dialog *dialog)
{
    int i;

    for (i = 0; i < dialog->controlCount; i++) {
        switch (dialog->controls[i]->kind) {
        case BUTTON:
        case RADIO_BUTTON:
            DrawButton(dialog->controls[i], dialog->images);
            break;
        case LIST_BOX:
            DrawList(dialog->controls[i], dialog->images);
            break;
        case LABEL:
            DrawLabel(dialog->controls[i]);
            break;
        case EDIT_FIELD:
            DrawField(dialog->controls[i]);
            break;
        case RECTANGLE:
            DrawRectangle(dialog->controls[i]);
            break;
        default:
            break;
        }
    }
    return 0;
}

/* BIOS scan codes are used for shortcuts as well as extended keys. */
enum {
    SCAN_ESC = 1, SCAN_BACKSPACE = 14, SCAN_TAB = 15, SCAN_Q = 16,
    SCAN_E = 18, SCAN_ENTER = 28, SCAN_S = 31, SCAN_X = 45, SCAN_M = 50,
    SCAN_F1 = 59, SCAN_UP = 72, SCAN_LEFT = 75, SCAN_RIGHT = 77,
    SCAN_DOWN = 80, SCAN_DELETE = 83
};
enum { ALT_DOWN = 8, SCROLL_WIDTH = 15 };

/* A button can dismiss this dialog or open a child and repaint the parent.
   A zero result leaves the dialog open. Unhandled input returns -1. */
int DialogChoice(struct Input *input, struct Dialog *dialog)
{
    int i;
    struct Dialog *child;
    struct Control *control;

    if (input->state & MOUSE_BUTTONS) {
        for (i = 0; i < dialog->controlCount; i++) {
            int extraWidth;
            control = dialog->controls[i];
            extraWidth = control->kind == LIST_BOX ? SCROLL_WIDTH : 0;
            if (input->curx >= control->x &&
                input->curx < control->x + control->width + extraWidth &&
                input->cury >= control->y &&
                input->cury < control->y + control->height) {
                switch (control->kind) {
                case BUTTON:
                case RADIO_BUTTON:
                    if (TrackButton(control, dialog->images)) {
                        if (control->kind == BUTTON) {
                            if (control->number >= 0)
                                return control->number;
                            child = LoadDialog(dialog->names[-1 - control->number]);
                            RunDialog(child);
                            CloseDialog(child);
                            ShowDialog(dialog);
                            return 0;
                        }
                        SelectRadio(control->group, control->number, dialog);
                        return 0;
                    }
                    return 0;
                case LIST_BOX:
                    /* InsideList checks whether the scroll bar is visible. */
                    if (InsideList(control))
                        return TrackList(control, dialog->images);
                    return 0;
                case EDIT_FIELD:
                    SelectField(control->number, dialog);
                    return 0;
                case LABEL:
                case RECTANGLE:
                    break;
                }
            }
        }
    } else {
        /* Give buttons first refusal of Alt shortcuts, Esc, Enter and F1. */
        if (input->ascii == '\r')
            input->scan = SCAN_ENTER;
        if ((input->state & ALT_DOWN) || input->scan == SCAN_ESC ||
            input->scan == SCAN_ENTER || input->scan == SCAN_F1) {
            for (i = 0; i < dialog->controlCount; i++) {
                control = dialog->controls[i];
                switch (control->kind) {
                case BUTTON:
                case RADIO_BUTTON:
                    if (input->scan == control->scan) {
                        FlashButton(control, dialog->images);
                        if (control->kind == BUTTON) {
                            if (control->number >= 0)
                                return control->number;
                            child = LoadDialog(dialog->names[0 - control->number - 1]);
                            RunDialog(child);
                            CloseDialog(child);
                            ShowDialog(dialog);
                            return 0;
                        }
                        SelectRadio(control->group, control->number, dialog);
                        return 0;
                    }
                    break;
                }
            }

            if (input->scan == SCAN_M) {
                ToggleMusic();
                return 0;
            }
            if (input->scan == SCAN_S) {
                ToggleSound();
                return 0;
            }
            if (input->scan == SCAN_E)
                return EXIT_GAME;
            if (input->scan == SCAN_X || input->scan == SCAN_Q)
                return QUIT_TO_DOS;
        }

        /* Only the active field receives typing and cursor movement. */
        for (i = 0; i < dialog->controlCount; i++) {
            control = dialog->controls[i];
            if (control->kind == EDIT_FIELD && control->active == 1) {
                if (input->ascii > 0) {
                    switch (input->ascii) {
                    case '\t':
                    case '\r':
                        NextField(dialog);
                        break;
                    case '\b':
                        Backspace(control);
                        break;
                    default:
                        InsertChar(control, input->ascii);
                        break;
                    }
                } else {
                    switch (input->scan) {
                    case SCAN_TAB:
                    case SCAN_ENTER:
                    case SCAN_DOWN:
                        NextField(dialog);
                        break;
                    case SCAN_UP:
                        PreviousField(dialog);
                        break;
                    case SCAN_RIGHT:
                        CursorRight(control);
                        break;
                    case SCAN_LEFT:
                        CursorLeft(control);
                        break;
                    case SCAN_BACKSPACE:
                        Backspace(control);
                        break;
                    case SCAN_DELETE:
                        DeleteChar(control);
                        break;
                    }
                }
                return 0;
            }
        }
    }
    return -1;
}

/* Keep handling input and blinking the cursor until a choice closes the panel. */
int RunDialog(struct Dialog *dialog)
{
    int choice;
    struct Input input;

    grSetEventMask(PRESS_EVENTS);
    grClearEvents();
    ShowDialog(dialog);
    choice = 0;
    do {
        if (!grGetEvent(&input)) {
            if ((choice = DialogChoice(&input, dialog)) < 0)
                choice = 0;
        }
        BlinkCursor(dialog);
    } while (!choice);
    grSetEventMask(PRESS_EVENTS);
    return choice;
}
