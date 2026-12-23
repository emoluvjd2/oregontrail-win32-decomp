/* Network packet delivery and custom controls. */
#include "main.h"

#pragma segment Main

/* Replace the callback for a known kind without taking another slot. */
void PktAddFilter(unsigned char kind, void (*receive)(Ptr))
{
    short i;

    for (i = 0; i < handlerCount; ++i) {
        if (handlers[i].kind == kind) {
            handlers[i].receive = receive;
            return;
        }
    }
    if (handlerCount >= 12) {
        ReportError(-5000, filterRoutine);
        return;
    }
    handlers[handlerCount].receive = receive;
    handlers[handlerCount].kind = kind;
    ++handlerCount;
}

void ResetHandlers(void)
{
    handlerCount = 0;
}

void SetSessionValue(Ptr value)
{
    sessionValue = value;
}

/* Status zero identifies a free slot. The drain loop waits for the
   entire outbox to be free. */
short CountAvailablePackets(void)
{
    short freeCount;
    short i;
    Packet *packet;

    packet = outbox;
    freeCount = 0;
    for (i = 0; i < packetCount; ++i, packet++)
        if (!packet->status)
            ++freeCount;
    return freeCount;
}

/* Fill the vacant slot with the last active handler. The search order
   can change after a removal. */
void RemoveHandler(unsigned char kind)
{
    short i;

    for (i = 0; i < handlerCount; ++i) {
        if (handlers[i].kind == kind) {
            --handlerCount;
            handlers[i] = handlers[handlerCount];
            break;
        }
    }
}

long SendMessage(unsigned char kind, unsigned char recipient, short route,
                 void *data, short length, Boolean flag)
{
    unsigned char flags = 0;

    if (!flag)
        flags |= 128;
    return QueueMessage(kind, recipient, (Ptr)data, length, flags, route);
}

/* Give queued messages time to drain before removing the timer, closing
   the socket and freeing the buffers. */
void StopPackets(void)
{
    if (outbox)
        DrainMessages();
    if (packetClock) {
        VRemove((QElemPtr)&packetClock->task);
        DisposPtr((Ptr)packetClock);
    }
    if (socketOpen) {
        socketInfo.DDP.socket = 66;
        PCloseSkt(&socketInfo, false);
    }
    if (receiveArea)
        DisposPtr(receiveArea);
    if (sendArea)
        DisposPtr(sendArea);
    if (outbox)
        DisposPtr((Ptr)outbox);
}

/* The successful reservation stays busy until QueueMessage fills it.
   A full queue returns -1, distinct from an unused pointer. */
Packet *ReservePacket(void)
{
    short i;
    Packet *packet;

    packet = outbox;
    for (i = 0; i < packetCount; ++i, packet++) {
        ++packet->busy;
        if (!packet->status && packet->busy == 1)
            return packet;
        --packet->busy;
    }
    outboxFull = 1;
    return (Packet *)-1;
}

/* This version reuses the packet index while looking up a handler.
   After delivery the next packet pointer and index can disagree. */
void DispatchMessages(VBLTask *task)
{
    short i;
    Packet *packet;
    Fragment *message;

    task->vblCount = 10;
    if (deliveryActive != 0) {
        packet = outbox;
        for (i = 0; i < packetCount; ++i, ++packet) {
            switch (packet->status) {
            case 0:
                break;
            case 1:
                message = (Fragment *)&packet->serial;
                for (i = 0; i < handlerCount; ++i) {
                    if (handlers[i].kind == message->kind) {
                        handlers[i].receive((Ptr)message);
                        break;
                    }
                }
                packet->status = 0;
                break;
            }
        }
    }
}

/* Each fragment has a 16-byte header starting at serial. Only the
   payload counts against maxPayload. Return the first serial number. */
