/* Dialog helpers, event handling and text operations. */
#include "main.h"

#pragma segment Main

/* Expand the frame four pixels beyond the button so the thick outline
   clears its face. */
void FrameButton(ControlHandle button)
{
    Rect bounds;

    PenSize(3, 3);
    bounds = (**button).contrlRect;
    InsetRect(&bounds, -4, -4);
    FrameRoundRect(&bounds, 16, 16);
    PenSize(1, 1);
}

/* Draw a thick rounded frame around the dialog item, preserving the
   caller's pen settings. */
pascal void FrameDialogItem(DialogPtr dialog, short item)
{
    Rect bounds;
    Handle control;
    short kind;
    PenState savedPen;

    GetDItem(dialog, item, &kind, &control, &bounds);
    GetPenState(&savedPen);
    PenSize(3, 3);
    FrameRoundRect(&bounds, 16, 16);
    SetPenState(&savedPen);
}

void CautionMessage(Str255 text)
{
    PrepareAlert(text);
    CautionAlert(2003, 0);
}

void CenterDialog(DialogPtr dialog)
{
    Rect bounds;

    bounds = dialog->portRect;
    CenterDialogBounds(&bounds);
    MoveWindow(dialog, bounds.left, bounds.top, false);
}

/* Run the modal dialog here, then restore the caller's drawing port. */
short ShowCenteredDialog(short number)
{
    short item;
    GrafPtr saved;
    DialogPtr dialog;

    EndDialogInteraction();
    dialog = GetNewDialog(number, 0, (WindowPtr)-1);
    if (!dialog)
        ReportError(ResError(), centeredAlertError);
    else {
        GetPort(&saved);
        SetPort(dialog);
        CenterDialog(dialog);
        SetDefaultButton(dialog, 1, 2);
        ShowWindow(dialog);
        ModalDialog(0, &item);
        SetPort(saved);
        DisposDialog(dialog);
    }
    return item;
}

/* Prefer the game window. If any part would lie outside the desktop,
   center below the menu bar on the main screen. */
void CenterDialogBounds(Rect *bounds)
{
    Rect window;
    Point size;
    GrafPtr saved;
    RgnHandle outside;

    if (trailPort) {
        window = trailPort->portRect;
        GetPort(&saved);
        SetPort(trailPort);
        LocalToGlobal((Point *)&window.top);
        LocalToGlobal((Point *)&window.bottom);
        SetPort(saved);
    } else
        window = qd.screenBits.bounds;
    size = RectSize(bounds);
    bounds->left = window.left + (window.right - window.left - size.h) / 2;
    bounds->top = window.top + (window.bottom - window.top - size.v) / 2;
    bounds->right = bounds->left + size.h;
    bounds->bottom = bounds->top + size.v;
    outside = NewRgn();
    RectRgn(outside, bounds);
    DiffRgn(outside, *desktopRegion, outside);
    if (!EmptyRgn(outside)) {
        bounds->left = (qd.screenBits.bounds.right - size.h) / 2;
        bounds->right = bounds->left + size.h;
        bounds->top = 20 + (qd.screenBits.bounds.bottom - 20 - size.v) / 2;
        bounds->bottom = bounds->top + size.v;
    }
    DisposeRgn(outside);
}

/* Enter flashes the default button for eight ticks. Tab cycles
   through edit fields. GetDItem uses one-based indices, but the
   dialog stores a zero-based editField and a count minus one. */
