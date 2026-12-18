/* Teachers can protect the Management menu, edit the List of Legends
   and choose the network, travel speed and hunting time settings. */
#include <Dialogs.h>
#include <Menus.h>
#include <Memory.h>
#include <Files.h>
#include <Resources.h>
#include <ToolUtils.h>
#include <Events.h>
#include <OSEvents.h>
#include <Lists.h>
#include <OSUtils.h>
#include <TextEdit.h>

#pragma segment Management

enum { singleUser, networkUser, networkLeader };
enum { managementMenu = 1004, managementStrings = 3003, speedChoices = 2048 };
enum { enableDialog = 2041, legendDialog, networkDialog, passwordDialog,
       resetAlert, timeDialog = 2047 };
enum { enterKey = 3, backspaceKey = 8, tabKey = 9, returnKey = 13,
       escapeKey = 27, leftKey = 28, rightKey = 29, upKey = 30,
       downKey = 31, deleteKey = 127 };

/* The 418-byte preferences record is also copied to the local settings.
   The option numbers identify their destinations in the game model.
   Bytes with no established meaning keep their offsets in this record. */
typedef struct {
    Str255 passwordHint;
    unsigned char password[12];
    short network;
    Boolean unknown270;
    unsigned char ticksPerDay, huntTimeIndex;
    unsigned char unknown273[5];
    Boolean journeyEnabled[8];
    Str15 journeyNames[8];
    unsigned char allowWagonTalk, option580, option581, option582;
} ConfigSettings;

/* Each table holds ten Pascal names and scores. The third word in the
   header is copied with the table, but Config never interprets it. */
typedef struct {
    Str27 name;
    long points;
} ScoreEntry;

typedef struct {
    short count, capacity, unknown4;
    ScoreEntry entries[10];
} ScoreList;

typedef struct {
    OSType signature;
    short version;
    Str31 title;
    ConfigSettings settings;
    ScoreList scores[2];
} Configuration;

ConfigSettings settings;
short configMode;
GrafPtr trailPort;

void ReportError(short error, const unsigned char *routine);
void ShowWarning(Str255 text);
DialogPtr OpenDialog(short number);
void CenterDialog(DialogPtr dialog);
void CenterDialogBounds(Rect *bounds);
void DialogBounds(DialogPtr dialog, short item, Rect *bounds);
Boolean DialogKey(DialogPtr dialog, EventRecord *event, short *item);
void SelectRadioButton(DialogPtr dialog, short first, short last, short selected);
void SetDefaultButton(DialogPtr dialog, short button, short frame);
short ControlSelected(DialogPtr dialog, short item);
Handle DialogItem(DialogPtr dialog, short item);
void FormatAmount(long number, Str255 text);
void LockScores(void);
void UnlockScores(void);
void RefreshConfiguration(void);
void WriteConfiguration(void);
void SetConfigMode(void);
short ScoreCount(void);
void GetScore(short index, long *score, Str255 name);
void ReadScores(short category);
void OpenScoreFile(short category);
void SaveScores(void);
void RemoveScore(const unsigned char *name, long score);
void DeleteScore(short rank);
short InsertScore(long score, Str255 text);

/* The dialog keeps its list handle in the window reference value.
   Redraw the frame and ask the List Manager to paint the visible rows. */
pascal void DrawList(DialogPtr dialog, short item)
{
    Rect bounds;
    short kind;
    Handle handle;
    GrafPtr savedPort;

    GetPort(&savedPort);
    SetPort(dialog);
    GetDItem(dialog, item, &kind, &handle, &bounds);
    EraseRect(&bounds);
    FrameRect(&bounds);
    LUpdate(dialog->visRgn, (ListHandle)GetWRefCon(dialog));
    SetPort(savedPort);
}

Boolean managementEnabled;
char networkAlertError[];

void ShowNote(Str255 text);
void EndDialogInteraction(void);
short ShowCenteredDialog(short number);
void ChangePassword(void);
void EnableManagement(void);
void ManageLegends(void);
void TimeOptions(void);
void NetworkOptions(void);
short ConfirmNetworkUser(Str255 text);

void IncorrectPassword(void)
{
    Str255 text;

    GetIndString(text, managementStrings, 1);
    ShowNote(text);
}

void MissingPassword(void)
{
    Str255 text;

    GetIndString(text, managementStrings, 2);
    ShowWarning(text);
}