long QueueMessage(unsigned char kind, unsigned char recipient, Ptr data,
                  short length, unsigned char flags, short route)
{
    short parts;
    short part;
    short size;
    short i;
    long first;
    Packet *packet;

    parts = (length + maxPayload - 1) / maxPayload;
    part = 1;
    first = 0;
    while (length > 0) {
        packet = ReservePacket();
        if (packet == (Packet *)-1)
            return -1;
        /* Assign a serial to each fragment. The part number starts at one
           and tells the receiver how to reassemble the original message. */
        packet->serial = nextSerial++;
        packet->source = sender;
        packet->sourceRoute = senderRoute;
        packet->fragments = parts;
        packet->part = part++;
        packet->flags = flags;
        packet->kind = kind;
        packet->reserved = 0;
        /* The word at byte 12 is 2 in 1.0 and 4 in 1.2. No reader
           in the game establishes what that word signifies. */
        packet->unknown12 = 4;
        packet->retryAt = TickCount() + retryTicks;
        packet->retryCount = 60;
        packet->recipient = recipient;
        if (localMode && route == 0)
            packet->route = senderRoute;
        else
            packet->route = route;
        /* A broadcast tracks acknowledgments from each player separately. */
        if (recipient == broadcast) {
            packet->recipients = players;
            for (i = 0; i < maxPlayers; ++i)
                packet->acknowledged[i] = 0;
        } else
            packet->recipients = 1;
        if (length <= maxPayload)
            size = length;
        else
            size = maxPayload;
        length -= size;
        packet->length = size + sizeof(Fragment);
        BlockMove(data, packet->payload, size);
        packet->status = 1;
        --packet->busy;
        data += size;
        if (!first)
            first = packet->serial;
    }
    return first;
}

/* Give pending packets up to 300 ticks to leave the queue.
   Clear the callback list before waiting. */
void DrainMessages(void)
{
    unsigned long deadline;

    ResetHandlers();
    deadline = TickCount() + drainTimeoutTicks;
    while (CountAvailablePackets() < packetCount && deadline > TickCount())
        ;
}

void LoadControlImages(void)
{
    if (!controlImages) {
        controlImages = OpenImages(129, 10129, 0, 2, displayDepth > 4 ? 4 : displayDepth);
        KeepImages(controlImages, 0, 2);
    }
}

void ReleaseControlImages(void)
{
    DisposeImages(controlImages);
    controlImages = 0;
}

/* A CNTL procedure ID combines a control definition and a four-bit
   variation. Only CDEF 10, variation zero, uses these icon buttons. */
unsigned long CustomControl(ItemHandle item, ItemEvent *event)
{
    IconInfoHandle info;
    ButtonTemplateHandle control;
    short depth;

    info = (IconInfoHandle)(**item).data;
    switch (event->kind) {
    case openItem:
        if (!info) {
            control = (ButtonTemplateHandle)GetResource('CNTL', event->detail.where.h);
            if (control) {
                if ((**control).procedure != (10 << 4))
                    return 0;
                (**item).handle = CustomControl;
                info = (IconInfoHandle)NewHandleClear(sizeof(IconInfo));
                (**item).data = (Handle)info;
                HLock((Handle)control);
                SetIconText(info, (**control).text);
                (**info).iconID = (**control).iconID;
                LoadButtonIcon(info);
                if (!(**control).visible)
                    ++(**item).suspendCount;
                HUnlock((Handle)control);
            }
        }
        break;
    case clickItem:
        return TrackButtonIcon(item);
    case drawItem:
        depth = event->detail.where.h;
        if (depth) {
            if (depth > 4)
                depth = 4;
            SetImageDepth(controlImages, depth);
            LoadButtonIcon(info);
        }
        DrawIconButton(item, true, true);
        break;
    case closeItem:
        ReleaseIcons(info);
        DisposHandle((Handle)info);
        break;
    default:
        return 0;
    }
    return 1;
}

/* Keep the loaded icon until the resource ID changes. Hidden items can
   wait for the next redraw. */