Boolean DialogKey(DialogPtr dialog, EventRecord *event, short *item)
{
    signed char key;
    short current;
    short last;
    short next;
    long finalTicks;
    short kind;
    Handle control;
    Rect bounds;

    key = charCodeMask & event->message;
    if (event->what == keyDown && (key == returnKey || key == enterKey)) {
        *item = ((DialogPeek)dialog)->aDefItem;
        HiliteControl((ControlHandle)DialogItem(dialog, *item), 1);
        Delay(8, &finalTicks);
        HiliteControl((ControlHandle)DialogItem(dialog, *item), 0);
        return true;
    }
    if ((event->what == keyDown || event->what == autoKey)
        && key == tabKey && ((DialogPeek)dialog)->editField >= 0) {
        current = ((DialogPeek)dialog)->editField + 1;
        last = **(short **)((DialogPeek)dialog)->items + 1;
        next = current < last ? current + 1 : 1;
        while (next != current) {
            GetDItem(dialog, next, &kind, &control, &bounds);
            if ((kind & ~itemDisable) == editText)
                break;
            next = next < last ? next + 1 : 1;
        }
        SelIText(dialog, next, 0, 32767);
        return true;
    }
    return false;
}

/* A checked control counts only if visible, enabled and positioned
   with its upper left corner in the dialog's port. */
short ControlSelected(DialogPtr dialog, short item)
{
    short kind;
    ControlHandle control;
    union {
        Rect rect;
        Point topLeft;
    } bounds;

    GetDItem(dialog, item, &kind, (Handle *)&control, &bounds.rect);
    return GetCtlValue(control) && (**control).contrlHilite != 255 &&
           (**control).contrlVis != 0 && PtInRect(bounds.topLeft, &dialog->portRect);
}

Handle DialogItem(DialogPtr dialog, short item)
{
    short kind;
    Handle control;
    Rect bounds;

    GetDItem(dialog, item, &kind, &control, &bounds);
    return control;
}

void DialogBounds(DialogPtr dialog, short item, Rect *bounds)
{
    short kind;
    Handle control;

    GetDItem(dialog, item, &kind, &control, bounds);
}

void ShowNote(Str255 text)
{
    PrepareAlert(text);
    NoteAlert(2003, 0);
}

void SetItemValue(DialogPtr dialog, short item, short state)
{
    short kind;
    Handle control;
    Rect bounds;

    GetDItem(dialog, item, &kind, &control, &bounds);
    SetCtlValue((ControlHandle)control, state);
}

/* Only change controls whose current state disagrees with the selected
   item in this group. */
void SelectRadioButton(DialogPtr dialog, short first, short last, short selected)
{
    short item;
    Boolean checked;

    for (item = first; item <= last; ++item) {
        if ((checked = ControlSelected(dialog, item)) && item != selected)
            SetItemValue(dialog, item, 0);
        else if (!checked && item == selected)
            SetItemValue(dialog, item, 1);
    }
}

Point RectSize(const Rect *bounds)
{
    Point size;

    size.h = bounds->right - bounds->left;
    size.v = bounds->bottom - bounds->top;
    return size;
}

void ShowWarning(Str255 text)
{
    PrepareAlert(text);
    StopAlert(2003, 0);
}

/* A local trail action sends a dated event to all wagons. The
   eight-byte message includes the original trailing alignment byte. */
void BroadcastTrailAction(unsigned char action, unsigned char detail)
{
    struct {
        unsigned short year;
        unsigned char month, day, event, action, detail;
    } message;

    message.year = displayGame->year;
    message.month = displayGame->month;
    message.day = displayGame->day;
    message.event = 109;
    message.action = action;
    message.detail = detail;
    SendMessage(0, broadcast, 0, &message, sizeof(message), false);
}

/* Install the message and center the shared alert template before
   choosing the alert style. */
void PrepareAlert(Str255 text)
{
    Handle alert;
    Rect *bounds;

    EndDialogInteraction();
    ParamText(text, 0, 0, 0);
    alert = GetResource('ALRT', 2003);
    if (!alert)
        ReportError(ResError(), getAlertError);
    HLock(alert);
    bounds = (Rect *)*alert;
    CenterDialogBounds(bounds);
    HUnlock(alert);
}

/* A limit of two uses only the low bit. Other nonzero limits take
   the remainder after negating negative results in a signed short. */
short GameRandom(short limit)
{
    short value;

    switch (limit) {
    case 0:
        return 0;
    case 2:
        return Random() & 1;
    default:
        if ((value = Random()) < 0)
            value = -value;
        return value % limit;
    }
}

