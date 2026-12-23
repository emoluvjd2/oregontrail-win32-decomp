/* Text entry and keyboard focus in .CTR dialogs. */

#include <string.h>
#include "dialog.h"
#include "screen.h"

enum { NUMERIC = 1, INSET = 2, BLINK_MS = 150 };

static long lastBlink;

/* Leave a two-pixel inset for the text and the cursor. */
int DrawField(struct Control *field)
{
    int width, left;

    grDisplayMouse(grHIDE);
    grSetColor(colors[field->ink]);
    grSetFillStyle(grFSOLID, colors[field->paper], grOPAQUE);
    grDrawRect(field->x, field->y, field->x + field->width,
          field->y + field->height, grFILL | grOUTLINE);

    txSetFont(fonts[field->font]);
    txSetAlign(txLEFT, txTOP);
    txSetColor(colors[field->ink], colors[field->paper]);
    width = txStrWidth(field->content.text);
    if (field->frame == ALIGN_LEFT)
        left = field->x;
    else if (field->frame == ALIGN_CENTER)
        left = field->x + field->width / 2 - width / 2;
    else
        left = field->x + field->width - 2 * INSET - width;
    txPutString(field->content.text, left + INSET, field->y + INSET);
    grDisplayMouse(grSHOW);
    return 0;
}

/* Move the keyboard focus to the control with this number. */
int SelectField(int number, struct Dialog *dialog)
{
    int i;

    for (i = 0; i < dialog->controlCount; i++) {
        if (dialog->controls[i]->kind == EDIT_FIELD) {
            if (dialog->controls[i]->number == number)
                dialog->controls[i]->active = 1;
            else
                dialog->controls[i]->active = 0;
        }
    }
    return 0;
}

/* Tab skips labels and buttons, wrapping to the first field. */
int NextField(struct Dialog *dialog)
{
    int i, first = -1;

    for (i = 0; i < dialog->controlCount; i++) {
        if (dialog->controls[i]->kind == EDIT_FIELD) {
            if (first == -1)
                first = i;
            if (dialog->controls[i]->active == 1) {
                dialog->controls[i]->active = 0;
                for (i++; i < dialog->controlCount; i++) {
                    if (dialog->controls[i]->kind == EDIT_FIELD) {
                        dialog->controls[i]->active = 1;
                        return 0;
                    }
                }
                dialog->controls[first]->active = 1;
                return 0;
            }
        }
    }
    return 0;
}

/* The up arrow from the first field wraps to the last. */
int PreviousField(struct Dialog *dialog)
{
    int i, previous = -1;

    for (i = 0; i < dialog->controlCount; i++) {
        if (dialog->controls[i]->kind == EDIT_FIELD) {
            if (dialog->controls[i]->active == 1) {
                dialog->controls[i]->active = 0;
                if (previous == -1) {
                    for (i = 0; i < dialog->controlCount; i++)
                        if (dialog->controls[i]->kind == EDIT_FIELD)
                            previous = i;
                }
                dialog->controls[previous]->active = 1;
                return 0;
            } else
                previous = i;
        }
    }
    return 0;
}

int CursorRight(struct Control *field)
{
    if (field->cursor < strlen(field->content.text))
        field->cursor++;
    return 0;
}

int CursorLeft(struct Control *field)
{
    if (field->cursor)
        field->cursor--;
    return 0;
}

int Backspace(struct Control *field)
{
    if (field->cursor) {
        CursorLeft(field);
        DeleteChar(field);
    }
    return 0;
}

/* Slide the remaining text, including its terminator, one byte left. */
int DeleteChar(struct Control *field)
{
    int i;
    char *text;

    if (field->cursor < field->limit) {
        text = field->content.text;
        for (i = field->cursor; i < field->limit; i++)
            text[i] = text[i + 1];
    }
    DrawField(field);
    return 0;
}

