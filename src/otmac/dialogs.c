#include "game.h"
#include <Aliases.h>

#pragma segment Main

/* Expand the button's bounds by four pixels to leave a gap inside the
   three-pixel default ring. */
void FrameButton(ControlHandle button)
{
    Rect bounds;

    PenSize(3, 3);
    bounds = (**button).contrlRect;
    InsetRect(&bounds, -4, -4);
    FrameRoundRect(&bounds, 16, 16);
    PenSize(1, 1);
}

/* The dialog item already specifies the ring's bounds. Restore the
   caller's pen after drawing the thick border. */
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

/* Item 1 is the default. Return the player's choice after restoring the
   drawing port and disposing of the temporary dialog. */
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
    DiffRgn(outside, GetGrayRgn(), outside);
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

/* Only change buttons whose state is wrong. The selected value is a
   dialog item number within this group. */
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

/* Supply the alert's first text substitution and center the rectangle
   stored at the start of the alert resource. */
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
        value = Random();
        if (value < 0)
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
    short requestsOnly;
    unsigned char index, remaining;
    short n, i;

    requestsOnly = flags & 1;
    omitLocal = flags & 2;
    remaining = displayGame->count;
    cell.h = cell.v = 0;
    i = 0;
    n = 0;
    do {
        index = displayGame->slots[i];
        slots[n] = -1;
        if (index != 255) {
            if (!requestsOnly || (requestsOnly && displayGame->records[index].requestedItem != 255)) {
                if (!omitLocal || i != localSlot) {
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

/* Clear every player's route and mark vacant slots with 255 before
   returning to the title dialog. */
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

/* Center and show the window here. The caller handles its items and
   decides when to close it. */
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

pascal void AppendString(ConstStr255Param suffix, Str255 text)
{
    EditString(text, text[0], 0, suffix);
}

/* The first byte gives the Pascal string length. Compare exactly that
   many bytes, including case and any embedded zeros. */
pascal Boolean SameString(ConstStr255Param first, ConstStr255Param second)
{
    short count;

    if (*first != *second)
        return false;
    count = *first;
    while (count > 0) {
        ++first;
        ++second;
        if (*first != *second)
            return false;
        --count;
    }
    return true;
}

/* Return the zero-based position of a nonempty pattern, or -1.
   After a partial match, resume one byte past the attempted start. */
pascal short FindString(ConstStr255Param pattern, ConstStr255Param text)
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

/* Replace only the first occurrence of a message placeholder. */
pascal Boolean ReplaceString(ConstStr255Param key, Str255 text, ConstStr255Param value)
{
    short position;

    position = FindString(key, text);
    if (position >= 0) {
        EditString(text, position, key[0], value);
        return true;
    }
    return false;
}

pascal void InsertString(ConstStr255Param value, Str255 text, unsigned char position)
{
    EditString(text, position, 0, value);
}

/* Strip spaces at the ends of a Pascal string. Keep spaces between words
   and update the leading length byte. */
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

/* On System 7 or later, follow a Finder alias through the first alias
   resource in its own file. Replace the caller's file specification with
   the target. */
short ResolveFile(FSSpec *spec)
{
    Boolean changed;
    CInfoPBRec entry;
    OSErr error;
    short file;
    AliasHandle alias;

    entry.hFileInfo.ioCompletion = 0;
    entry.hFileInfo.ioNamePtr = spec->name;
    entry.hFileInfo.ioVRefNum = spec->vRefNum;
    entry.hFileInfo.ioDirID = spec->parID;
    entry.hFileInfo.ioFDirIndex = 0;
    error = PBGetCatInfo(&entry, false);
    if (!error && systemInfo.systemVersion >= 0x700 && ((entry.hFileInfo.ioFlFndrInfo.fdFlags & 0x8000) != 0)) {
        file = HOpenResFile(spec->vRefNum, spec->parID, spec->name, fsRdPerm);
        if (file != -1) {
            alias = (AliasHandle)Get1IndResource('alis', 1);
            if (alias)
                error = ResolveAlias(0, alias, spec, &changed);
            else
                error = ResError();
            CloseResFile(file);
        } else
            error = ResError();
    }
    return error;
}

/* A monochrome row stores one bit per pixel. Round its width up to a
   multiple of 16 pixels so every row begins on a word boundary. */
Boolean OpenOffscreenPort(OffscreenPort *surface, Rect *bounds, short flags)
{
    GrafPtr saved;
    GrafPtr port;
    Boolean ready = false;
    short rowBytes;

    GetPort(&saved);
    port = (GrafPtr)AllocatePointer(sizeof(GrafPort), avoidPurge);
    if (port) {
        OpenPort(port);
        port->portRect = *bounds;
        port->portBits.bounds = *bounds;
        RectRgn(port->clipRgn, bounds);
        RectRgn(port->visRgn, bounds);
        rowBytes = ((bounds->right - bounds->left + 15) >> 4) << 1;
        port->portBits.rowBytes = rowBytes;
        surface->pixels = AllocateHandle(rowBytes * (bounds->bottom - bounds->top), flags);
        if (!surface->pixels) {
            SetPort(saved);
            ClosePort(port);
            ClearPointer((Ptr *)&port);
        } else {
            MoveHHi(surface->pixels);
            HLock(surface->pixels);
            port->portBits.baseAddr = *surface->pixels;
            EraseRect(bounds);
            HUnlock(surface->pixels);
            ready = true;
        }
    }
    surface->port = port;
    SetPort(saved);
    return ready;
}

void CloseOffscreenPort(OffscreenPort *surface)
{
    if (surface->port) {
        ClosePort(surface->port);
        ClearHandle(&surface->pixels);
        ClearPointer((Ptr *)&surface->port);
    }
}

/* Item 4 holds the alert icon. Use a monochrome icon on a one-bit
   display or when the color icon is missing. */
short StartupAlert(short number, short iconID, Ptr message)
{
    GDHandle device;
    GrafPtr saved;
    Handle handle;
    Rect bounds;
    short item;
    short kind;
    Boolean color;
    unsigned char depth;
    DialogPtr dialog;

    EndDialogInteraction();
    if (message)
        ParamText((unsigned char *)message, 0, 0, 0);
    GetPort(&saved);
    dialog = OpenStartupDialog(number, 3);
    if (dialog) {
        ShowWindow(dialog);
        GetDItem(dialog, 4, &kind, &handle, &bounds);
        WindowDevice(dialog, &depth, &color, &device);
        if (depth > 1) {
            handle = (Handle)GetCIcon(iconID);
            if (!handle)
                handle = GetIcon(iconID);
        } else
            handle = GetIcon(iconID);
        SetDItem(dialog, 4, kind, handle, &bounds);
        SysBeep(1);
        item = 0;
        do {
            ModalDialog(FilterDialogKeys, &item);
        } while (item < 1);
        DisposDialog(dialog);
    }
    SetPort(saved);
    return item;
}

/* Make the startup dialog the current drawing port. A nonzero frame item
   marks button 1 as the default. */
DialogPtr OpenStartupDialog(short number, short frame)
{
    DialogPtr dialog;

    dialog = GetNewDialog(number, 0, (WindowPtr)-1);
    if (!dialog)
        ReportError(ResError(), reopenModalError);
    SetPort(dialog);
    CenterDialog(dialog);
    SelectWindow(dialog);
    if (frame)
        SetDefaultButton(dialog, 1, frame);
    return dialog;
}

/* A memory query skips all initialization. For a real allocation, move
   the block high in the heap before locking its address. */
Handle AllocateHandle(Size size, short flags)
{
    Handle result = NewGameHandle(size, flags);

    if (flags & queryOnly)
        return result;
    if (result) {
        if (flags & clearAllocation)
            FillHandle(result, 0);
        if (flags & moveAllocation)
            MoveHHi(result);
        if (flags & lockAllocation)
            HLock(result);
        if (flags & purgeableAllocation)
            HPurge(result);
    }
    return result;
}

void ClearHandle(Handle *handle)
{
    DisposeHandle(*handle);
    *handle = 0;
}

/* Fill the complete block through its movable handle. */
void FillHandle(Handle data, unsigned char value)
{
    Size length;

    if (data) {
        length = GetHandleSize(data);
        FillBytes(*data, length, value);
    }
}

/* Pass key presses and repeats to the shortcut handler. Leave drawing
   and other events to the normal dialog loop. */
pascal Boolean FilterDialogKeys(DialogPtr dialog, EventRecord *event, short *item)
{
    Boolean handled = false;

    if (event->what != updateEvt || (DialogPtr)event->message == dialog) {
        if (event->what == keyDown || event->what == autoKey)
            handled = DialogKey(dialog, event, item);
    }
    return handled;
}

/* Use the full window outline, including its frame, to choose the screen
   whose pixel depth applies. */
void WindowDevice(WindowPtr window, unsigned char *depth, Boolean *color, GDHandle *device)
{
    RgnHandle region;
    Rect bounds;

    region = ((WindowPeek)window)->strucRgn;
    bounds = (**region).rgnBBox;
    *device = ScreenForRect(&bounds);
    ScreenDepth(*device, depth, color);
}

void ClearPointer(Ptr *pointer)
{
    DisposePtr(*pointer);
    *pointer = 0;
}

/* A query returns a truth value in place of the storage address. */
Ptr AllocatePointer(Size size, short flags)
{
    long total, contiguous;
    Ptr result = 0;
    contiguous = MaxBlock();
    if (size > contiguous) {
        PurgeSpace(&total, &contiguous);
        if (size > contiguous) {
            if (flags & avoidPurge)
                return 0;
        }
    }
    if (flags & queryOnly)
        return (Ptr)1;
    result = NewPtr(size);
    if (result && (flags & clearAllocation))
        FillBytes(result, size, 0);
    return result;
}

Handle NewGameHandle(Size size, short flags)
{
    OSErr error;
    long total, contiguous;
    Handle result = 0;
    Boolean available;

    if (!guardHeap)
        flags &= ~avoidPurge;
    available = true;
    contiguous = MaxBlock();
    if (size > contiguous) {
        PurgeSpace(&total, &contiguous);
        if (size > contiguous)
            available = false;
    }
    if (flags & queryOnly)
        return (Handle)available;
    if (flags & preferTemp) {
        result = TempNewHandle(size, &error);
        if (result)
            return result;
        if (!available && (flags & avoidPurge))
            return 0;
        return NewHandle(size);
    }
    if (available)
        return NewHandle(size);
    if (flags & allowTemp) {
        result = TempNewHandle(size, &error);
        if (result)
            return result;
    }
    if (!result && (flags & avoidPurge))
        return 0;
    else
        return NewHandle(size);
    /* MPW emits this unreachable fallback immediately before cleanup. */
    return 0;
}

/* Fill a nonnegative byte count at a word-aligned address.
   Main tests both the original pointer and the longword pointer. */
void FillBytes(Ptr bytes, long size, unsigned char value)
{
    unsigned long pattern;
    unsigned long *p;
    long words;
    long tail;

    if (bytes) {
        p = (unsigned long *)bytes;
        pattern = value;
        if (value) {
            pattern <<= 8;
            pattern |= value;
            pattern <<= 8;
            pattern |= value;
            pattern <<= 8;
            pattern |= value;
        }
        if (p) {
            words = size >> 2;
            tail = size & 3;
            if (words) {
                do {
                    *p++ = pattern;
                } while (--words);
            }
            if (tail) {
                Ptr remainder = (Ptr)p;
                do {
                    *remainder++ = value;
                } while (--tail);
            }
        }
    }
}

/* Pick the active screen with the largest area inside the rectangle. */
GDHandle ScreenForRect(const Rect *bounds)
{
    Rect window, overlap, screen;
    GDHandle best = 0, device;
    long largest, area;

    if (hasColorQD) {
        window = *bounds;
        best = GetMaxDevice(&window);
        if (best) {
            screen = (**best).gdRect;
            SectRect(&window, &screen, &overlap);
            largest = RectArea(&overlap);
        } else
            largest = 0;
        for (device = GetDeviceList(); device; device = GetNextDevice(device)) {
            if (TestDeviceAttribute(device, screenDevice) &&
                TestDeviceAttribute(device, screenActive)) {
                screen = (**device).gdRect;
                if (SectRect(&window, &screen, &overlap)) {
                    area = RectArea(&overlap);
                    if (area > largest) {
                        largest = area;
                        best = device;
                    }
                }
            }
        }
    }
    return best;
}

/* Without Color QuickDraw or a screen device, use the one-bit monochrome
   drawing path. */
void ScreenDepth(GDHandle device, unsigned char *depth, Boolean *color)
{
    if (hasColorQD && device) {
        *color = TestDeviceAttribute(device, gdDevType);
        *depth = (**(**device).gdPMap).pixelSize;
    } else {
        *depth = 1;
        *color = false;
    }
}

long RectArea(const Rect *bounds)
{
    return (bounds->right - bounds->left) * (bounds->bottom - bounds->top);
}