/* Items 4 through 7 are the protected commands. Item 2 changes
   its wording so the user can enable management again. */
void DisableManagement(void)
{
    MenuHandle menu;
    Str255 label;
    short item;

    menu = GetMenu(managementMenu);
    item = 4;
    for (; item <= 7; item++)
        DisableItem(menu, item);
    GetIndString(label, managementMenu, 1);
    SetItem(menu, 2, label);
    managementEnabled = false;
}

/* MENU 1004 reserves item three for the separator. */
void ManagementMenu(short item)
{
    switch (item) {
    case 1:
        ShowCenteredDialog(2040);
        break;
    case 2:
        if (managementEnabled)
            DisableManagement();
        else
            EnableManagement();
        break;
    case 4:
        ManageLegends();
        break;
    case 5:
        TimeOptions();
        break;
    case 6:
        NetworkOptions();
        break;
    case 7:
        ChangePassword();
        break;
    }
}

/* Confirm before taking the shared settings from a network leader. */
void NetworkOptions(void)
{
    DialogPtr dialog;
    MenuHandle menu;
    short previous, choice, i;
    short item;
    Str255 text;

    dialog = OpenDialog(networkDialog);
    SetDefaultButton(dialog, 1, 3);
    previous = settings.network;
    SelectRadioButton(dialog, 4, 6, settings.network + 4);
    do {
        ModalDialog(0, &item);
        if (item >= 4 && item <= 6)
            SelectRadioButton(dialog, 4, 6, item);
    } while (item != 1 && item != 2);
    for (i = 4; i <= 6; i++)
        if (ControlSelected(dialog, i))
            choice = i - 4;
    if (item == 1 && previous != choice) {
        if (choice == networkUser) {
            GetIndString(text, 3000, 23);
            item = ConfirmNetworkUser(text);
        } else
            item = 1;
        if (item) {
            configMode = singleUser;
            LockScores();
            RefreshConfiguration();
            settings.network = choice;
            WriteConfiguration();
            UnlockScores();
            SetConfigMode();
        }
    }
    DisposDialog(dialog);
    menu = GetMenu(managementMenu);
    if (configMode != networkUser) {
        EnableItem(menu, 4);
        EnableItem(menu, 5);
    } else {
        DisableItem(menu, 4);
        DisableItem(menu, 5);
    }
}

/* End the dialog interaction before showing the centered alert.
   Only its first button confirms the switch to shared settings. */
short ConfirmNetworkUser(Str255 text)
{
    Handle alert;
    Rect *bounds;
    long result;

    EndDialogInteraction();
    ParamText(text, 0, 0, 0);
    alert = GetResource('ALRT', 2005);
    if (!alert)
        ReportError(ResError(), (unsigned char *)networkAlertError);
    HLock(alert);
    bounds = (Rect *)*alert;
    CenterDialogBounds(bounds);
    HUnlock(alert);
    result = CautionAlert(2005, 0);
    if (result == 1)
        return true;
    return false;
}

char networkAlertError[] = "NetworkAlert";

void WarnNetworkUser(void)
{
    Str255 text;

    if (configMode == networkUser) {
        GetIndString(text, 3000, 1);
        ShowNote(text);
    }
}

/* STR# 2048 contains the title followed by the six hunt lengths.
   This dialog stores the one-based menu item in the model options. */
Rect huntTimeBox, speedBox, timeMenuBox;
Point timeClick;
short huntTimeChoice, updateTimeOnly;

void DrawTimeOptions(DialogPtr dialog);

/* Report a click on the hunting time menu as item 998. This lets
   the dialog handle the pop-up separately from its radio buttons. */
pascal Boolean FilterTimeOptions(DialogPtr dialog, EventRecord *event, short *item)
{
    Boolean handled;
    signed char key;
    Rect bounds;
    short kind;
    Handle handle;
    ControlHandle control;

    handled = false;
    if (event->what == mouseDown) {
        timeClick = event->where;
        GlobalToLocal(&timeClick);
        if (PtInRect(timeClick, &timeMenuBox) == true) {
            *item = 998;
            handled = true;
        }
    } else if (event->what == keyDown) {
        key = event->message & charCodeMask;
        if (key == returnKey || key == enterKey) {
            *item = 1;
            GetDItem(dialog, 1, &kind, &handle, &bounds);
            control = (ControlHandle)handle;
            HiliteControl(control, 10);
            handled = true;
        } else if ((event->modifiers & cmdKey) && key == '.') {
            *item = 2;
            GetDItem(dialog, 2, &kind, &handle, &bounds);
            control = (ControlHandle)handle;
            HiliteControl(control, 10);
            handled = true;
        }
    } else if (event->what == updateEvt) {
        BeginUpdate(dialog);
        DrawTimeOptions(dialog);
        EndUpdate(dialog);
    }
    return handled;
}