void SetButtonIcon(ItemHandle item, short index, short iconID, Boolean draw)
{
    IconInfoHandle info;
    Rect bounds;

    if (item) {
        item = FindItem(item, index);
        if (item) {
            info = (IconInfoHandle)(**item).data;
            if (info && (**info).iconID != iconID) {
                ReleaseIcons(info);
                (**info).iconID = iconID;
                LoadButtonIcon(info);
                if (!(**item).suspendCount) {
                    if (draw)
                        DrawIconButton(item, true, false);
                    else {
                        IconBounds(item, &bounds);
                        InvalRect(&bounds);
                    }
                }
            }
        }
    }
}

void IconBounds(ItemHandle item, Rect *bounds)
{
    *bounds = (**item).bounds;
    if (bounds->right - bounds->left > 42)
        bounds->right = bounds->left + 42;
    bounds->top = (bounds->bottom + bounds->top - 46) / 2;
    bounds->bottom = bounds->top + 46;
}

/* Even an empty caption occupies one line. */
short CountLines(const unsigned char *text)
{
    short count = 0;
    short end;

    end = text[0];
    do {
        count++;
        PreviousLine(text, &end);
    } while (end >= 0);
    return count;
}

/* Start with end at the last character. Leave it just before the
   preceding carriage return, or at -1 after reaching the first line. */
short PreviousLine(const unsigned char *text, short *end)
{
    short i;
    short count = 0;

    i = *end;
    text += i;
    while (i && *text-- != 13) {
        count++;
        i--;
    }
    i--;
    *end = i;
    return count;
}

/* The color version is optional. Keep the black and white icon
   resident for as long as the button needs it. */
void LoadButtonIcon(IconInfoHandle info)
{
    if (info) {
        if (displayDepth > 1 && !(**info).color)
            (**info).color = GetCIcon((**info).iconID);
        if (!(**info).color && !(**info).mono) {
            (**info).mono = GetResource('ICON', (**info).iconID);
            HNoPurge((**info).mono);
        }
    }
}

/* Dispose of the color icon directly. Its monochrome counterpart
   belongs to the Resource Manager. */
void ReleaseIcons(IconInfoHandle item)
{
    if (item) {
        if ((**item).color) {
            DisposCIcon((**item).color);
            (**item).color = 0;
        }
        if ((**item).mono) {
            HPurge((**item).mono);
            (**item).mono = 0;
        }
    }
}

/* The handle keeps the twelve-byte icon information, then exactly
   the length byte and characters of the new Pascal caption. */
void SetIconText(IconInfoHandle item, const unsigned char *text)
{
    SetHandleSize((Handle)item, text[0] + 13);
    BlockMove(text, (**item).text, text[0] + 1);
}

/* States 254 and 255 suppress mouse tracking. Restore the raised
   image after the mouse is released inside the control. */
Boolean TrackButtonIcon(ItemHandle item)
{
    Point mouse;
    Rect bounds;
    Boolean down, inside;
    if ((**(IconInfoHandle)(**item).data).state < 254) {
        IconBounds(item, &bounds);
        down = true;
        DrawButtonIcon(item, down);
        while (StillDown()) {
            CheckTimers();
            GetMouse(&mouse);
            inside = PtInRect(mouse, &(**item).bounds);
            if ((inside && !down) || (!inside && down)) {
                DrawButtonIcon(item, inside);
                down = inside;
            }
        }
        if (down)
            DrawButtonIcon(item, !down);
        return down;
    }
    return false;
}

/* The pressed face moves the icon four pixels to the right. States
   254 and 255 draw the raised face without the normal icon. */
void DrawButtonIcon(ItemHandle item, unsigned char state)
{
    BitMap map;
    Rect icon, face;
    IconInfoHandle info;
    Handle mono;
    short frame;

    info = (IconInfoHandle)(**item).data;
    IconBounds(item, &face);
    if (!state || (unsigned long)state >= 254) {
        frame = 0;
        icon.left = face.left + 4;
    } else {
        frame = 1;
        icon.left = face.left + 8;
    }
    DrawImage(controlImages, frame, &face, 0);
    if ((unsigned long)state < 254) {
        icon.top = face.top + 7;
        icon.bottom = icon.top + 32;
        icon.right = icon.left + 32;
        mono = (**info).mono;
        if ((**info).color)
            PlotCIcon(&icon, (**info).color);
        else if (mono) {
            HLock(mono);
            map.baseAddr = *mono;
            map.rowBytes = 4;
            map.bounds.left = map.bounds.top = 0;
            map.bounds.right = map.bounds.bottom = 32;
            CopyBits(&map, &qd.thePort->portBits, &map.bounds, &icon, srcOr, 0);
            HUnlock(mono);
        }
    }
}