/* Record the model slot behind each visible row, optionally filtering
   on outstanding requests or excluding the local party. */
short FillWagonList(ListHandle list, short flags, short *slots)
{
    Cell cell;
    short omitLocal;
    unsigned short requestsOnly;
    unsigned char index, remaining;
    short n, i;

    requestsOnly = flags & 1;
    omitLocal = flags & 2;
    remaining = displayGame->count;
    cell.v = cell.h = 0;
    i = 0;
    n = 0;
    do {
        index = displayGame->slots[i];
        slots[n] = -1;
        if ((unsigned char)index != 255) {
            if (!requestsOnly || (requestsOnly && displayGame->records[index].requestedItem != 255)) {
                if (!(omitLocal && i == localSlot)) {
                    slots[n] = i;
                    ++n;
                    if (list) {
                        LAddRow(1, cell.v, list);
                        LSetCell(displayGame->leaderNames[i] + 1, displayGame->leaderNames[i][0], cell, list);
                    }
                    ++cell.v;
                }
            }
            --remaining;
        }
        ++i;
    } while (remaining && i < displayGame->slotCount && i < maxRecords);
    remaining = cell.v;
    if (remaining && list) {
        cell.v = 0;
        LSetSelect(true, cell, list);
    }
    return remaining;
}

/* Clear the host and wagon assignments in the display copy before
   restoring the menus. */
void EndSession(void)
{
    Record *party;
    short i;
    MenuHandle menu;

    SetSessionValue(0);
    players = 0;
    game->flags = 0;
    displayGame->flags = 0;
    displayGame->captain = 255;
    displayGame->host = 255;
    displayGame->hostRoute = 0;
    party = displayGame->records;
    for (i = 0; i < maxRecords; ++i, ++party) {
        displayGame->slots[i] = 255;
        party->recipient = 255;
        party->route = 0;
    }
    sessionState = 0;
    menu = GetMHandle(1001);
    DisableItem(menu, 6);
    DisableItem(menu, 2);
    EnableItem(menu, 1);
    menu = GetMHandle(1003);
    EnableItem(menu, 1);
    ClearAppleAction();
    QueueAction(TitleDialog);
}

/* The frame is a disabled user item around the default button.
   When it moves, invalidate the old border and the new frame. */
void SetDefaultButton(DialogPtr dialog, short button, short frame)
{
    short kind;
    Handle control;
    Rect newFrame;
    Rect oldFrame;
    GrafPtr savedPort;

    GetDItem(dialog, button, &kind, &control, &newFrame);
    InsetRect(&newFrame, -4, -4);
    GetDItem(dialog, frame, &kind, &control, &oldFrame);
    SetDItem(dialog, frame, userItem | itemDisable, (Handle)FrameDialogItem, &newFrame);
    ((DialogPeek)dialog)->aDefItem = button;
    if (!EqualRect(&newFrame, &oldFrame) && ((WindowPeek)dialog)->visible) {
        GetPort(&savedPort);
        SetPort(dialog);
        InvalRect(&oldFrame);
        InsetRect(&oldFrame, 4, 4);
        ValidRect(&oldFrame);
        InvalRect(&newFrame);
        SetPort(savedPort);
    }
}

/* Insert commas from the right while writing a Pascal string. */
void FormatAmount(long value, Str255 text)
{
    short j, i;
    Str255 digits;

    NumToString(value, digits);
    text[0] = digits[0] + (digits[0] - 1) / 3;
    for (j = 1, i = 1; j <= text[0]; ++j, ++i) {
        text[j] = digits[i];
        if ((digits[0] - i) % 3 == 0 && digits[0] != i)
            text[++j] = ',';
    }
}

/* Format cents as a decimal amount. Callers supply the dollar sign. */
void FormatMoney(long cents, Str255 text)
{
    FormatAmount(cents / 100, text);
    text[++text[0]] = '.';
    text[++text[0]] = cents % 100 / 10 + '0';
    text[++text[0]] = cents % 10 + '0';
}