/* Save the pop-up bounds for hit testing. A change to the time
   alone leaves the dialog frame and speed controls in place. */
void DrawTimeOptions(DialogPtr dialog)
{
    Rect bounds;
    short kind;
    Handle handle;
    Str255 text;
    short h, v;

    if (!updateTimeOnly) {
        GetDItem(dialog, 1, &kind, &handle, &bounds);
        PenSize(3, 3);
        InsetRect(&bounds, -4, -4);
        FrameRoundRect(&bounds, 16, 16);
        PenSize(1, 1);
        PenPat(&qd.gray);
        FrameRect(&speedBox);
        PenNormal();
    }
    TextFont(0);
    TextSize(12);
    bounds = huntTimeBox;
    h = bounds.left + 5;
    v = bounds.bottom - 5;
    MoveTo(h, v);
    GetIndString(text, speedChoices, 1);
    DrawString(text);
    bounds.left += StringWidth(text) + 10;
    EraseRect(&bounds);
    h = bounds.left + 15;
    MoveTo(h, v);
    GetIndString(text, speedChoices, huntTimeChoice + 1);
    DrawString(text);
    FrameRect(&bounds);
    timeMenuBox = bounds;
    MoveTo(bounds.left + 1, bounds.bottom);
    LineTo(bounds.right, bounds.bottom);
    LineTo(bounds.right, bounds.top + 1);
    if (!updateTimeOnly)
        DrawDialog(dialog);
    else
        updateTimeOnly = 0;
}

Rect huntTimeBox = { 130, 8, 150, 194 };
Rect speedBox = { 37, 41, 111, 173 };

/* The speed controls are ordered Fast, Medium, Slow. Their model
   values give the number of ticks for one simulated day. */
void TimeOptions(void)
{
    DialogPtr dialog;
    Rect bounds;
    short kind;
    Handle handle;
    ControlHandle active, control;
    Str255 text;
    short item;
    MenuHandle menu;
    GrafPtr previous;
    signed char done;
    signed char changed;
    long choice;
    short i, savedState, selected;

    dialog = GetNewDialog(timeDialog, 0, (WindowPtr)-1);
    CenterDialog(dialog);
    ShowWindow(dialog);
    SelectWindow(dialog);
    GetPort(&previous);
    SetPort(dialog);
    updateTimeOnly = 0;

    /* Edit both choices locally. The speed buttons use dialog items
       3 to 5 and the duration menu uses a one-based index. */
    huntTimeChoice = settings.huntTimeIndex;
    switch (settings.ticksPerDay) {
    case 2:
        GetDItem(dialog, 3, &kind, &handle, &bounds);
        active = (ControlHandle)handle;
        SetCtlValue(active, 1);
        break;
    case 4:
        GetDItem(dialog, 4, &kind, &handle, &bounds);
        active = (ControlHandle)handle;
        SetCtlValue(active, 1);
        break;
    case 8:
        GetDItem(dialog, 5, &kind, &handle, &bounds);
        active = (ControlHandle)handle;
        SetCtlValue(active, 1);
        break;
    }
    DrawTimeOptions(dialog);
    done = false;
    do {
        ModalDialog(FilterTimeOptions, &item);
        GetDItem(dialog, item, &kind, &handle, &bounds);
        active = (ControlHandle)handle;
        if (item == 1 || item == 2)
            done = true;
        if (item >= 3 && item <= 5) {
            for (i = 3; i <= 5; i++) {
                GetDItem(dialog, i, &kind, &handle, &bounds);
                control = (ControlHandle)handle;
                SetCtlValue(control, 0);
            }
            SetCtlValue(active, 1);
        }
        bounds = huntTimeBox;

        /* FilterTimeOptions reports a click on the drawn menu as item
           998. Position the popup in screen coordinates beside its label. */
        if (PtInRect(timeClick, &timeMenuBox) == true && item == 998) {
            changed = false;
            TextFont(0);
            TextSize(12);
            menu = GetMenu(52);
            if (menu) {
                InsertMenu(menu, -1);
                GetIndString(text, speedChoices, 1);
                bounds.right = bounds.left + StringWidth(text) + 10;
                InvertRect(&bounds);
                timeClick.v = bounds.top;
                timeClick.h = bounds.right;
                LocalToGlobal(&timeClick);
                CheckItem(menu, huntTimeChoice, true);
                choice = PopUpMenuSelect(menu, timeClick.v, timeClick.h, huntTimeChoice);
                /* A zero item in the low word means the user dismissed the menu. */
                if (huntTimeChoice != LoWord(choice) && LoWord(choice) > 0) {
                    CheckItem(menu, huntTimeChoice, false);
                    changed = true;
                    huntTimeChoice = LoWord(choice);
                }
                DeleteMenu(52);
                InvertRect(&bounds);
                if (changed == true) {
                    bounds = huntTimeBox;
                    bounds.left += StringWidth(text) + 10;
                    InsetRect(&bounds, 1, 1);
                    EraseRect(&bounds);
                    InsetRect(&bounds, -1, -1);
                    MoveTo(bounds.left + 15, bounds.bottom - 5);
                    GetIndString(text, speedChoices, huntTimeChoice + 1);
                    DrawString(text);
                }
            }
        }
    } while (!done);

    /* Only OK writes the settings. Refresh them under the lock first
       so saving these two choices preserves other changes. */
    if (item == 1) {
        savedState = configMode;
        configMode = singleUser;
        LockScores();
        RefreshConfiguration();
        settings.huntTimeIndex = huntTimeChoice;
        i = 3;
        do {
            GetDItem(dialog, i, &kind, &handle, &bounds);
            active = (ControlHandle)handle;
            selected = GetCtlValue(active);
            ++i;
        } while (!selected && i <= 5);
        --i;
        switch (i) {
        case 5:
            settings.ticksPerDay = 8;
            break;
        case 4:
            settings.ticksPerDay = 4;
            break;
        case 3:
            settings.ticksPerDay = 2;
            break;
        }
        WriteConfiguration();
        UnlockScores();
        configMode = savedState;
    }
    SetPort(previous);
    DisposDialog(dialog);
}