int InsertChar(struct Control *field, char key)
{
    int i;
    char *text = field->content.text;

    /* The original numeric check includes the colon after '9'. */
    if (key > 31 && strlen(text) < field->limit &&
        ((field->scan == NUMERIC && key >= '0' && key <= ':') ||
         field->scan != NUMERIC)) {
        if (field->accept) {
            if (field->accept(key, field)) {
                for (i = field->limit - 1; i > field->cursor; i--)
                    text[i] = text[i - 1];
                if (field->cursor < field->limit) {
                    text[field->cursor] = key;
                    field->cursor++;
                }
            }
        } else {
            for (i = field->limit - 1; i > field->cursor; i--)
                text[i] = text[i - 1];
            if (field->cursor < field->limit) {
                text[field->cursor] = key;
                field->cursor++;
            }
        }
        DrawField(field);
    }
    return 0;
}

/* The returned string belongs to the dialog. */
char *FieldText(int number, struct Dialog *dialog)
{
    int i;

    for (i = 0; i < dialog->controlCount; i++)
        if (dialog->controls[i]->kind == EDIT_FIELD &&
            dialog->controls[i]->number == number)
            return dialog->controls[i]->content.text;
    return NULL;
}

/* Programmatic changes put the cursor after the new text. */
int SetFieldText(int number, struct Dialog *dialog, char *text)
{
    int i;

    for (i = 0; i < dialog->controlCount; i++)
        if (dialog->controls[i]->kind == EDIT_FIELD &&
            dialog->controls[i]->number == number) {
            strcpy(dialog->controls[i]->content.text, text);
            dialog->controls[i]->cursor = strlen(text);
        }
    return 0;
}

/* Redraw the requested field without changing focus. */
int ShowField(int number, struct Dialog *dialog)
{
    int i;

    for (i = 0; i < dialog->controlCount; i++)
        if (dialog->controls[i]->kind == EDIT_FIELD &&
            dialog->controls[i]->number == number)
            DrawField(dialog->controls[i]);
    return 0;
}

int BlinkCursor(struct Dialog *dialog)
{
    int i, x, width;
    char saved;
    char *text;
    struct Control *field;
    long start;

    if (gxElapsedTime(lastBlink) >= BLINK_MS) {
        for (i = 0; i < dialog->controlCount; i++) {
            if (dialog->controls[i]->kind == EDIT_FIELD &&
                dialog->controls[i]->active == 1) {
                field = dialog->controls[i];
                text = field->content.text;
                txSetFont(fonts[field->font]);

                /* Temporarily end the string at the insertion point to
                   measure the prefix in a proportional font. */
                if (!field->cursor)
                    x = 0;
                else {
                    saved = text[field->cursor];
                    text[field->cursor] = '\0';
                    x = txStrWidth(text);
                    text[field->cursor] = saved;
                }
                width = txStrWidth(field->content.text);
                if (field->frame == ALIGN_LEFT)
                    x += field->x;
                else if (field->frame == ALIGN_CENTER)
                    x += field->x + field->width / 2 - width / 2;
                else
                    x += field->x + field->width - 2 * INSET - width;

                /* The second XOR stroke restores the original pixels. */
                grSetOp(gxXOR);
                grSetLineStyle(grLSOLID, 1);
                grSetColor(colors[field->paper]);
                grDisplayMouse(grHIDE);
                grDrawLine(x + INSET, field->y + 1, x + INSET,
                       field->y + field->height - INSET);
                grDisplayMouse(grSHOW);
                start = gxGetTime();
                while (gxElapsedTime(start) < BLINK_MS)
                    ;
                grDisplayMouse(grHIDE);
                grDrawLine(x + INSET, field->y + 1, x + INSET,
                       field->y + field->height - INSET);
                grDisplayMouse(grSHOW);
                grSetOp(gxSET);
                lastBlink = gxGetTime();
                return 0;
            }
        }
    }
    return 0;
}

/* A field may supply a further test for typed characters. */
int SetFieldFilter(int number, struct Dialog *dialog,
                   int (*accept)(int key, struct Control *field))
{
    int i;

    for (i = 0; i < dialog->controlCount; i++)
        if (dialog->controls[i]->kind == EDIT_FIELD &&
            dialog->controls[i]->number == number)
            dialog->controls[i]->accept = accept;
    return 0;
}