/* Prefix the captain's name with the title from the trail labels. */
void LeaderName(Str255 text, unsigned char slot)
{
    text[0] = 0;
    if (slot == displayGame->captain)
        GetIndString(text, 3018, 10);
    AppendString(displayGame->leaderNames[slot], text);
}

/* Create and center the dialog. Its caller runs the interaction and
   owns the window. */
DialogPtr OpenDialog(short number)
{
    DialogPtr dialog;

    EndDialogInteraction();
    dialog = GetNewDialog(number, 0, (WindowPtr)-1);
    if (!dialog)
        ReportError(ResError(), openModalError);
    CenterDialog(dialog);
    ShowWindow(dialog);
    return dialog;
}

/* A negative slot selects the entire active list. An occupied slot
   can contribute twice, once for each mask with at least one hit. */
short CountFlags(const Model *model, short slot,
                 unsigned char mask, unsigned char extraMask)
{
    const Record *record;
    short i;
    short count = 0;

    if (slot < 0) {
        for (i = 0; i < model->slotCount; ++i) {
            if (model->slots[i] != 255) {
                record = &model->records[model->slots[i]];
                if (record->wagonFlags & mask)
                    ++count;
                if (record->extraFlags & extraMask)
                    ++count;
            }
        }
    } else if (slot < model->slotCount && model->slots[slot] != 255) {
        record = &model->records[model->slots[slot]];
        if (record->wagonFlags & mask)
            ++count;
        if (record->extraFlags & extraMask)
            ++count;
    }
    return count;
}

pascal void AppendString(const unsigned char *suffix, Str255 text)
{
    EditString(text, text[0], 0, suffix);
}

/* Compare the Pascal lengths first, then compare each byte exactly,
   including case. */
pascal Boolean SameString(const unsigned char *first, const unsigned char *second)
{
    short count;

    if (*first != *second)
        return false;
    count = *first;
    while (count > 0) {
        if (*++first != *++second)
            return false;
        --count;
    }
    return true;
}

/* Return the zero-based position of a nonempty pattern, or -1.
   After a partial match, resume one byte past the attempted start. */
pascal short FindString(const unsigned char *pattern, const unsigned char *text)
{
    short length;
    short remaining;
    short index;
    short available;
    short count;
    const unsigned char *start;
    const unsigned char *p;

    remaining = *text;
    ++text;
    length = *pattern;
    ++pattern;
    index = 0;
    while (remaining) {
        if (*pattern == *text) {
            start = text;
            available = remaining;
            p = pattern;
            count = length;
            while (remaining && count) {
                --count;
                --remaining;
                if (*p != *text)
                    break;
                ++p;
                ++text;
                if (!count)
                    return index;
            }
            text = start;
            remaining = available;
        }
        ++index;
        ++text;
        --remaining;
    }
    return -1;
}

/* The signed index keeps a failed search distinct from a byte offset. */
pascal Boolean ReplaceString(const unsigned char *key, Str255 text, const unsigned char *value)
{
    short position;

    position = FindString(key, text);
    if (position >= 0) {
        EditString(text, position, key[0], value);
        return true;
    }
    return false;
}

pascal void InsertString(const unsigned char *value, Str255 text, unsigned char position)
{
    EditString(text, position, 0, value);
}

/* Strip padding from both ends of a Pascal string, including the all-
   spaces case. */
pascal void TrimSpaces(Str255 text)
{
    Str255 trimmed;
    short last, first, length, i;

    if (text[0] != 0) {
        for (first = 1; first <= text[0]; first++)
            if (text[first] != ' ')
                break;
        if (first > text[0])
            CopyString(emptyTrimmed, text);
        else {
            for (last = text[0]; last > first; last--)
                if (text[last] != ' ')
                    break;
            if (last == first) {
                text[0] = 1;
                text[1] = text[first];
            } else {
                length = (last - first) + 1;
                for (i = 1; i <= length; i++)
                    trimmed[i] = text[first++];
                trimmed[0] = length;
                CopyString(trimmed, text);
            }
        }
    }
}