/* Each List Manager cell contains a long score followed by the
   name characters without their Pascal length byte. */
typedef struct {
    long score;
    unsigned char name[256];
} LegendCellData;

short legendNameWidth;
Handle activeListDefinition;
unsigned char listInstallError[], installListError[];
unsigned char highScoreOpenError[], highScoreCloseError[];

/* Suspend drawing while replacing up to ten rows. Store each
   name without the Pascal length byte, after its four-byte score. */
void FillLegendsList(ListHandle list)
{
    Cell cell;
    LegendCellData row;
    Str255 name;
    short i, count;

    LDoDraw(false, list);
    LDelRow(10, 0, list);
    count = ScoreCount();
    for (i = 0; i < count; i++) {
        GetScore(i, &row.score, name);
        BlockMove(&name[1], row.name, name[0]);
        SetPt(&cell, 0, i);
        LAddRow(1, i, list);
        LSetCell((Ptr)&row, name[0] + sizeof(long), cell, list);
    }
    LDoDraw(true, list);
}

/* Leave space for nine digits, shorten the name to fit the space
   on the left, then align the actual score to the right edge. */
pascal void LegendCell(short message, Boolean selected, Rect *rect, Cell cell,
                       short offset, short length, ListHandle list)
{
#pragma unused(cell)
    FontInfo font;
    Str255 text;
    long score;
    Rect bounds;
    short width;
    LegendCellData *row;

    bounds = *rect;
    switch (message) {
    case lInitMsg:
        GetFontInfo(&font);
        SetPt(&(**list).indent, 4, font.ascent + font.leading - 1);
        break;
    case lDrawMsg:
        HLock((Handle)(**list).cells);
        EraseRect(&bounds);
        row = (LegendCellData *)(offset + *(**list).cells);
        BlockMove((Ptr)row, (Ptr)&score, sizeof(long));
        FormatAmount(score, text);
        width = StringWidth(text);
        legendNameWidth = bounds.right - bounds.left - 9 * CharWidth('0') + 4;
        length -= sizeof(long);
        while (TextWidth(row->name, 0, length) > legendNameWidth)
            length--;
        MoveTo(bounds.left + (**list).indent.h, bounds.top + (**list).indent.v);
        DrawText(row->name, 0, length);
        MoveTo(bounds.right - 4 - width, bounds.top + (**list).indent.v);
        DrawString(text);
        if (selected)
            InvertRect(&bounds);
        HUnlock((Handle)(**list).cells);
        break;
    case lHiliteMsg:
        InvertRect(&bounds);
        break;
    case lCloseMsg:
        break;
    }
}