/* The caption is drawn bottom up, a line at a time. */
void DrawButtonText(ItemHandle item)
{
    short end, length, lineHeight, y;
    Rect bounds;
    ItemStyle previous;
    FontInfo font;
    IconInfoHandle info;
    unsigned char state;
    unsigned char *text;

    bounds = (**item).bounds;
    info = (IconInfoHandle)(**item).data;
    state = (**info).state;
    HLock((Handle)info);
    text = (**info).text;
    if (text[0]) {
        UseItemStyle(item, &previous);
        bounds.left += 47;
        if (bounds.left < bounds.right) {
            GetFontInfo(&font);
            lineHeight = font.ascent + font.descent + font.leading;
            y = ((bounds.bottom - bounds.top) - CountLines(text) * lineHeight) / 2;
            y = bounds.bottom - y - font.leading - font.descent;
            end = text[0];
            do {
                MoveTo(bounds.left, y);
                length = PreviousLine(text, &end);
                DrawText(text, end + 2, length);
                y -= lineHeight;
            } while (end >= 0);
            if (state == 255) {
                PenPat(&qd.gray);
                PenMode(patBic);
                PaintRect(&bounds);
                PenNormal();
            }
        }
        UseItemStyle(0, &previous);
    }
    HUnlock((Handle)info);
}

/* The face and caption have independent redraw requests, for example
   during a press. */
void DrawIconButton(ItemHandle item, Boolean icon, Boolean text)
{
    IconInfoHandle info;
    Rect bounds;

    bounds = (**item).bounds;
    info = (IconInfoHandle)(**item).data;
    if (icon)
        DrawButtonIcon(item, (**info).state);
    if (text)
        DrawButtonText(item);
}

/* Rest accepts exactly one digit, from one through nine. */
unsigned long RestDialog(ItemHandle item, ItemEvent *event)
{
    Str255 text;
    short days;

    switch (event->kind) {
    case openItem:
        if ((**item).data)
            SetDialogKeys(item, 2, 2, 1, 1, 1, 0, 0);
        return DIALOG_RESOURCE(mapStyle, 5220);
    case clickItem:
        switch (event->detail.where.h) {
        case 1:
            ItemText(item, 4, text);
            if (text[0] == 1 && text[1] >= '1' && text[1] <= '9') {
                days = text[1] - '0';
                RequestRest(2, (unsigned char)days);
            } else
                QueueAction(InvalidRestDays);
            break;
        case 2:
            OpenTrail();
            break;
        }
        return 1;
    }
    return 0;
}

/* After the warning, send the player back to the rest dialog to enter a
   different duration. */
unsigned long InvalidRestDays(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, -1);
            SetItemAlignment(item, 2, 1);
        }
        return DIALOG_RESOURCE(mapStyle, 5221);
    case clickItem:
        RestoreDialogKeys();
        QueueAction(RestDialog);
        break;
    }
    return 1;
}

/* Only confirmation sends a rest request. Both choices return to the
   trail. */
void RequestRest(long action, long days)
{
    switch (action) {
    case 2:
        BroadcastTrailAction(4, days);
        SendRestDays(days);
        break;
    }
    OpenTrail();
}

/* The protocol transmits ten bytes even though this request sets
   only the first three. The original leaves the tail untouched. */
void SendRestDays(unsigned char days)
{
    struct {
        unsigned char kind, slot, days, unused[7];
    } message;

    message.kind = 3;
    message.slot = localSlot;
    message.days = days;
    SendMessage(2, displayGame->host, displayGame->hostRoute, &message, sizeof(message), true);
}
