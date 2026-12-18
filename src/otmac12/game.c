/* Game menu in the Macintosh diskette edition. */
#include <Dialogs.h>
#include <Menus.h>
#include <Memory.h>
#include <Resources.h>
#include <ToolUtils.h>

#pragma segment Game

enum { gameMenuID = 1003, introductionItem = 1, soundItem = 2, checkMark = 18 };
enum { introductionDialog = 2050, firstPicture = 2050, firstPage = 1, lastPage = 3 };
enum { nextButton = 1, doneButton, previousButton, defaultFrame, pictureItem };
enum { enabled = 0, disabled = 255 };

Boolean effectsEnabled = true;
unsigned char pictureRoutine[] = "\pPictProc";

DialogPtr OpenDialog(short number);
void SetDefaultButton(DialogPtr dialog, short button, short frame);
void ReportError(short code, const unsigned char *routine);
void StopEffect(void);
void Introduction(void);
void ToggleSound(void);
void SetDialogControls(DialogPtr dialog, short previous, short next);
pascal void PictProc(DialogPtr dialog, short item);

/* The menu returns one-based item numbers. The sound command
   toggles a check mark in place. */
void GameMenu(short choice)
{
    switch (choice) {
    case introductionItem:
        Introduction();
        break;
    case soundItem:
        ToggleSound();
        break;
    }
}

/* Keep the user inside the three-page introduction. Return advances
   one page until Done becomes the default on the last page. */
void PageButtons(DialogPtr dialog, short page)
{
    if (page == firstPage) {
        SetDialogControls(dialog, disabled, enabled);
        SetDefaultButton(dialog, nextButton, defaultFrame);
    } else if (page == lastPage) {
        SetDialogControls(dialog, enabled, disabled);
        SetDefaultButton(dialog, doneButton, defaultFrame);
    } else {
        SetDialogControls(dialog, enabled, enabled);
        SetDefaultButton(dialog, nextButton, defaultFrame);
    }
}

void Introduction(void)
{
    short item;
    Handle control;
    Rect bounds;
    GrafPtr saved;
    DialogPtr dialog;
    short page, done;

    page = firstPage;
    done = false;
    dialog = OpenDialog(introductionDialog);
    PageButtons(dialog, page);

    /* PictProc gets its page number from the window's reference value,
       so it can also repaint the page after an update event. */
    GetDItem(dialog, pictureItem, &item, &control, &bounds);
    SetDItem(dialog, pictureItem, item, (Handle)PictProc, &bounds);
    SetWRefCon(dialog, page);
    do {
        ModalDialog(0, &item);
        switch (item) {
        case nextButton:
            page++;
            break;
        case doneButton:
            done = true;
            break;
        case previousButton:
            page--;
            break;
        }
        if (!done) {
            PageButtons(dialog, page);
            SetWRefCon(dialog, page);
            GetPort(&saved);
            SetPort(dialog);
            BeginUpdate(dialog);
            EraseRect(&dialog->portRect);
            EndUpdate(dialog);
            DrawDialog(dialog);
            SetPort(saved);
        }
    } while (!done);
    DisposDialog(dialog);
}

/* The bottom strip holds the buttons. Erase only the picture above it. */
pascal void PictProc(DialogPtr dialog, short item)
{
#pragma unused(item)
    Rect bounds;
    short page;
    PicHandle picture;

    bounds = dialog->portRect;
    bounds.bottom = 266;
    EraseRect(&bounds);
    page = GetWRefCon(dialog);
    picture = GetPicture(page + (firstPicture - firstPage));
    if (!picture)
        ReportError(ResError(), pictureRoutine);
    HNoPurge((Handle)picture);
    bounds = (**picture).picFrame;
    OffsetRect(&bounds, 10, 6);
    DrawPicture(picture, &bounds);
    HPurge((Handle)picture);
}

/* HiliteControl uses 0 for an active button and 255 to gray it out.
   The first and last pages disable one direction each. */
void SetDialogControls(DialogPtr dialog, short previous, short next)
{
    short kind;
    Handle control;
    Rect bounds;

    GetDItem(dialog, nextButton, &kind, &control, &bounds);
    HiliteControl((ControlHandle)control, next);
    GetDItem(dialog, previousButton, &kind, &control, &bounds);
    HiliteControl((ControlHandle)control, previous);
}

/* Turning off sound also stops the effect already playing. */
void ToggleSound(void)
{
    char mark;

    effectsEnabled = !effectsEnabled;
    if (!effectsEnabled) {
        StopEffect();
        mark = 0;
    } else
        mark = checkMark;
    SetItemMark(GetMenu(gameMenuID), soundItem, mark);
}