/* LDEF 1 has a replaceable procedure address following its first
   word. The dialog uses a custom list only when it supplies a handler. */
typedef struct {
    short entry;
    long drawAddress;
} ListDefinition;

/* Reserve 15 pixels for a scroll bar if requested. The window
   points to the list and the list remembers its dialog item number. */
ListHandle InstallLegendList(DialogPtr dialog, short item, Boolean scroll,
                             char flags, long address)
{
    short kind;
    Handle handle;
    Rect bounds, view, cells;
    Cell size;
    Handle definition;
    ListHandle list;

    GetDItem(dialog, item, &kind, &handle, &bounds);
    view = bounds;
    InsetRect(&view, 1, 1);
    if (scroll)
        view.right -= 15;
    SetRect(&cells, 0, 0, 1, 0);
    SetPt(&size, 0, 0);
    if (address) {
        definition = GetResource('LDEF', 1);
        if (!definition)
            ReportError(ResError(), listInstallError);
        activeListDefinition = definition;
        ((ListDefinition *)*definition)->drawAddress = address;
    }
    list = LNew(&view, &cells, size, address == 0 ? 0 : 1, dialog, true, false, false, scroll);
    if (!list)
        ReportError(MemError(), installListError);
    else {
        (**list).selFlags = flags;
        LSetSelect(true, size, list);
        SetDItem(dialog, item, kind, (Handle)DrawList, &bounds);
        SetWRefCon(dialog, (long)list);
        (**list).refCon = item;
    }
    return list;
}

/* Release the list before clearing the callback in the shared definition. */
void RemoveLegendList(DialogPtr dialog)
{
    ListHandle list;
    short kind;
    Handle handle;
    Rect bounds;

    list = (ListHandle)GetWRefCon(dialog);
    GetDItem(dialog, (**list).refCon, &kind, &handle, &bounds);
    SetDItem(dialog, (**list).refCon, kind, 0, &bounds);
    LDispose(list);
    SetWRefCon(dialog, 0);
    if (activeListDefinition) {
        ((ListDefinition *)*activeListDefinition)->drawAddress = 0;
        ReleaseResource(activeListDefinition);
        activeListDefinition = 0;
    }
}

unsigned char listInstallError[14] = "\pLInstallList";
unsigned char installListError[14] = "\pInstallList";

/* Command-A selects the entire list. Plain clicks deselect other
   rows, while Shift and Command preserve List Manager selection. */
pascal Boolean FilterLegendList(DialogPtr dialog, EventRecord *event, short *item)
{
    GrafPtr savedPort;
    Point click;
    short kind;
    Handle handle;
    Rect bounds;
    Cell cell;
    Rect first, last, rows;
    Cell all;
    EventRecord release;
    Rect row;
    ListHandle list;
    Boolean handled, doubleClick;

    list = (ListHandle)GetWRefCon(dialog);
    handled = false;
    if (DialogKey(dialog, event, item))
        handled = true;
    else if (!((**list).selFlags & lOnlyOne) && event->what == keyDown
        && (event->message & charCodeMask) == 'a' && (event->modifiers & cmdKey) > 0) {
        SetPt(&all, 0, 0);
        while (all.v < (**list).dataBounds.bottom) {
            LSetSelect(true, all, list);
            all.v++;
        }
        handled = true;
    } else if (event->what == mouseDown) {
        GetPort(&savedPort);
        SetPort(dialog);
        click = event->where;
        GlobalToLocal(&click);
        GetDItem(dialog, (**list).refCon, &kind, &handle, &bounds);
        InsetRect(&bounds, 1, 1);
        if (PtInRect(click, &bounds)) {
            if (!(event->modifiers & (shiftKey | cmdKey))) {
                SetPt(&cell, 0, (**list).dataBounds.bottom - 1);
                while (cell.v >= 0) {
                    LRect(&row, cell, list);
                    if (!PtInRect(click, &row) && LGetSelect(false, &cell, list))
                        LSetSelect(false, cell, list);
                    cell.v--;
                }
            }
            doubleClick = LClick(click, event->modifiers, list);
            /* Test the release against just the visible rows. The blank
               space below a short list counts as an empty selection. */
            SetPt(&cell, 0, 0);
            LRect(&first, cell, list);
            SetPt(&cell, 0, (**list).dataBounds.bottom - 1);
            LRect(&last, cell, list);
            SetRect(&rows, first.left, first.top, last.right, last.bottom);
            SectRect(&rows, &(**list).rView, &rows);
            OSEventAvail(mUpMask, &release);
            click = release.where;
            GlobalToLocal(&click);
            if (PtInRect(click, &rows)) {
                SetPt(&cell, 0, 0);
                if (LGetSelect(true, &cell, list)) {
                    /* Item 512 means no row. Row zero starts at 513 and a double
                       click adds 1024 to the selected item's number. */
                    *item = 513 + cell.v;
                    if (doubleClick)
                        *item += 1024;
                } else
                    *item = 512;
            } else
                *item = 512;
            handled = true;
        }
        SetPort(savedPort);
    }
    return handled;
}

/* The CONF resource holds two score tables after the game options.
   Removing entries changes the on-screen list first. Done commits
   those removals, while Original restores the application's default scores. */
void ManageLegends(void)
{
    DialogPtr dialog;
    short item, answer;
    Cell cell;
    LegendCellData row;
    short length;
    Str255 names[10];
    long scores[10];
    Boolean done;
    Handle resource;
    ScoreList *defaults;
    Handle alert;
    Rect *bounds;
    GrafPtr previous;
    ListHandle list;
    short count, i, removed, category;

    list = 0;
    removed = 0;
    category = 0;
    GetPort(&previous);
    dialog = OpenDialog(legendDialog);
    list = InstallLegendList(dialog, 4, false, 0, (long)LegendCell);
    ReadScores(category);
    FillLegendsList(list);
    SetDefaultButton(dialog, 2, 3);
    HiliteControl((ControlHandle)DialogItem(dialog, 1), 255);
    do {
        ModalDialog(FilterLegendList, &item);
        done = item == 2;
        if (item == 1) {
            /* Remove selected rows from the display immediately. Keep names
               and scores together so later deletions need no row numbers. */
            LDoDraw(false, list);
            SetPt(&cell, 0, 0);
            while (LGetSelect(true, &cell, list)) {
                length = sizeof(LegendCellData);
                LGetCell((Ptr)&row, &length, cell, list);
                length -= (Ptr)row.name - (Ptr)&row;
                scores[removed] = row.score;
                BlockMove(row.name, &names[removed][1], length);
                names[removed][0] = length;
                removed++;
                LDelRow(1, cell.v, list);
            }
            LDoDraw(true, list);
            DrawList(dialog, 4);
        } else if (done) {
            /* Commit queued removals when the dialog closes. */
            if (removed > 0) {
                OpenScoreFile(category);
                for (i = 0; i < removed; i++)
                    RemoveScore(names[i], scores[i]);
                SaveScores();
                removed = 0;
            }
        } else if (item == 6) {
            alert = GetResource('ALRT', resetAlert);
            if (!alert)
                ReportError(ResError(), highScoreOpenError);
            HLock(alert);
            bounds = (Rect *)*alert;
            CenterDialogBounds(bounds);
            HUnlock(alert);
            answer = StopAlert(resetAlert, 0);
            if (answer == 2) {
                /* Reset replaces this category immediately with the defaults
                   from the application resource. */
                resource = GetResource('CONF', 1000);
                if (!resource)
                    ReportError(ResError(), highScoreCloseError);
                HLock(resource);
                defaults = &((Configuration *)*resource)->scores[category];
                OpenScoreFile(category);
                count = ScoreCount();
                for (i = 0; i < count; i++)
                    DeleteScore(0);
                count = defaults->count;
                for (i = 0; i < count; i++)
                    InsertScore(defaults->entries[i].points, defaults->entries[i].name);
                SaveScores();
                HUnlock(resource);
                ReadScores(category);
                FillLegendsList(list);
                DrawList(dialog, 4);
            }
        }
        SetPt(&cell, 0, 0);
        HiliteControl((ControlHandle)DialogItem(dialog, 1), LGetSelect(true, &cell, list) ? 0 : 255);
    } while (item != 2);
    SetPort(previous);
    HideWindow(dialog);
    RemoveLegendList(dialog);
    DisposDialog(dialog);
    InvalRect(&trailPort->portRect);
}

unsigned char highScoreOpenError[12] = "\pHSDialog()";
unsigned char highScoreCloseError[12] = "\pHSDialog()";

/* The hint is a Pascal string. The configuration record reserves
   twelve bytes for the password, with a ten-character limit. */
unsigned char emptyHint[2];
short passwordField;
TEHandle passwordEdit;
unsigned char passwordInstallError[];

pascal Boolean FilterChangePassword(DialogPtr, EventRecord *, short *);

/* Confirm the current password before accepting a new one.
   Refresh the settings under the lock to preserve unrelated changes. */
void ChangePassword(void)
{
    DialogPtr dialog;
    short item;
    Str255 text;
    short savedState, i;

    dialog = OpenDialog(passwordDialog);
    SetIText(DialogItem(dialog, 8), settings.passwordHint);
    do {
        ModalDialog(FilterChangePassword, &item);
        if (item == 1) {
            GetIText(DialogItem(dialog, 6), text);
            if (EqualString(settings.password, text, false, true)) {
                GetIText(DialogItem(dialog, 7), text);
                if (text[0] == 0) {
                    MissingPassword();
                    item = 0;
                }
            } else {
                SelIText(dialog, 6, 0, 1000);
                IncorrectPassword();
                item = 0;
            }
        }
    } while (item != 1 && item != 2);
    if (item == 1) {
        savedState = configMode;
        configMode = singleUser;
        LockScores();
        RefreshConfiguration();
        GetIText(DialogItem(dialog, 7), text);
        /* The copy loop can write an eleventh character, but the
           stored length limits the password to ten characters. */
        for (i = 1; i <= 11 && i <= text[0]; i++)
            settings.password[i] = text[i];
        settings.password[0] = text[0] > 10 ? 10 : text[0];
        GetIText(DialogItem(dialog, 8), settings.passwordHint);
        WriteConfiguration();
        UnlockScores();
        configMode = savedState;
    }
    DisposDialog(dialog);
}

/* The first two fields accept printable non-space characters.
   For the multiline hint, try a keystroke in a copy so the edit
   can be refused if it would run over three lines. */
pascal Boolean FilterChangePassword(DialogPtr dialog, EventRecord *event, short *item)
{
    signed char key;
    TEHandle edit, copy, original;
    Rect empty;

    if (event->what == keyDown || event->what == autoKey) {
        if ((key = charCodeMask & event->message) == returnKey || key == enterKey) {
            event->message = tabKey;
            return false;
        }
    }
    if (DialogKey(dialog, event, item))
        return true;
    if ((event->what == keyDown || event->what == autoKey)
        && (((DialogPeek)dialog)->editField + 1 == 7 || ((DialogPeek)dialog)->editField + 1 == 6)) {
        if ((key >= '!' && key <= '~') || (key >= backspaceKey && key <= tabKey)
            || (key >= leftKey && key <= downKey)) {
            if (key == escapeKey || key == deleteKey) {
                event->message = backspaceKey;
                return false;
            }
            if (key == backspaceKey)
                return false;
            edit = ((DialogPeek)dialog)->textH;
            if ((**edit).teLength - ((**edit).selEnd - (**edit).selStart) < 10)
                return false;
            SysBeep(1);
            return true;
        } else {
            *item = 0;
            return true;
        }
    } else if ((event->what == keyDown || event->what == autoKey)
               && ((DialogPeek)dialog)->editField + 1 == 8) {
        if (key == escapeKey || key == deleteKey)
            key = backspaceKey;
        empty.top = empty.left = empty.bottom = empty.right = 0;
        original = ((DialogPeek)dialog)->textH;
        copy = original;
        if (!HandToHand((Handle *)&copy)) {
            if (!HandToHand(&(**copy).hText)) {
                (**copy).viewRect = empty;
                TEKey(key, copy);
                /* A successful edit returns here before either disposal. */
                if ((**copy).nLines <= 3)
                    return false;
                DisposHandle((**copy).hText);
            }
            DisposHandle((Handle)copy);
        }
        SysBeep(1);
        return true;
    }
    return false;
}

/* The dialog displays bullets. A separate TextEdit record outside
   the dialog's visible area follows the selection and keystrokes. */
void InstallPasswordField(DialogPtr dialog, short field)
{
    Rect bounds;

    DialogBounds(dialog, field, &bounds);
    OffsetRect(&bounds, 512, 512);
    passwordEdit = TENew(&bounds, &bounds);
    if (!passwordEdit)
        ReportError(MemError(), passwordInstallError);
    passwordField = field;
}

void ReadPasswordField(Str255 text)
{
    GetIText((**passwordEdit).hText, text);
}

void RemovePasswordField(void)
{
    TEDispose(passwordEdit);
    passwordEdit = 0;
}

pascal Boolean FilterPassword(DialogPtr dialog, EventRecord *event, short *item)
{
    TEHandle edit;
    signed char key;

    if (DialogKey(dialog, event, item))
        return true;
    if ((event->what == keyDown || event->what == autoKey)
        && ((DialogPeek)dialog)->editField + 1 == passwordField) {
        key = charCodeMask & event->message;
        if ((key >= '!' && key <= '~') || (key >= backspaceKey && key <= tabKey)
            || (key >= leftKey && key <= downKey)) {
            edit = ((DialogPeek)dialog)->textH;
            TESetSelect((**edit).selStart, (**edit).selEnd, passwordEdit);
            if (key >= ' ')
                event->message = (signed char)'\245';  /* MacRoman bullet */
            if (key != tabKey && (key < leftKey || key > downKey))
                TEKey(key, passwordEdit);
        } else {
            *item = 0;
            return true;
        }
    }
    return false;
}

unsigned char editGetError[], editReleaseError[];
short demonstration;
pascal void CopyString(const unsigned char *source, unsigned char *destination);

/* The demo shows contact information. The retail version checks
   the password. Only the last two commands are enabled for users
   taking their settings from a network leader. */
void EnableManagement(void)
{
    DialogPtr dialog;
    short item, error;
    Str255 text, contactNumber, second, third;
    MenuHandle menu;
    Handle resource;

    if (demonstration) {
        GetIndString(text, 2102, 1);
        resource = GetResource('MECC', 0);
        if (!resource) {
            ReportError(ResError(), editGetError);
            return;
        }
        /* MECC 0 holds two Pascal strings of 16 bytes each. The demo
           uses the second phone number in its notice. */
        CopyString((unsigned char *)&(*resource)[16], contactNumber);
        ReleaseResource(resource);
        error = ResError();
        if (error != noErr)
            ReportError(error, editReleaseError);
        DisposHandle(resource);
        GetIndString(second, 2102, 2);
        GetIndString(third, 2102, 3);
        ParamText(text, contactNumber, second, third);
        dialog = OpenDialog(2106);
        SetDefaultButton(dialog, 2, 3);
        ModalDialog(0, &item);
        DisposDialog(dialog);
        menu = GetMenu(managementMenu);
        if (configMode != networkUser) {
            EnableItem(menu, 4);
            EnableItem(menu, 5);
        }
        EnableItem(menu, 6);
        EnableItem(menu, 7);
        GetIndString(text, managementMenu, 2);
        SetItem(menu, 2, text);
        managementEnabled = true;
    } else {
        dialog = OpenDialog(enableDialog);
        SetDefaultButton(dialog, 1, 3);
        if (settings.passwordHint[0] == 0)
            SetIText(DialogItem(dialog, 6), emptyHint);
        SetIText(DialogItem(dialog, 7), settings.passwordHint);
        InstallPasswordField(dialog, 5);
        do {
            ModalDialog(FilterPassword, &item);
            if (item == 1) {
                ReadPasswordField(text);
                if (EqualString(settings.password, text, false, true)) {
                    menu = GetMenu(managementMenu);
                    if (configMode != networkUser) {
                        EnableItem(menu, 4);
                        EnableItem(menu, 5);
                    }
                    EnableItem(menu, 6);
                    EnableItem(menu, 7);
                    GetIndString(text, managementMenu, 2);
                    SetItem(menu, 2, text);
                    managementEnabled = true;
                } else {
                    SelIText(dialog, 5, 0, 2000);
                    IncorrectPassword();
                    item = 0;
                }
            }
        } while (item != 1 && item != 2);
        RemovePasswordField();
        DisposDialog(dialog);
        if (item == 1)
            WarnNetworkUser();
    }
}

unsigned char passwordInstallError[12] = "\pPWInstall";

unsigned char editGetError[24] = DISK_MESSAGE(editGetError);
unsigned char editReleaseError[28] = DISK_MESSAGE(editReleaseError);
