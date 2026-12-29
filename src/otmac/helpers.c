#include "game.h"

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

void SetSessionValue(long value)
{
    sessionValue = value;
}

/* DrainMessages waits for every outbox slot to return to status zero. A
   message split into several fragments occupies one slot per fragment. */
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

/* Move the last callback into the vacated slot so the dispatch loop can
   scan a contiguous list. */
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

/* Give queued messages time to drain, then stop the retrace task and
   close the AppleTalk socket before freeing the packet buffers. */
void StopPackets(void)
{
    if (outbox)
        DrainMessages();
    if (packetClock) {
        VRemove((QElemPtr)&packetClock->task);
        DisposePtr((Ptr)packetClock);
    }
    if (socketOpen) {
        socketInfo.DDP.socket = 66;
        PCloseSkt(&socketInfo, false);
    }
    if (receiveArea)
        DisposePtr(receiveArea);
    if (sendArea)
        DisposePtr(sendArea);
    if (outbox)
        DisposePtr((Ptr)outbox);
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

/* The retrace task looks at the outbox every ten ticks. The
   callback gets the wire header starting at the serial number.
   The CD reuses i for the handler search. This changes the remaining
   iteration count even though the packet pointer still advances once. */
void DispatchMessages(VBLTask *task)
{
    short i;
    Packet *packet;
    Fragment *message;

    task->vblCount = 10;
    if (deliveryActive) {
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
        packet->unknown170 = 4;
        packet->retryAt = TickCount() + 15;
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
        packet->length = size + 16;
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
    deadline = TickCount() + 300;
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

/* A CNTL resource with procedure 160 supplies the icon and caption for
   this button. Reload its artwork when the display depth changes. */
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
                if ((**control).procedure != 160)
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
        DisposeHandle((Handle)info);
        break;
    default:
        return 0;
    }
    return 1;
}

/* A new icon leaves the caption intact. A visible button can repaint its
   face now or mark just that rectangle for the next update. */
void SetButtonIcon(ItemHandle item, short index, short iconID, Boolean draw)
{
    IconInfoHandle info;
    Rect bounds;

    if (item) {
        item = FindItem(item, index);
        if (item) {
            info = (IconInfoHandle)(**item).data;
            if (info && iconID != (**info).iconID) {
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
short CountLines(ConstStr255Param text)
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
short PreviousLine(ConstStr255Param text, short *end)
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

/* Dispose of the color icon and let the Memory Manager purge the
   monochrome resource when it needs space. */
void ReleaseIcons(IconInfoHandle item)
{
    if (item) {
        if ((**item).color) {
            DisposeCIcon((**item).color);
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
void SetIconText(IconInfoHandle item, ConstStr255Param text)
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

/* Pressing the button shifts the 32-pixel icon four pixels to the right.
   States 254 and 255 show the raised face with no icon. */
void DrawButtonIcon(ItemHandle item, unsigned char state)
{
    BitMap map;
    Rect icon, face;
    IconInfoHandle info;
    Handle mono;
    short frame;

    info = (IconInfoHandle)(**item).data;
    IconBounds(item, &face);
    if (!state || state >= 254) {
        frame = 0;
        icon.left = face.left + 4;
    } else {
        frame = 1;
        icon.left = face.left + 8;
    }
    DrawImage(controlImages, frame, &face, 0);
    if (state < 254) {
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

/* The face and caption can be refreshed separately so changing the icon
   leaves the lettering alone. */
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

/* After the player dismisses the warning, restore the keyboard shortcuts
   and ask for the number of days again. */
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

/* Confirming a rest broadcasts the trail action and sends the host a
   separate request with the player's slot and the number of days. */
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

/* The Sound Manager returns this marker when the queued sample ends. */
pascal void FinishCommand(SndChannelPtr channel, SndCommand command)
{
    if (command.param2 == 'Paul')
        channel->userInfo = 2;
}

/* Format one has a list of six-byte synthesizer records before the
   command count. Main tests only the first command, even if count
   exceeds one. The offset is relative to the resource start. */
long SoundHeaderOffset(Handle sound)
{
    enum { synthesizerBytes = 6 };
    short *p;
    short count;
    long offset = 0;

    if (sound) {
        p = (short *)*sound;
        if (p) {
            if (*p == firstSoundFormat) {
                count = p[1];
                p = (short *)((Ptr)p + 4 + count * synthesizerBytes);
            } else
                p = (short *)((Ptr)p + 4);
            count = *p++;
            while (count > 0) {
                switch ((unsigned short)*p) {
                case dataOffsetFlag | soundCmd:
                case dataOffsetFlag | bufferCmd:
                    offset = ((SndCommand *)p)->param2;
                    count = 0;
                    break;
                default:
                    count--;
                    break;
                }
            }
        }
    }
    return offset;
}

void StopEffect(void)
{
    CloseSoundChannel();
    effectCount = 0;
}

OSErr NextEffectCommand(void)
{
    enum { endOfSequence = 255, sequenceDone = 5000 };
    OSErr error = noErr;
    EffectStep *steps;
    unsigned char pitch;
    Handle sound;
    SndCommand command;

    steps = (EffectStep *)*effectResource;
    pitch = steps[effectIndex].pitch;
    if (steps[effectIndex].pitch == endOfSequence)
        return sequenceDone;
    if (steps[effectIndex].sample != soundResource) {
        UnlockEffectResource();
        soundResource = steps[effectIndex].sample;
        sound = GetResource('snd ', 10000 + soundResource);
        MoveHHi(sound);
        HLock(sound);
        command.cmd = soundCmd;
        command.param1 = 0;
        command.param2 = (long)(*sound + SoundHeaderOffset(sound));
        error = SndDoCommand(soundChannel, &command, false);
        if (error)
            return error;
    }
    command.param1 = steps[effectIndex].duration;
    if (pitch == 0 || !effectsEnabled) {
        /* The quiet and rest commands use only the command and
           duration fields. Leave the unused longword alone. */
        command.cmd = quietCmd;
        error = SndDoCommand(soundChannel, &command, false);
        command.cmd = restCmd;
    } else {
        command.cmd = freqDurationCmd;
        command.param2 = 0xff000000L + pitch;
    }
    if (!error)
        error = SndDoCommand(soundChannel, &command, false);
    /* A failed sample change returns above without consuming the
       record. A failure here still advances it. The completion lets
       ServiceSound submit the next record on a later event. */
    effectIndex++;
    if (!error)
        error = QueueCompletion();
    return error;
}

/* Newer systems can stream the sample from the resource file. Older
   systems use the loaded handle. Both paths share the eight slots. */
void PlayEffect(short id)
{
    if (soundManager3)
        StartEffect(id);
    else if (effectsEnabled && soundChannel && !raftPaused) {
        if (!soundChannel->userInfo)
            PlayResourceEffect(id);
        else if (effectCount < effectLimit) {
            queuedEffects[effectCount] = id;
            queuedKinds[effectCount] = resourceEffect;
            ++effectCount;
        }
    }
}

void StartEffect(short id)
{
    OSErr error;

    /* Like the original, query channel state before checking whether
       effects are enabled. This assumes InitSound obtained a channel. */
    if (!raftPaused && systemInfo.processor != 1 && systemInfo.systemVersion >= 0x700) {
        if (soundChannel->userInfo && !EffectBusy())
            StopEffect();
        if (effectsEnabled && soundChannel) {
            if (!soundChannel->userInfo) {
                error = SndNewChannel(&soundChannel, sampledSynth, initMono, FinishCommand);
                if (!error) {
                    soundChannel->userInfo = 1;
                    error = SndStartFilePlay(soundChannel, 0, id, 102400, soundBuffer, 0, 0, true);
                }
                /* Both success and failure leave this branch. The
                   release tests the result only on the streaming path. */
                if (!error)
                    return;
            } else if (effectCount < effectLimit) {
                queuedEffects[effectCount] = id;
                queuedKinds[effectCount] = fileEffect;
                ++effectCount;
            }
        }
    }
}

/* Queue the 'Paul' marker behind the sound commands so FinishCommand can
   signal when the channel reaches it. */
OSErr QueueCompletion(void)
{
    SndCommand command;
    OSErr error;

    command.cmd = callBackCmd;
    command.param1 = 0;
    command.param2 = 'Paul';
    error = SndDoCommand(soundChannel, &command, false);
    return error;
}

/* The callback sets userInfo to 2. The event loop then advances the
   current sequence or releases the channel and starts the oldest queued
   effect. */
void ServiceSound(void)
{
    short i;

    if (!effectSequence) {
        if (soundChannel && (soundChannel->userInfo == 2 || !soundChannel->userInfo)) {
            if (soundChannel->userInfo == 2)
                CloseSoundChannel();
            if (effectCount) {
                effectKind = queuedKinds[0];
                switch (effectKind) {
                case resourceEffect:
                    PlayEffect(queuedEffects[0]);
                    break;
                case fileEffect:
                    StartEffect(queuedEffects[0]);
                    break;
                }
                effectCount--;
                for (i = 0; i < effectCount; i++) {
                    queuedEffects[i] = queuedEffects[i + 1];
                    queuedKinds[i] = queuedKinds[i + 1];
                }
            }
        }
    } else if (soundChannel && soundChannel->userInfo == 2) {
        soundChannel->userInfo = 1;
        if (NextEffectCommand())
            CloseSoundChannel();
    }
}

/* The completion callback changes userInfo to 2. The normal event
   loop can then release this resource and start the next effect. */
void PlayResourceEffect(short id)
{
    OSErr error;

    effectResource = GetResource('snd ', id);
    if (!effectResource || !soundChannel)
        error = 1;
    else {
        resourceState = HGetState(effectResource);
        error = SndNewChannel(&soundChannel, 0, 0, FinishCommand);
        if (!error) {
            soundChannel->userInfo = 1;
            error = SndPlay(soundChannel, effectResource, true);
        }
        if (!error)
            error = QueueCompletion();
    }
    if (error)
        StopEffect();
}

/* Stop any file playback before silencing the channel. Restore the sound
   handle's saved state and release the lock on the last sample. */
void CloseSoundChannel(void)
{
    SndCommand command;
    OSErr error;

    if (soundChannel && soundChannel->userInfo) {
        if (effectKind == fileEffect)
            SndStopFilePlay(soundChannel, true);
        command.cmd = quietCmd;
        command.param1 = 0;
        command.param2 = 0;
        error = SndDoImmediate(soundChannel, &command);
        error = SndDisposeChannel(soundChannel, true);
        soundChannel->userInfo = 0;
        HSetState(effectResource, resourceState);
    }
    UnlockEffectResource();
    effectSequence = false;
}

/* Sequence samples use sound resource IDs starting at 10000. A sample
   number of -1 means no sample remains locked. */
void UnlockEffectResource(void)
{
    Handle resource;

    if (soundResource != -1) {
        resource = GetResource('snd ', 10000 + soundResource);
        if (resource)
            HUnlock(resource);
        soundResource = -1;
    }
}

/* Service pending effects for up to three seconds before entering
   a modal interaction or proceeding from the startup screen. */
void EndDialogInteraction(void)
{
    unsigned long limit = TickCount() + 180;
    while (soundChannel && soundChannel->userInfo) {
        if (TickCount() < limit)
            ServiceSound();
        else
            StopEffect();
    }
}

/* System 7 reports channel activity through the Sound Manager. Earlier
   systems use a channel flags value of 20 as the busy signal. */
Boolean EffectBusy(void)
{
    SCStatus status;
    Boolean busy = false;

    if (systemInfo.systemVersion >= 0x700) {
        SndChannelStatus(soundChannel, sizeof(status), &status);
        busy = status.scChannelBusy;
    } else
        busy = soundChannel->flags == 20;
    return busy;
}

/* This notice returns to the trail without paying for the toll road. */
unsigned long NoTollMoney(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data)
            SetDialogKeys(item, 1, 1, -1, -1, -1, -1, 1);
        return DIALOG_RESOURCE(centerStyle, 6191);
    case clickItem:
        ClearDialogKeys();
        OpenTrail();
        break;
    }
    return 1;
}

/* A click checks all the wagons before starting travel. A timer
   switches the button to Time Out when the model starts moving. */
unsigned long ContinueAction(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data)
            StartTimer(item, 6);
        return DIALOG_RESOURCE(continueStyle, 5710);
    case clickItem:
        StopEffect();
        if (CheckPartySupplies())
            QueueAction(TravelBlocked);
        else
            ResumeTravel(2, 0);
        break;
    case tickItem:
        if (displayGame->flags & trainMoving)
            QueueAction(TimeOutAction);
        break;
    case closeItem:
        StopTimer(item);
        break;
    }
    return 1;
}

void SendRoute(unsigned char route)
{
    SendModelCommand(5, route, 0, 0);
}

/* A fork or a river needs a decision before travel can resume.
   On ordinary legs the current route stays in effect. */
void ResumeTravel(long action, long detail)
{
#pragma unused(detail)
    switch (action) {
    case 2:
        BroadcastTrailAction(2, 0);
        if (displayGame->milesLeft == 0) {
            if (displayGame->landmark == 6 || displayGame->landmark == 13
                || displayGame->landmark == 15) {
                QueueAction(ChooseRoute);
                break;
            }
            if (displayGame->milesLeft == 0 && (displayGame->landmark == kansasRiver
                || displayGame->landmark == bigBlueRiver || displayGame->landmark == greenRiver
                || displayGame->landmark == snakeRiver)) {
                QueueAction(RiverDialog);
                break;
            }
        }
        SendRoute(displayGame->routeChoice);
        if (displayGame->count != 1)
            OpenTrail();
        break;
    }
}

/* The third button takes a cutoff or sends the wagon downriver
   at The Dalles. The other choice there costs five dollars. */
unsigned long ChooseRoute(ItemHandle item, ItemEvent *event)
{
#pragma unused(item)
    unsigned char route, destination;

    switch (event->kind) {
    case openItem:
        if (displayGame->landmark == 6)
            return DIALOG_RESOURCE(centerStyle, 6270);
        else if (displayGame->landmark == 13)
            return DIALOG_RESOURCE(centerStyle, 6280);
        else
            return DIALOG_RESOURCE(centerStyle, 6281);
    case clickItem:
        route = displayGame->routeChoice;
        destination = displayGame->landmark + 2;
        if (event->detail.where.h == 3) {
            ++destination;
            if (displayGame->landmark == 6)
                route |= 1;
            else if (displayGame->landmark == 13)
                route |= 2;
            else {
                route |= 4;
                SendPartyEvent(broadcast, 0, 10, 0, 0, 0);
                BroadcastTrailAction(66, destination);
                OpenTrail();
                return 1;
            }
        } else if (displayGame->landmark == 15) {
            if (displayGame->records[displayGame->slots[localSlot]].cents < tollCents) {
                QueueAction(NoTollMoney);
                return 1;
            }
            game->records[game->slots[localSlot]].cents -= tollCents;
        }
        SendRoute(route);
        BroadcastTrailAction(66, destination);
        OpenTrail();
        break;
    }
    return 1;
}

/* Report the first wagon that cannot leave. The dialog template
   uses both capitalized and lowercase forms of the same subject. */
unsigned long TravelBlocked(ItemHandle item, ItemEvent *event)
{
    Str255 subject, lower, reason;
    short slot, index, message;
    Record *party;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            for (slot = 0; slot < displayGame->slotCount; ++slot) {
                index = displayGame->slots[slot];
                if (index != 255) {
                    party = &displayGame->records[index];
                    if (party->wagonFlags != 0 || !party->supplies[oxen]) {
                        /* The order here sets the display priority. Missing oxen or
                           a broken wagon take precedence over hunting and shopping. */
                        if (!party->supplies[oxen])
                            message = 1;
                        else if (party->wagonFlags & needOx)
                            message = 1;
                        else if (party->wagonFlags & needWheel)
                            message = 2;
                        else if (party->wagonFlags & needAxle)
                            message = 3;
                        else if (party->wagonFlags & needTongue)
                            message = 4;
                        else if (party->wagonFlags & wagonHunting)
                            message = 5;
                        else if (party->wagonFlags & wagonShopping)
                            message = 6;
                        else
                            message = 7;
                        GetIndString(lower, 1500, 2);
                        CopyString(lower, subject);
                        lower[1] = lower[1] >= 'A' && lower[1] <= 'Z'
                            ? lower[1] + ('a' - 'A') : lower[1];
                        GetIndString(reason, 3020, message);
                        ParamText(subject, lower, reason, 0);
                        break;
                    }
                }
            }
        } else
            SetDialogKeys(item, 1, 1, -1, -1, -1, -1, 1);
        return DIALOG_RESOURCE(centerStyle, 6190);
    case clickItem:
        ClearDialogKeys();
        OpenTrail();
        break;
    }
    return 1;
}

/* The moving wagon has a Time Out button until the model stops. */
unsigned long TimeOutAction(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data)
            StartTimer(item, 6);
        return DIALOG_RESOURCE(continueStyle, 5700);
    case clickItem:
        PauseTravel(2, 0);
        break;
    case tickItem:
        if (!(displayGame->flags & trainMoving))
            QueueAction(ContinueAction);
        break;
    case closeItem:
        StopTimer(item);
        break;
    }
    return 1;
}

/* Time Out asks the host to stop the wagons and sends every player a
   dated notice of the pause. */
void PauseTravel(long action, long detail)
{
#pragma unused(detail)
    switch (action) {
    case 2:
        SendModelCommand(4, 0, 0, 0);
        BroadcastTrailAction(1, 0);
        break;
    }
    if (displayGame->count != 1)
        OpenTrail();
}

unsigned long ShowTrail(ItemHandle item, ItemEvent *event)
{
    if (event->kind == openItem) {
        if ((**item).data)
            SetDPItem(item, 1, TrailAnimation, 0);
        return DIALOG_RESOURCE(trailStyle, 5100);
    }
    return 0;
}

#define TRAIL_WIDTH(s) ((s)->current.destination.right - (s)->current.destination.left)
#define TRAIL_HEIGHT(s) ((s)->current.destination.bottom - (s)->current.destination.top)

/* The frame list contains the backdrop, two scrolling strips, wagon
   frames and one image for each kind of landmark. */
unsigned long TrailAnimation(ItemHandle item, ItemEvent *event)
{
    ItemEvent redraw;
    Rect bounds;
    short x, paused, flagged, y;
    SpriteState *sprite;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            picturesActive = true;
            if (colorDisplay)
                ReadTrailColors();
            StartTimer(item, 0);
            trailFrames = (SpriteFrame *)NewPtr(22 * sizeof(SpriteFrame));
            trailImages = OpenImages(5100, 15100, 0, 22, displayDepth);
            LoadFrames(trailImages, trailFrames, 0, 22, true);
            bounds = (**item).bounds;
            InitAnimator(&trailAnimator, &bounds, 0, displayDepth, displayDevice);
            trailPace = displayGame->pace;

            /* Animate the wagon in place. The two strips below supply the
               illusion of forward motion. */
            sprite = CreateSprite(&trailAnimator, 0, 0, trailFrames, 0, 22, 0);
            SetFrameRange(sprite, 3, 3, 6, AnimateTrailWagon);
            ShiftSprite(sprite, 0, 256 - sprite->current.position.h, 54 - sprite->current.position.v);
            sprite->frameDelay = 3 - trailPace;
            ShowSprite(sprite);

            trailMiles = -1;
            trailFrameCount = trailTicks = 0;
            x = trailSceneFrames[savedGame->landmark + 1] + 7;
            sprite = CreateSprite(&trailAnimator, 0, 0, trailFrames, 0, 22, 0);
            trailLandmark = sprite;
            SetFrameRange(sprite, 8, x, 21, AdvanceLandmark);
            /* Place the right edge of the next landmark three pixels farther
               left for each mile still to travel. */
            x = savedGame->milesLeft * 3 + TRAIL_WIDTH(sprite);
            y = (35 - TRAIL_HEIGHT(sprite)) / 2;
            flagged = CountFlags(displayGame, -1, 0, 2);
            /* The second suppression test is always false here. */
            paused = 0;
            sprite->moveDelay = 1;
            if (savedGame->landmark < 0 || paused || flagged)
                x = 1000;
            ShiftSprite(sprite, 0, 254 - x - sprite->current.position.h,
                        y + 46 - sprite->current.position.v);
            ShowSprite(sprite);

            /* Pace changes how far the ground moves per step and how often
               the sky moves one pixel. */
            sprite = CreateSprite(&trailAnimator, 0, 0, trailFrames, 0, 22, 0);
            SetFrameRange(sprite, 2, 2, 2, ScrollTrailGround);
            x = -TRAIL_WIDTH(sprite) + 326;
            ShiftSprite(sprite, 0, x - sprite->current.position.h, 81 - sprite->current.position.v);
            sprite->moveDelay = 1;
            sprite->dx = trailPace + 1;
            ShowSprite(sprite);

            sprite = CreateSprite(&trailAnimator, 0, 0, trailFrames, 0, 22, 0);
            SetFrameRange(sprite, 1, 1, 1, ScrollTrailSky);
            x = -TRAIL_WIDTH(sprite) + 326;
            sprite->moveDelay = 3 - displayGame->pace;
            sprite->dx = 1;
            ShiftSprite(sprite, 0, x - sprite->current.position.h, 32 - sprite->current.position.v);
            ShowSprite(sprite);

            sprite = CreateSprite(&trailAnimator, 0, 0, trailFrames, 0, 22, 0);
            SetFrameRange(sprite, 0, 0, 0, 0);
            ShiftSprite(sprite, 0, 64 - sprite->current.position.h, 9 - sprite->current.position.v);
            ShowSprite(sprite);
        }
        break;
    case tickItem:
        if (!(**item).suspendCount && UpdateTrailColors())
            ResetSurface(&trailAnimator, displayDepth, displayDevice);
        if (savedGame->flags == (trainActive | trainMoving) && TickCount() >= nextTrailStep) {
            nextTrailStep = TickCount() + 3;
            StepAnimator(&trailAnimator, 0, true, !(**item).suspendCount);
        }
        break;
    case drawItem:
        x = event->detail.where.h;
        if (x) {
            redraw.kind = closeItem;
            TrailAnimation(item, &redraw);
            redraw.kind = openItem;
            TrailAnimation(item, &redraw);
        }
        bounds = (**qd.thePort->visRgn).rgnBBox;
        StepAnimator(&trailAnimator, &bounds, false, true);
        break;
    case closeItem:
        picturesActive = false;
        CloseAnimator(&trailAnimator);
        DisposeImages(trailImages);
        DisposePtr((Ptr)trailFrames);
        StopTimer(item);
        break;
    default:
        return 0;
    }
    return 1;
}

/* Two of the eight palette slots are live colors. QuickDraw uses
   their original indices when applying each change to the device. */
void ReadTrailColors(void)
{
    RGBColor rgb;
    GDHandle previous;
    short i;

    if (qd.thePort == FrontWindow() && !raftPaused) {
        previous = GetGDevice();
        SetGDevice(displayDevice);
        for (i = 0; i < 8; ++i) {
            Index2Color(226 + i, &rgb);
            trailColors[i].value = 226 + i;
            trailColors[i].rgb = rgb;
        }
        SetGDevice(previous);
    }
}

Boolean UpdateTrailColors(void)
{
    short landmark, month;
    short sky, ground, first, last;
    Boolean changed = false;
    GDHandle previous;

    if (qd.thePort != FrontWindow() || raftPaused)
        return changed;
    if (colorDisplay && displayDepth == 8) {
        landmark = savedGame->landmark;
        month = savedGame->month;
        switch (savedGame->weather) {
        case 0:
        case 1:
            sky = 3;
            break;
        case 2:
        case 3:
            sky = 1;
            break;
        case 4:
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
        case 10:
            sky = 2;
        }
        /* Pixels in the scene use palette entry 7 for sky and 3 for
           ground. Change these entries without redrawing the image. */
        if (trailColors[7].rgb != trailColors[7 - sky].rgb) {
            trailColors[7].rgb = trailColors[7 - sky].rgb;
            changed = true;
        }
        if (savedGame->totalSnow)
            ground = 2;
        else {
            ground = 1;
            /* Snow overrides seasonal ground colors. Otherwise each stretch
               has an inclusive month range. The inverted range at landmark 4
               keeps the same ground color all year. */
            if (landmark == 4) {
                first = 99;
                last = -1;
            } else if (landmark < 5) {
                first = 4;
                last = 9;
            } else if (landmark < 13) {
                first = 4;
                last = 5;
            } else if (landmark == 13) {
                first = 4;
                last = 10;
            } else {
                first = 3;
                last = 10;
            }
            if (month >= first && month <= last)
                ground = 3;
        }
        if (trailColors[3].rgb != trailColors[3 - ground].rgb) {
            trailColors[3].rgb = trailColors[3 - ground].rgb;
            changed = true;
        }
        if (changed) {
            previous = GetGDevice();
            SetGDevice(displayDevice);
            SetEntries(-1, 7, trailColors);
            SetGDevice(previous);
        }
    }
    return changed;
}

#define AT_LANDMARK (trailLandmark->current.position.h == 254 - TRAIL_WIDTH(trailLandmark))

/* Both strips wrap at the left edge and stop moving on arrival. */
void ScrollTrailGround(SpriteState *sprite)
{
    if (sprite->current.position.h >= 64)
        ShiftSprite(sprite, 0, -TRAIL_WIDTH(sprite) + 326 - sprite->current.position.h,
                    81 - sprite->current.position.v);
    if (AT_LANDMARK)
        sprite->moveDelay = 0;
    else {
        sprite->dx = displayGame->pace + 1;
        sprite->moveDelay = 1;
    }
}

/* The sky moves one pixel at a time. A faster pace shortens the wait
   between steps until the wagon reaches the landmark. */
void ScrollTrailSky(SpriteState *sprite)
{
    if (sprite->current.position.h >= 64)
        ShiftSprite(sprite, 0, -TRAIL_WIDTH(sprite) + 326 - sprite->current.position.h,
                    32 - sprite->current.position.v);
    if (AT_LANDMARK)
        sprite->moveDelay = 0;
    else
        sprite->moveDelay = 3 - displayGame->pace;
}

void AnimateTrailWagon(SpriteState *sprite)
{
    if (AT_LANDMARK)
        sprite->frameDelay = 0;
    else
        sprite->frameDelay = 3 - displayGame->pace;
}

#undef AT_LANDMARK

/* Estimate ticks per frame from the elapsed time, clipping unusually
   slow frames. The landmark slides toward the wagon as miles fall. */
void AdvanceLandmark(SpriteState *sprite)
{
    long distance, x, frames;
    short y;

    ++trailFrameCount;
    if (!trailTicks) {
        x = trailTicks = 5;
        lastTrailTick = TickCount();
    } else {
        distance = TickCount() - lastTrailTick;
        if (distance > 15)
            distance = 15;
        trailTicks += distance;
        x = trailTicks / trailFrameCount;
        lastTrailTick = TickCount();
    }
    frames = (displayGame->ticksPerDay * 60) / x;
    /* A jump in miles remaining starts a new leg. Place the right
       edge of the new picture three pixels per mile from x = 254. */
    if (savedGame->milesLeft > trailMiles) {
        SetSpriteFrame(sprite, trailSceneFrames[savedGame->landmark + 1] + 7);
        x = 254 - (savedGame->milesLeft * 3 + TRAIL_WIDTH(sprite));
        y = (35 - TRAIL_HEIGHT(sprite)) / 2;
        ShiftSprite(sprite, 0, x - sprite->current.position.h,
                    y + 46 - sprite->current.position.v);
        lastLandmarkX = -999;
    }
    if (savedGame->milesLeft != trailMiles) {
        x = 254 - ((savedGame->milesLeft - savedGame->milesToday / 2) * 3 + TRAIL_WIDTH(sprite));
        distance = x - sprite->current.position.h;
        if (distance <= 0)
            distance = (displayGame->pace * 10 + 20) * 3;
        /* Skip interpolation on large jumps, but still limit the move
           to 70 pixels. */
        if (distance > 175)
            frames = 0;
        if (distance > 70)
            distance = 70;
        trailMiles = savedGame->milesLeft;
        ShiftSprite(sprite, frames, distance, 0);
    }
    MoveSprite(sprite);
    distance = TRAIL_WIDTH(sprite);
    if (sprite->current.position.h < lastLandmarkX) {
        sprite->current.position.h = lastLandmarkX + 5;
        sprite->current.destination.left = lastLandmarkX;
        sprite->current.destination.right = lastLandmarkX + distance;
    }
    if (sprite->current.position.h > 254 - distance) {
        sprite->current.position.h = 254 - distance;
        sprite->current.destination.left = 254 - distance;
        sprite->current.destination.right = sprite->current.destination.left + distance;
    }
    lastLandmarkX = sprite->current.position.h;
}

#undef TRAIL_WIDTH
#undef TRAIL_HEIGHT

#pragma segment About

/* A double-click on the picture switches between credits and system
   information. Item 11 opens the registration dialog. Both items share
   the same click timestamp, even when the user switches targets. */
void AboutDialog(short modifiers)
{
    ControlHandle control;
    GrafPtr saved;
    Handle handle;
    Rect bounds;
    short kind, item;
    Str255 text;
    DialogPtr dialog;
    long lastClick, now, doubleTime;

    showSystemInfo = 0;
    if (modifiers & optionKey)
        alternateCredits = true;
    else
        alternateCredits = false;
    GetPort(&saved);
    dialog = GetNewDialog(2001, 0, (WindowPtr)-1);
    if (dialog) {
        SetPort(dialog);
        CenterDialog(dialog);
        ShowWindow(dialog);
        SelectWindow(dialog);
        SetupDialog(dialog);
        SetAboutRegistration(dialog);
        GetDItem(dialog, 13, &kind, &handle, &creditArea);
        if (PrepareCredits())
            creditSurface.port = 0;
        if (registrationState != 4)
            HideDItem(dialog, 11);
        lastClick = 0;
        doubleTime = GetDblTime();
        StopEffect();
        StartEffect(2000);
        do {
            ModalDialog(FilterAboutDialog, &item);
            GetDItem(dialog, item, &kind, &handle, &bounds);
            /* The CD never reads this copy. This line is a best guess. */
            control = (ControlHandle)handle;
            switch (item) {
            case 1:
                break;
            case 2:
                if (lastClick) {
                    now = TickCount();
                    if (lastClick + doubleTime > now) {
                        showSystemInfo = !showSystemInfo;
                        DrawCreditPanel(dialog);
                        lastClick = 0;
                    } else
                        lastClick = TickCount();
                } else
                    lastClick = TickCount();
                break;
            case 11:
                if (lastClick) {
                    now = TickCount();
                    if (lastClick + doubleTime > now) {
                        if (diskLocked || applicationLocked) {
                            GetIndString(text, 2113, 3);
                            ShowWarning(text);
                        } else
                            UnlockDialog();
                        if (registrationState != 4) {
                            HideDItem(dialog, 11);
                            GetDItem(dialog, 7, &kind, &handle, &bounds);
                            GetIndString(text, 2113, 6);
                            SetIText(handle, text);
                            SetAboutRegistration(dialog);
                        }
                        DrawAboutDialog(dialog);
                        lastClick = 0;
                    } else
                        lastClick = TickCount();
                } else
                    lastClick = TickCount();
                break;
            }
        } while (item != 1);
    }
    if (creditSurface.port)
        CloseOffscreenPort(&creditSurface);
    StopEffect();
    SetPort(saved);
    DisposeDialog(dialog);
}

/* Return and Enter activate OK. During the modal loop scroll up one
   pixel after more than two ticks, filling the exposed row from the
   pre-rendered text. Option selects the alternate effect. */
pascal Boolean FilterAboutDialog(DialogPtr dialog, EventRecord *event, short *item)
{
    ControlHandle button;
    Handle control;
    Rect bounds;
    short kind;
    Boolean handled = false;
    char key;
    long now;
    RgnHandle exposed;

    if (event->what == keyDown) {
        key = event->message & charCodeMask;
        if (key == returnKey || key == enterKey) {
            *item = 1;
            GetDItem(dialog, 1, &kind, &control, &bounds);
            button = (ControlHandle)control;
            HiliteControl(button, inButton);
            handled = true;
        }
    } else if (event->what == updateEvt && dialog == (DialogPtr)event->message) {
        creditSource.top = 0;
        creditSource.bottom = 1;
        BeginUpdate(dialog);
        DrawAboutDialog(dialog);
        EndUpdate(dialog);
        handled = true;
    }

    if (creditSurface.port && !showSystemInfo) {
        now = TickCount();
        if (now - creditTick > 2) {
            if (alternateCredits)
                StartEffect(10000);
            else
                StartEffect(2000);
            exposed = NewRgn();
            ScrollRect(&creditArea, 0, -1, exposed);
            CopyBits(&creditSurface.port->portBits, &dialog->portBits,
                     &creditSource, &creditDestination, srcCopy, 0);
            /* After the last scan line, wrap the source rectangle back
               to the first row of the offscreen credits. */
            if (creditSource.bottom >= creditHeight) {
                creditSource.top = 0;
                creditSource.bottom = 1;
            } else {
                ++creditSource.top;
                ++creditSource.bottom;
            }
            DisposeRgn(exposed);
            creditTick = TickCount();
        }
    }
    return handled;
}

/* Measure TEXT 200 with its optional style runs. Append one panel
   height of blank space so the credits can scroll completely away. */
short PrepareCredits(void)
{
    Rect destination = { 0, 0, 3100, 190 };
    Rect view;
    Handle style;
    GrafPtr saved;
    short error = 0;
    Handle text;
    TEHandle edit;
    long length;

    GetPort(&saved);
    text = GetResource('TEXT', 200);
    if (text) {
        view = destination;
        edit = TEStyleNew(&destination, &view);
        TECalText(edit);
        style = GetResource('styl', 200);
        MoveHHi(text);
        HLock(text);
        length = GetHandleSize(text);
        TESetText(*text, length, edit);
        if (style) {
            SetStyleScrap(0, (**edit).teLength, (StScrpHandle)style, false, edit);
            ReleaseResource(style);
        }
        /* Font and size changes affect wrapping. Measure the height
           again after TextEdit has applied all style runs. */
        TECalText(edit);
        destination.bottom = TEGetHeight((**edit).nLines, 1, edit);
        destination.bottom += creditArea.bottom - creditArea.top;
        creditHeight = destination.bottom;
        HUnlock(text);
        ReleaseResource(text);
    } else
        error = -1;
    if (!error) {
        if (OpenOffscreenPort(&creditSurface, &destination, true)) {
            MoveHHi(creditSurface.pixels);
            HLock(creditSurface.pixels);
            creditSurface.port->portBits.baseAddr = *creditSurface.pixels;
            SetPort(creditSurface.port);
            (**edit).inPort = creditSurface.port;
            TEUpdate(&destination, edit);
        } else
            error = -1;
        TEDispose(edit);
        /* Scroll one scan line at a time from the top of the rendered
           text into the bottom row of the visible panel. */
        SetRect(&creditSource, 0, 0, 190, 1);
        creditDestination = creditArea;
        creditDestination.top = creditDestination.bottom - 1;
    }
    SetPort(saved);
    creditTick = TickCount();
    return error;
}

/* The custom button outline and credits panel need repainting alongside
   the standard dialog items. */
void DrawAboutDialog(DialogPtr dialog)
{
    Rect bounds;
    short kind;
    Handle control;

    GetDItem(dialog, 1, &kind, &control, &bounds);
    FrameButton((ControlHandle)control);
    DrawCreditPanel(dialog);
    DrawDialog(dialog);
}

/* Resize the heading to fit and clip the diagnostic view to item 13. */
void DrawCreditPanel(DialogPtr dialog)
{
    Rect bounds, area;
    short kind;
    Handle handle;
    Str255 text;
    short width;
    RgnHandle saved;

    GetIndString(text, 2113, showSystemInfo + 1);
    GetDItem(dialog, 12, &kind, &handle, &bounds);
    EraseRect(&bounds);
    width = StringWidth(text);
    bounds.right = bounds.left + width + 4;
    SetDItem(dialog, 12, kind, handle, &bounds);
    GetDItem(dialog, 14, &kind, &handle, &bounds);
    PenPat(&qd.gray);
    FrameRect(&bounds);
    PenNormal();
    GetDItem(dialog, 12, &kind, &handle, &bounds);
    SetIText(handle, text);

    if (showSystemInfo) {
        saved = NewRgn();
        GetClip(saved);
        GetDItem(dialog, 13, &kind, &handle, &bounds);
        SetOrigin(-bounds.left, -bounds.top);
        area.top = area.left = 0;
        area.right = bounds.right - bounds.left;
        area.bottom = bounds.bottom - bounds.top;
        ClipRect(&area);
        EraseRect(&area);
        DrawSystemInfo();
        SetOrigin(0, 0);
        SetClip(saved);
        DisposeRgn(saved);
        creditSource.top = 0;
        creditSource.bottom = 1;
    } else
        EraseRect(&creditArea);
}

void DrawKilobytes(long bytes, short x, short y)
{
    Str255 text;

    FormatAmount(bytes / 1024, text);
    MoveTo(x, y);
    DrawString(text);
    DrawChar('K');
}

/* Advance to the next row and right-align the label six pixels before
   the value. The caller uses the new baseline for both columns. */
void DrawSystemLabel(short x, short *y, short index, short height, short gap)
{
    Str255 text;
    short width;

    GetIndString(text, 2112, index);
    *y += height + gap;
    width = StringWidth(text);
    MoveTo(x - width - 6, *y);
    DrawString(text);
}

/* Seven rows share one right-aligned label column. First try the
   system's machine-name list, then the local table and a numeric ID. */
void DrawSystemInfo(void)
{
    long largest;
    Str255 text;
    long total;
    FontInfo font;
    short savedFont, savedSize, savedFace;
    short y, index;
    short type, height, gap, x;

    savedFont = qd.thePort->txFont;
    savedSize = qd.thePort->txSize;
    savedFace = qd.thePort->txFace;
    TextFont(3);
    TextSize(9);
    GetFontInfo(&font);
    height = font.ascent + font.descent;
    x = (creditArea.right - creditArea.left) / 2 - 5;
    gap = (creditArea.bottom - creditArea.top - 7 * height) / 7;
    y = -gap;
    index = 1;

    DrawSystemLabel(x, &y, index++, height, gap);
    /* Try the system's machine names before the application's list.
       If neither knows this model, include its numeric machine type. */
    type = systemInfo.machineType;
    GetIndString(text, -16395, type + 2);
    if (text[0] == 0) {
        GetIndString(text, 2110, type + 1);
        if (text[0] == 0) {
            type = 0;
            GetIndString(text, 2110, 1);
        }
    }
    MoveTo(x, y);
    DrawString(text);
    if (!type) {
        NumToString(systemInfo.machineType, text);
        DrawString(text);
    }

    DrawSystemLabel(x, &y, index++, height, gap);
    type = systemInfo.processor;
    GetIndString(text, 2111, type + 1);
    if (text[0] == 0) {
        type = 0;
        GetIndString(text, 2111, 1);
    }
    MoveTo(x, y);
    DrawString(text);
    if (!type) {
        NumToString(systemInfo.processor, text);
        DrawString(text);
    }

    DrawSystemLabel(x, &y, index++, height, gap);
    MoveTo(x, y);
    /* The high byte holds the major version. The low byte holds
       two decimal digits. Omit the last component when it is zero. */
    DrawChar((systemInfo.systemVersion >> 8) + '0');
    DrawChar('.');
    DrawChar(((systemInfo.systemVersion >> 4) & 15) + '0');
    if ((systemInfo.systemVersion & 15) != 0) {
        DrawChar('.');
        DrawChar((systemInfo.systemVersion & 15) + '0');
    }

    DrawSystemLabel(x, &y, index++, height, gap);
    NumToString(systemInfo.atDrvrVersNum, text);
    MoveTo(x, y);
    DrawString(text);

    DrawSystemLabel(x, &y, index++, height, gap);
    DrawKilobytes(GetApplLimit() - (Ptr)ApplicationZone(), x, y);
    DrawSystemLabel(x, &y, index++, height, gap);
    /* A single allocation needs contiguous space. Report both the
       largest block and the sum of all space available after purging. */
    PurgeSpace(&total, &largest);
    DrawKilobytes(largest, x, y);
    DrawSystemLabel(x, &y, index++, height, gap);
    DrawKilobytes(total, x, y);
    TextFont(savedFont);
    TextSize(savedSize);
    TextFace(savedFace);
}

/* MECC 4 holds four Pascal strings spaced 32 bytes apart. The XOR
   routine reverses itself. Protect the replacement resource before
   flushing the application file. */
void SaveRegistration(Registration **registration)
{
    FInfo info;
    Handle previous;
    short saved;
    OSErr error;

    saved = CurResFile();
    UseResFile(applicationFile);
    previous = GetResource('MECC', 4);
    if (previous) {
        SetResAttrs(previous, ~resProtected & GetResAttrs(previous));
        RmveResource(previous);
        ClearHandle(&previous);
        previous = 0;
    }
    DecodeAboutString((**registration).fields[0]);
    DecodeAboutString((**registration).fields[1]);
    DecodeAboutString((**registration).fields[2]);
    DecodeAboutString((**registration).fields[3]);
    AddResource((Handle)registration, 'MECC', 4, 0);
    error = ResError();
    if (error)
        ReportFileError(error, true);
    SetResAttrs((Handle)registration, resProtected | GetResAttrs((Handle)registration));
    UpdateResFile(applicationFile);
    error = ResError();
    if (error)
        ReportFileError(error, true);
    ReleaseResource((Handle)registration);
    UseResFile(saved);
    if (!error) {
        GetFInfo(applicationName, applicationVolume, &info);
        info.fdFlags |= 0x40;
        SetFInfo(applicationName, applicationVolume, &info);
    }
}

/* Str255 is a Pascal string. Leave the length in byte zero intact. */
void DecodeAboutString(Str255 text)
{
    short length;
    short i;

    if ((length = text[0]) > 0) {
        for (i = 1; i <= length; ++i)
            text[i] ^= 0xeb;
    }
}

/* Init calls this entry through the About jump table. XOR is its own
   inverse, so encoding and decoding use the same operation. */
void EncodeAboutString(Str255 text)
{
    DecodeAboutString(text);
}

pascal void AboutCaption(DialogPtr dialog, short item)
{
    Rect bounds;
    short kind;
    Handle handle;
    GrafPtr saved;
    Str255 text;

    GetPort(&saved);
    SetPort(dialog);
    GetDItem(dialog, item, &kind, &handle, &bounds);
    GetIndString(text, 3000, 10);
    /* Reuse the item kind word for the horizontal text offset. */
    kind = bounds.right - bounds.left;
    kind -= StringWidth(text);
    kind /= 2;
    MoveTo(bounds.left + kind, bounds.top + 12);
    DrawString(text);
    SetPort(saved);
}

/* Both registration call sites survive, but the CD entry returns
   immediately. Its name describes the position in the dialog setup. */
void SetAboutRegistration(DialogPtr dialog)
{
#pragma unused(dialog)
}

/* Select the color picture when available, center the application
   caption and use the first Pascal string from MECC 0 as item 6. */
void SetupDialog(DialogPtr dialog)
{
    Handle control;
    Rect bounds;
    short kind;
    Str255 text;
    PicHandle picture;
    Handle resource;
    OSErr error;

    if (colorDisplay) {
        picture = GetPicture(10256);
        GetDItem(dialog, 2, &kind, &control, &bounds);
        ReleaseResource(control);
        SetDItem(dialog, 2, kind, (Handle)picture, &bounds);
    }
    GetDItem(dialog, 3, &kind, &control, &bounds);
    SetDItem(dialog, 3, kind, (Handle)AboutCaption, &bounds);
    resource = GetResource('MECC', 0);
    if (!resource)
        ReportError(0, setupDialogGetError);
    else {
        CopyString((unsigned char *)&(*resource)[0], text);
        ReleaseResource(resource);
        error = ResError();
        if (error)
            ReportError(error, setupDialogReleaseError);
        GetDItem(dialog, 6, &kind, &control, &bounds);
        SetIText(control, text);
    }
}

#pragma segment Init

/* The startup picture shares the About dialog's caption and artwork. A
   mouse press ends the two-second wait early. */
void ShowSplash(void)
{
    EventRecord event;
    long start, now;

    GetPort(&startupPort);
    if (startupDialog = OpenStartupDialog(2101, false)) {
        ShowWindow(startupDialog);
        SetupDialog(startupDialog);
        SetAboutRegistration(startupDialog);
        DrawDialog(startupDialog);
        start = TickCount();
        do {
            WaitNextEvent(mDownMask, &event, 0, 0);
            now = TickCount();
        } while (now < start + 120 && event.what != mouseDown);
        CloseSplash();
    }
}

/* Switch back to the original graphics port to dispose of the splash
   dialog. Clearing startupPort prevents a second disposal. */
void CloseSplash(void)
{
    GrafPtr saved;

    if (startupPort) {
        GetPort(&saved);
        SetPort(startupPort);
        if (startupDialog)
            DisposDialog(startupDialog);
        SetPort(saved);
        startupPort = 0;
    }
}

void CancelStartup(void)
{
    short item;

    item = StartupAlert(2008, 0, 0);
    ExitToShell();
}

/* Owner and organization are the second and third Pascal strings.
   The first is supplied by the localized string list. */
void PersonalizeDialog(Str255 serial)
{
    DialogPtr dialog;
    GrafPtr saved;
    Rect bounds;
    short kind;
    Handle handle;
    ControlHandle control;
    short item;
    Str255 text;
    Registration **registration;

    GetPort(&saved);
    dialog = GetNewDialog(2006, 0, (WindowPtr)-1);
    if (dialog) {
        SetPort(dialog);
        CenterDialog(dialog);
        ShowWindow(dialog);
        SelectWindow(dialog);
        SetupDialog(dialog);
        do {
            ModalDialog(FilterNameField, &item);
            GetDItem(dialog, item, &kind, &handle, &bounds);
            control = (ControlHandle)handle;
            switch (item) {
            case 1:
                GetDItem(dialog, 10, &kind, &handle, &bounds);
                GetIText(handle, text);
                TrimSpaces(text);
                /* A blank owner keeps the dialog open. The organization
                   in item 11 is optional. */
                if (text[0] > 0) {
                    registration = (Registration **)AllocateHandle(sizeof(Registration), 16);
                    CopyString(text, (**registration).fields[1]);
                    GetIndString(text, 2113, 7);
                    CopyString(text, (**registration).fields[0]);
                    GetDItem(dialog, 11, &kind, &handle, &bounds);
                    GetIText(handle, text);
                    CopyString(text, (**registration).fields[2]);
                    EncodeAboutString(serial);
                    CopyString(serial, (**registration).fields[3]);
                    if (registrationState == 2)
                        (**registration).edition = kEditionTwo;
                    else
                        (**registration).edition = kEditionThree;
                    SaveRegistration(registration);
                } else {
                    GetIndString(text, 2113, 5);
                    ShowWarning(text);
                    SelIText(dialog, 10, 0, 255);
                    item = 0;
                    DrawDialog(dialog);
                }
                break;
            case 7:
                ExitToShell();
                break;
            }
        } while (item != 1);
    }
    SetPort(saved);
    DisposDialog(dialog);
}

/* Personalization dialog 2006. The CD checks a signed character
   against 32 and 255, so high-bit characters fail the lower bound.
   Both the length and the pixel width must fit after selection removal. */
pascal Boolean FilterNameField(DialogPtr dialog, EventRecord *event, short *item)
{
#pragma unused(item)
    signed char c;
    short length;
    short printable;
    TEHandle edit;

    if (event->what == keyDown || event->what == autoKey) {
        c = charCodeMask & event->message;
        if (c == returnKey || c == enterKey) {
            event->message = tabKey;
            return false;
        }
    }
    if (event->what == keyDown || event->what == autoKey) {
        if (c == escapeKey || c == deleteKey) {
            event->message = backspaceKey;
            return false;
        }
        if (c == backspaceKey || c == tabKey || c == leftKey ||
            c == rightKey || c == upKey || c == downKey)
            return false;

        edit = ((DialogPeek)dialog)->textH;
        length = (**edit).teLength - ((**edit).selEnd - (**edit).selStart);
        printable = c >= ' ' && c <= 255;
        if (length < 31 && printable) {
            if (TextFits(c, false, 176, edit)) {
                TEKey(c, edit);
                return true;
            } else {
                SysBeep(1);
                return true;
            }
        }
        SysBeep(1);
        return true;
    }
    if (event->what == updateEvt) {
        BeginUpdate(dialog);
        DrawDialog(dialog);
        EndUpdate(dialog);
    }
    return false;
}

/* The application name low-memory global is a Pascal string. */
#define CurApName ((unsigned char *)0x0910)

void Personalize(void)
{
    Registration **registration;
    Str255 text;
    ParamBlockRec volume;
    ParamBlockRec file;
    Str255 volumeName;
    OSErr error;

    applicationFile = CurResFile();
    UseResFile(applicationFile);
    CopyString(CurApName, applicationName);
    GetVol(volumeName, &applicationVolume);
    volume.volumeParam.ioCompletion = 0;
    volume.volumeParam.ioVolIndex = -1;
    volume.volumeParam.ioNamePtr = volumeName;
    volume.volumeParam.ioVRefNum = applicationVolume;
    error = PBGetVInfo(&volume, false);
    /* Check both the physical and software lock bits. */
    diskLocked = ((volume.volumeParam.ioVAtrb & 0x80)
        + (volume.volumeParam.ioVAtrb & 0x8000)) > 0;
    file.fileParam.ioCompletion = 0;
    file.fileParam.ioVRefNum = applicationVolume;
    file.fileParam.ioFVersNum = 0;
    file.fileParam.ioFDirIndex = 0;
    file.fileParam.ioNamePtr = applicationName;
    error = PBGetFInfo(&file, false);
    applicationLocked = file.fileParam.ioFlAttrib & 1;

    /* Detach before editing. SaveRegistration may replace this resource. */
    registration = (Registration **)GetResource('MECC', 4);
    if (registration) {
        DetachResource((Handle)registration);
        HLock((Handle)registration);
        if ((**registration).edition == kEditionTwo || (**registration).edition == kEditionThree) {
            if ((**registration).edition == kEditionTwo)
                registrationState = 2;
            else
                registrationState = 3;
            if ((**registration).fields[1][0] == 0) {
                if (!diskLocked && !applicationLocked)
                    PersonalizeDialog((**registration).fields[3]);
                else {
                    GetIndString(text, 2113, 3);
                    ShowWarning(text);
                    ExitToShell();
                }
            }
        } else if ((**registration).edition == kEditionOne)
            registrationState = 1;
        else if (!(**registration).edition)
            CancelStartup();
        else
            registrationState = 4;
    } else
        registrationState = 2;
    if (registration)
        ClearHandle((Handle *)&registration);
}

#undef CurApName

/* Keep both eight-character strings local to the dialog validation.
   The comparison below checks the length byte along with the digits. */
static void RegistrationResponse(ConstStr255Param challenge, Str255 text)
{
    Str255 reordered;
    unsigned long original, other;
    short position, pair;

    reordered[0] = 8;
    original = ParseHex(challenge);
    for (position = 1, pair = 0; position <= 8; position += 2, ++pair) {
        reordered[position] = challenge[position + (7 - pair * 3L)];
        reordered[position + 1] = challenge[(position + 1L) / 2];
    }
    other = ParseHex(reordered);
    original ^= other;
    FormatHex(original, text);
}

/* Init reads up to eight uppercase hexadecimal digits in a Pascal string.
   Each digit contributes four bits, starting at the high end. */
unsigned long ParseHex(ConstStr255Param text)
{
    short i;
    unsigned long digit;
    unsigned long result = 0;

    for (i = 1; i <= text[0]; ++i) {
        digit = text[i] >= 'A' && text[i] <= 'F' ? text[i] - 'A' + 10 : text[i] - '0';
        result += digit << ((text[0] - i) * 4);
    }
    return result;
}

/* Always emit eight digits, including any leading zeros. */
void FormatHex(long value, Str255 text)
{
    short i;
    char digits[] = {'0', '1', '2', '3', '4', '5', '6', '7',
                     '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};

    text[0] = 8;
    for (i = text[0]; i >= 1; --i) {
        text[i] = digits[value & 15];
        value >>= 4;
    }
}

/* Both strings must be eight characters long. Comparing from index zero
   checks the Pascal length byte as well as the response. */
Boolean ValidateResponse(ConstStr255Param challenge, ConstStr255Param entered)
{
    Str255 expected;
    short i;

    if (challenge[0] != 8)
        return false;
    RegistrationResponse(challenge, expected);
    for (i = 0; i <= 8; ++i) {
        if (expected[i] != entered[i])
            return false;
    }
    return true;
}

void UnlockDialog(void)
{
    DialogPtr dialog;
    GrafPtr saved;
    Rect bounds;
    short kind;
    Handle handle;
    ControlHandle control;
    short item;
    Str255 text, challenge, entered;
    Registration **registration = 0;

    GetPort(&saved);
    dialog = GetNewDialog(2007, 0, (WindowPtr)-1);
    if (dialog) {
        SetPort(dialog);
        CenterDialog(dialog);
        ShowWindow(dialog);
        SelectWindow(dialog);
        FormatHex(TickCount() ^ 'OTCD', challenge);
        /* Keep the same challenge on screen across retries. Read the
           owner fields only after the dialog accepts the answer. */
        GetDItem(dialog, 9, &kind, &handle, &bounds);
        SetIText(handle, challenge);
        DrawDialog(dialog);
        do {
            ModalDialog(FilterUnlockDialog, &item);
            GetDItem(dialog, item, &kind, &handle, &bounds);
            control = (ControlHandle)handle;
            switch (item) {
            case 1:
                GetDItem(dialog, 10, &kind, &handle, &bounds);
                GetIText(handle, entered);
                if (ValidateResponse(challenge, entered)) {
                    GetDItem(dialog, 7, &kind, &handle, &bounds);
                    GetIText(handle, text);
                    TrimSpaces(text);
                    if (text[0] > 0) {
                        registration = (Registration **)AllocateHandle(sizeof(Registration), 16);
                        CopyString(text, (**registration).fields[1]);
                        GetIndString(text, 2113, 7);
                        CopyString(text, (**registration).fields[0]);
                        GetDItem(dialog, 8, &kind, &handle, &bounds);
                        GetIText(handle, text);
                        CopyString(text, (**registration).fields[2]);
                        (**registration).edition = kEditionTwo;
                        SaveRegistration(registration);
                        registrationState = 2;
                    } else {
                        GetIndString(text, 2113, 5);
                        ShowWarning(text);
                        SelIText(dialog, 7, 0, 255);
                        item = 0;
                    }
                } else {
                    GetIndString(text, 2113, 4);
                    ShowWarning(text);
                    item = 0;
                }
                break;
            }
        } while (item != 1 && item != 2);
    }
    SetPort(saved);
    DisposDialog(dialog);
}

/* Dialog 2007, "Unlock". Return and Enter move to the next field.
   The last field accepts up to ten characters after replacing a selection. */
pascal Boolean FilterUnlockDialog(DialogPtr dialog, EventRecord *event, short *item)
{
#pragma unused(item)
    signed char c;
    short length;
    TEHandle edit;

    if (event->what == keyDown || event->what == autoKey) {
        c = charCodeMask & event->message;
        if (c == returnKey || c == enterKey) {
            event->message = tabKey;
            return false;
        }
    }
    if ((event->what == keyDown || event->what == autoKey)
        && ((DialogPeek)dialog)->editField + 1 == 10) {
        if (c == escapeKey || c == deleteKey) {
            event->message = backspaceKey;
            return false;
        }
        if (c == backspaceKey || c == tabKey || c == leftKey ||
            c == rightKey || c == upKey || c == downKey)
            return false;

        edit = ((DialogPeek)dialog)->textH;
        length = (**edit).teLength - ((**edit).selEnd - (**edit).selStart);
        if (length < 10) {
            c = (c >= 'a' && c <= 'z') ? c - ('a' - 'A') : c;
            TEKey(c, edit);
            return true;
        }
        SysBeep(1);
        return true;
    }
    return false;
}

/* Start with local settings so the configuration can select the network
   role. The demo skips the file identity and version checks. */
void ConfigInit(void)
{
    config = (Configuration *)NewPtr(sizeof(Configuration));
    if (!config)
        ReportError(MemError(), configInitFirst);
    configPacket = NewPtr(578);
    if (!configPacket)
        ReportError(MemError(), configInitSecond);
    serviceName = (EntityName *)NewPtr(sizeof(EntityName));
    if (!serviceName)
        ReportError(MemError(), configInitThird);
    settings.network = 0;
    configMode = 0;
    LoadConfiguration();
    if (!demonstration && !CheckConfiguration()) {
        if (config->version > 1)
            ConfigFailure(11);
        else
            ConfigFailure(12);
    }
    SetConfigMode();
}

/* The configuration must carry the MECC signature and a version no later
   than 1. Compare the whole title, including its Pascal length byte. */
Boolean CheckConfiguration(void)
{
    Str255 text;
    short i;

    if (config->signature == 'MECC' && config->version <= 1) {
        GetIndString(text, 3000, 10);
        for (i = 0; i <= text[0]; i++)
            if (text[i] != config->title[i])
                return false;
        return true;
    }
    return false;
}

/* Resolve Finder documents before loading settings so a configuration
   file chosen at launch can override the default. */
void InitializeApplication(void)
{
    unsigned long now;

    InitializeToolbox();
    MPPOpen();
    InitCursor();
    UnloadScrap();
    MECCStartUp();
    soundBuffer = NewPtr(102400);
    OpenDataFiles();
    CheckColorFiles();
    StartPackets();
    PrepareDisplay();
    Personalize();
    ShowSplash();
    InitMessagePanel();
    AllocateWindow();
    OpenStartupFiles();
    ConfigInit();
    InstallMenus();
    GetDateTime(&now);
    qd.randSeed = now;
    InitSound();
    AllocateModels();
}

/* Prepare the Macintosh managers, discard pending events and reserve
   extra master pointers for movable handles. */
void InitializeToolbox(void)
{
    short i;

    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(0);
    FlushEvents(everyEvent, 0);
    MaxApplZone();
    for (i = 0; i < 25; ++i)
        MoreMasters();
}

/* Menu 1000 is the Apple menu. Add the installed desk accessories to it
   before drawing the menu bar. */
void InstallMenus(void)
{
    Handle bar;

    bar = GetNewMBar(1000);
    if (!bar)
        ReportError(ResError(), newMenuBarError);
    SetMenuBar(bar);
    DisposeHandle(bar);
    AddResMenu(GetMHandle(1000), 'DRVR');
    DrawMenuBar();
}

/* Keep separate copies for the running game, the current display and the
   previous display state used to detect changes. */
void AllocateModels(void)
{
    game = (Model *)NewPtr(sizeof(Model) + 116);
    displayGame = (Model *)NewPtr(sizeof(Model) + 116);
    savedGame = (Model *)NewPtr(sizeof(Model) + 116);
    if (!game || !displayGame || !savedGame)
        ReportError(MemError(), initError);
    lobby.status = 0;
    ModelInit();
    LoadControlImages();
}

/* Use the color or monochrome version of window 1000 and make it the
   drawing destination for the trail display. */
void AllocateWindow(void)
{
    trailPort = (GrafPtr)NewPtr(sizeof(WindowRecord));
    if (!trailPort)
        ReportError(MemError(), allocateWindowError);
    if (hasColorQD)
        trailPort = GetNewCWindow(1000, trailPort, (WindowPtr)-1);
    else
        trailPort = GetNewWindow(1000, trailPort, (WindowPtr)-1);
    if (!trailPort)
        ReportError(ResError(), getWindowError);
    GetPort(&priorTrailPort);
    SetPort(trailPort);
    TextFont(6322);
    TextSize(14);
    TextFace(bold);
    InitializeDisplay(trailPort, colorResources, true);
}

/* Without Apple events, scan the Finder's launch list for the first
   configuration file or saved journey. Keep its directory and name for
   later loading. */
void OpenStartupFiles(void)
{
    long process;
    short count;
    AppFile file;
    short action;
    Str255 message, volumeName;
    short i;
    OSErr error;

    HGetVol(volumeName, &configPath.vRefNum, &configPath.parID);
    GetIndString(configPath.name, 3000, 5);
    if (!appleEventsAvailable) {
        CountAppFiles(&action, &count);
        if (action == appPrint) {
            GetIndString(message, 3000, 8);
            ShowWarning(message);
            ExitToShell();
        }
        openSavedJourney = false;
        for (i = 1; i <= count; i++) {
            GetAppFiles(i, &file);
            ClrAppFiles(i);
            if (file.fType == 'CDCF') {
                error = GetWDInfo(file.vRefNum, &configPath.vRefNum,
                    &configPath.parID, &process);
                BlockMove(file.fName, configPath.name, file.fName[0] + 1);
                break;
            }
            if (file.fType == 'WWDC' || file.fType == 'CDDC') {
                ClrAppFiles(i);
                error = GetWDInfo(file.vRefNum, &journeyFile.vRefNum,
                    &journeyFile.parID, &process);
                BlockMove(file.fName, journeyFile.name, file.fName[0] + 1);
                documentType = file.fType;
                openSavedJourney = true;
                break;
            }
        }
    }
}

/* On a Mac with Color QuickDraw, startup requires at least one OTSG
   resource in the open resource files. */
void CheckColorFiles(void)
{
    Str255 message;
    short count;

    colorResources = false;
    if (systemInfo.hasColorQD) {
        count = CountResources('OTSG');
        if (count)
            colorResources = true;
        else {
            CopyString(dataFilesMissing, message);
            ShowWarning(message);
            ExitToShell();
        }
    }
}

/* Open each readable resource fork in the data directory so the Resource
   Manager can find game assets by type and ID. */
void OpenDataFiles(void)
{
    CInfoPBRec item;
    WDPBRec volume;
    Str31 name;
    FSSpec data;
    short volumeRef, dirID;
    OSErr error;
    long index;

    volume.ioCompletion = 0;
    volume.ioNamePtr = 0;
    PBHGetVol(&volume, false);
    volumeRef = volume.ioWDVRefNum;
    dirID = volume.ioWDDirID;
    GetIndString(data.name, 3000, 33);
    data.parID = dirID;
    data.vRefNum = volumeRef;
    error = ResolveFile(&data);
    volume.ioCompletion = 0;
    volume.ioNamePtr = data.name;
    volume.ioVRefNum = data.vRefNum;
    volume.ioWDProcID = 0;
    volume.ioWDDirID = data.parID;
    error = PBOpenWD(&volume, false);
    if (!error) {
        item.hFileInfo.ioCompletion = 0;
        item.hFileInfo.ioNamePtr = name;
        item.hFileInfo.ioVRefNum = volume.ioVRefNum;
        for (index = 1; !error; ++index) {
            item.hFileInfo.ioDirID = 0;
            item.hFileInfo.ioFDirIndex = index;
            error = PBGetCatInfo(&item, false);
            if (!error && OpenRFPerm(name, volume.ioVRefNum, fsRdPerm) == -1)
                continue;
        }
    }
}

void StartPackets(void)
{
    if (PktInit()) {
        StopPackets();
        ExitToShell();
    }
}

Boolean HasGestalt(void)
{
    if (systemInfo.systemVersion < 0x605)
        return false;
    return TrapAvailable(_Gestalt);
}

/* Bit 11 in a Macintosh trap word selects the Toolbox trap table. */
TrapType TrapTypeFor(short trap)
{
    if (trap & 0x0800)
        return ToolTrap;
    return OSTrap;
}

/* Older Toolbox trap tables wrap after 512 entries. Test for that wrap
   before looking up a trap so an alias cannot pass as an installed
   routine. */
Boolean TrapAvailable(short number)
{
    TrapType type;
    short size;

    type = TrapTypeFor(number);
    if (type == ToolTrap) {
        number &= 0x7ff;
        if (NGetTrapAddress(_InitGraf, type) == NGetTrapAddress(0xaa6e, ToolTrap))
            size = 0x200;
        else
            size = 0x400;
        if (number >= size)
            number = _Unimplemented;
    }
    return NGetTrapAddress(number, type) != NGetTrapAddress(_Unimplemented, ToolTrap);
}

/* SysEnvRec also supplies the data shown in the system information panel. */
void MECCStartUp(void)
{
    enum { minimumHeap = 300L * 1024, reserveSize = 20L * 1024 };
    long contiguous;
    Handle firstResource;
    long available;
    long response;
    Handle secondResource;
    Handle preload;
    Str255 text;
    NumVersion version;
    long result;
    short problem;

    /* Preload the alerts and dialog lists before testing free memory. */
    preload = GetResource('ALRT', 1000);
    preload = GetResource('DITL', 1000);
    preload = GetResource('STR#', 1000);
    preload = GetResource('ALRT', 2003);
    preload = GetResource('DITL', 2003);
    firstResource = GetResource('STR#', 1000);
    secondResource = GetResource('STR#', 1001);
    if (!firstResource || !secondResource)
        ReportError(ResError(), startupFirst);
    HNoPurge(firstResource);
    HNoPurge(secondResource);

    firstResource = GetResource('MECC', 0);
    secondResource = GetResource('MECC', 2);
    if (!firstResource || !secondResource)
        ReportError(ResError(), startupSecond);
    HNoPurge(firstResource);
    HNoPurge(secondResource);

    if ((unsigned long)(ApplicationZone()->bkLim - (Ptr)ApplicationZone()) < minimumHeap)
        ReportError(memFullErr, heapSizeError);
    PurgeSpace(&available, &contiguous);
    if (available < minimumHeap)
        ReportError(memFullErr, memorySizeError);
    /* The grow-zone callback releases this handle when memory is low. */
    memoryReserve = NewHandle(reserveSize);
    if (!memoryReserve)
        ReportError(memFullErr, startupThird);
    SetGrowZone(ReleaseReserve);

    /* SysEnvirons fills the initial record. Where Gestalt is available,
       the game refreshes individual fields and requires System 7. */
    SysEnvirons(1, &systemInfo);
    soundManager3 = false;
    if (!HasGestalt()) {
        if (systemInfo.systemVersion < 0x607) {
            GetIndString(text, 1001, 4);
            ShowWarning(text);
            ExitToShell();
        }
    } else {
        result = Gestalt(gestaltAppleEventsAttr, &response);
        appleEventsAvailable = response & (1 << gestaltAppleEventsPresent);
        result = Gestalt(gestaltMachineType, &response);
        systemInfo.machineType = (short)response - 2;
        result = Gestalt(gestaltProcessorType, &response);
        systemInfo.processor = response;
        result = Gestalt(gestaltSystemVersion, &response);
        systemInfo.systemVersion = response;
        result = Gestalt(gestaltAppleTalkVersion, &response);
        systemInfo.atDrvrVersNum = response;
        result = Gestalt(gestaltQuickdrawVersion, &response);
        systemInfo.hasColorQD = response >= gestalt8BitQD;
        version = SndSoundManagerVersion();
        if (version.majorRev >= 3)
            soundManager3 = true;
        if (systemInfo.systemVersion < 0x700) {
            GetIndString(text, 1001, 4);
            ShowWarning(text);
            ExitToShell();
        }
        result = Gestalt(gestaltPowerMgrAttr, &response);
        if (!result) {
            powerManager = response & (1 << gestaltPMgrExists);
            if (powerManager) {
                cpuIdle = response & (1 << gestaltPMgrCPUIdle);
                serialPower = response & (1 << gestaltPMgrSCC);
            }
        }
    }
    if (systemInfo.machineType < 0) {
        GetIndString(text, 1001, 5);
        ShowWarning(text);
        ExitToShell();
    }
    problem = CheckStartupResources();
    if (problem) {
        ReportStartupError(problem);
        ExitToShell();
    }
}

/* The journal indexes each block of eight entries by byte offset and
   line number. Start with the larger message queue active. */
void InitMessagePanel(void)
{
    enum { primaryBytes = 1024, secondaryBytes = 256, indexBytes = 2116, extraBytes = 16 };

    firstQueue.start = (unsigned char *)NewPtr(primaryBytes + extraBytes);
    if (!firstQueue.start)
        ReportError(1, firstQueueError);
    firstQueue.limit = &firstQueue.start[primaryBytes];
    secondQueue.start = (unsigned char *)NewPtr(secondaryBytes + extraBytes);
    if (!secondQueue.start)
        ReportError(2, secondQueueError);
    secondQueue.limit = &secondQueue.start[secondaryBytes];
    activeJournal = &firstQueue;
    journalData = journalState.firstMessage = (unsigned char *)NewPtr(journalBytes + extraBytes);
    if (!journalState.firstMessage)
        ReportError(3, dataError);
    recordOffsets = journalState.entryOffsets = (short *)NewPtr(indexBytes);
    if (!journalState.entryOffsets)
        ReportError(4, offsetError);
    lineOffsets = journalState.entryLines = (short *)NewPtr(indexBytes);
    if (!journalState.entryLines)
        ReportError(5, lineError);
    visibleEntries = (Message *)NewPtr(cacheEntries * sizeof(Message) + extraBytes);
    if (!visibleEntries)
        ReportError(6, cacheError);
    ClearJournal();
}

/* Set up eight pending event slots and the handlers for game updates,
   commands and events. Save the application's A5 so the retrace task can
   reach its globals. */
void ModelInit(void)
{
    short i;
    OSErr error;

    savedGame->flags = 0;
    displayGame->flags = 0;
    game->flags = 0;
    pendingEvents = (PartyEvent *)NewPtr(sizeof(PartyEvent) * 8);
    if (!pendingEvents)
        ReportError(MemError(), modelInitFourth);
    pendingCount = 0;
    for (i = 0; i < 8; ++i)
        pendingEvents[i].kind = 0;
    incomingGame = (Model *)NewPtr(sizeof(Model));
    if (!incomingGame)
        ReportError(MemError(), modelInitThird);
    PktAddFilter(1, ReceiveModel);
    PktAddFilter(2, ReceiveCommand);
    PktAddFilter(7, ReceiveEvent);
    modelClock = (ModelClock *)NewPtrSys(sizeof(ModelClock));
    if (!modelClock)
        ReportError(MemError(), modelInitFirst);
    modelClock->savedA5 = SetCurrentA5();
    modelClock->task.qType = vType;
    modelClock->task.vblAddr = ModelRetrace;
    modelClock->task.vblCount = 75;
    modelClock->task.vblPhase = 0;
    error = VInstall((QElemPtr)&modelClock->task);
    if (error)
        ReportError(error, modelInitSecond);
}

/* Each of the 16 outbox slots points to its own frame. A separate
   retrace task checks for packets every ten ticks. */
short PktInit(void)
{
    Packet *packet;
    short i;
    OSErr error;

    outbox = (Packet *)NewPtr(sizeof(Packet) * (packetCount + 1));
    if (!outbox)
        ReportError(MemError(), packetInitFirst);
    packet = outbox;
    for (i = 0; i < packetCount; ++i, ++packet) {
        packet->status = 0;
        packet->busy = 0;
        packet->completion = 0;
        packet->socket = 66;
        packet->protocol = 1;
        packet->data = (Ptr)&packet->frame;
    }
    packetClock = (ModelClock *)NewPtrSys(sizeof(ModelClock));
    if (!packetClock)
        ReportError(MemError(), packetInitFourth);
    packetClock->savedA5 = SetCurrentA5();
    packetClock->task.qType = vType;
    packetClock->task.vblAddr = PacketRetrace;
    packetClock->task.vblCount = 10;
    packetClock->task.vblPhase = 0;
    error = VInstall((QElemPtr)&packetClock->task);
    if (error)
        ReportError(error, packetInitFifth);
    sender = '*';
    senderRoute = 1;
    deliveryActive = true;
    return error;
}

void InitSound(void)
{
    soundChannel = (SndChannelPtr)NewPtrClear(sizeof(SndChannel));
    if (soundChannel) {
        soundChannel->userInfo = 0;
        soundChannel->qLength = stdQLength;
    }
    PlayEffect(9007);
}

/* Look up each resource without loading it. Check the sum only for
   resident code. Allow a four-byte difference from MaxSizeRsrc.
   Return the next table entry, including after a failed lookup. */
CodeEntry *CheckCodeResources(CodeEntry *entry, short count, short *error)
{
    short difference;
    short i;
    Handle code;

    if (count != Count1Resources('CODE'))
        *error = 2;
    else {
        for (i = 0; i < count && !*error; i++, entry++) {
            SetResLoad(false);
            code = Get1Resource('CODE', entry->id);
            SetResLoad(true);
            if (!code)
                *error = 1;
            else {
                difference = entry->size - MaxSizeRsrc(code);
                if (difference > 4 || difference < -4)
                    *error = 2;
                else if (*code && CodeChecksum(code) != entry->checksum)
                    *error = 2;
            }
            if (code && !*code)
                ReleaseResource(code);
        }
    }
    return entry;
}

/* The caller reads entry->count and handles CODE resources separately.
   Return the next table entry. The caller stops if the error flag is set. */
ResourceCount *CheckResourceCount(ResourceCount *entry, short expected, short *error)
{
    if (Count1Resources(entry->type) != expected)
        *error = 2;
    return ++entry;
}

/* Read a resident resource as unsigned bytes. The sum wraps at 16 bits. */
unsigned short CodeChecksum(Handle code)
{
    unsigned short sum = 0;
    Size size;
    unsigned char *end;
    unsigned char *p;

    size = GetHandleSize(code);
    end = (unsigned char *)*code + size;
    for (p = (unsigned char *)*code; p < end; ++p)
        sum += *p;
    return sum;
}

/* The Resource Manager's "1" calls search only the current resource file.
   Resource type indices start at one. */
short CountFileResources(void)
{
    ResType type;
    short index;
    short total = 0;

    for (index = Count1Types(); index > 0; index--) {
        Get1IndType(&type, index);
        total += Count1Resources(type);
    }
    return total;
}

/* MECC 3 begins with the total resource count, followed by counts for
   each type and details for each CODE segment. An empty resource skips
   the check. */
short CheckStartupResources(void)
{
    Ptr end;
    Handle list;
    short actual, expected;
    short error = 0;
    ResourceCount *entry;
    ResType type;
    short count;

    list = Get1Resource('MECC', 3);
    if (!list)
        return 1;
    if (!SizeResource(list)) {
        ReleaseResource(list);
        return 0;
    }
    expected = **(short **)list;
    actual = CountFileResources();
    if (actual < expected)
        error = 1;
    else if (actual > expected)
        error = 2;
    MoveHHi(list);
    HLock(list);
    end = *list + GetHandleSize(list);
    entry = (ResourceCount *)(*list + 2);
    while (!error && (Ptr)entry < end) {
        type = entry->type;
        count = entry->count;
        if (type == 'CODE')
            entry = (ResourceCount *)CheckCodeResources((CodeEntry *)&entry[1], count, &error);
        else
            entry = CheckResourceCount(entry, count, &error);
    }
    HUnlock(list);
    return error;
}

/* All resource check failures share a single warning. Restore the arrow
   cursor before displaying it. */
short ReportStartupError(short error)
{
    Str255 text;

    if (error) {
        InitCursor();
        GetIndString(text, 2002, 1);
        ShowWarning(text);
    }
    return error;
}

#pragma segment Main2

/* The two independent nine-color bands change every six and two
   ticks. Only update the hardware when at least one band advances. */
void CyclePictureColors(void)
{
    GDHandle saved;
    short i;
    Boolean changed;
    long now;
    RGBColor first;

    if (qd.thePort == FrontWindow() && !raftPaused && colorDisplay && displayDepth == 8) {
        if (!pictureColors)
            SaveGameColors();
        saved = GetGDevice();
        SetGDevice(displayDevice);
        now = TickCount();
        changed = false;
        if (now >= slowColorTick) {
            first = (**pictureColors).ctTable[0].rgb;
            for (i = 1; i < 9; ++i)
                (**pictureColors).ctTable[i-1].rgb = (**pictureColors).ctTable[i].rgb;
            (**pictureColors).ctTable[8].rgb = first;
            changed = true;
            slowColorTick = TickCount() + 6;
        }
        if (now >= fastColorTick) {
            first = (**pictureColors).ctTable[9].rgb;
            for (i = 10; i < 18; ++i)
                (**pictureColors).ctTable[i-1].rgb = (**pictureColors).ctTable[i].rgb;
            (**pictureColors).ctTable[17].rgb = first;
            changed = true;
            fastColorTick = TickCount() + 2;
        }
        if (changed)
            RestoreEntries(pictureColors, 0, (ReqListRec *)&colorSlots);
        SetGDevice(saved);
    }
}

/* QuickDraw stores the last index in the count word. Skip entry
   209 when collecting the 18 colors to cycle. */
void SaveGameColors(void)
{
    short i, index;
    GDHandle saved;

    /* Never read, so a best guess. The original clears all six bytes. */
    RGBColor black = { 0, 0, 0 };

    colorSlots.count = -1;
    for (i = 0; i < 19; ++i) {
        if (i != 2) {
            if (i < 2)
                index = i;
            else if (i > 2)
                index = i - 1;
            colorSlots.index[index] = i + 207;
            ++colorSlots.count;
        }
    }
    if (qd.thePort == FrontWindow() && !raftPaused) {
        saved = GetGDevice();
        SetGDevice(displayDevice);
        pictureColors = GetCTable(displayDepth + 1000);
        SaveEntries(0, pictureColors, (ReqListRec *)&colorSlots);
        slowColorTick = fastColorTick = TickCount();
        SetGDevice(saved);
    }
}

/* The guide includes 73 topics. Its control reports a direction in
   the high word and an item number in the low word of a click. */
unsigned long TrailDialog(ItemHandle item, ItemEvent *event)
{
    Rect area;
    ItemHandle field;
    short changed;

    switch (event->kind) {
    case openItem:
        pageSound = false;
        if ((**item).data) {
            field = FindItem(item, 2);
            ShowControl((ControlHandle)(**field).data);
            field = FindItem(item, 6);
            ShowControl((ControlHandle)(**field).data);
            SetDPItem(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 6010, 16010, 0, displayDepth, false);
            SetDPItem(item, 3, PatternItem, (unsigned long)&qd.black);
            SetDPItem(item, 4, DrawPageTitle, 0);
            SetDPItem(item, 5, DrawPageText, 0);
            SetDPItem(item, 7, DrawPageNumber, 0);
            /* A negative page number requests that page directly. Otherwise
               choose a starting page from the current journey. */
            if (pageNumber >= 0)
                ChoosePage();
            else
                pageNumber = -pageNumber;
        }
        return DIALOG_RESOURCE(centerStyle, 6020);
    case clickItem:
        switch (event->detail.where.h) {
        case 2:
            changed = 0;
            switch (event->detail.where.v) {
            case 1:
                if (pageNumber < 73) {
                    pageNumber++;
                    changed = 1;
                    pageSound = false;
                    StopEffect();
                }
                break;
            case 2:
                if (pageNumber > 1) {
                    pageNumber--;
                    changed = 1;
                    pageSound = false;
                    StopEffect();
                }
                break;
            }
            /* Only the title, text and page number change on a page turn. */
            if (changed) {
                field = FindItem(item, 4);
                area = (**field).bounds;
                InvalRect(&area);
                field = FindItem(item, 5);
                area = (**field).bounds;
                InvalRect(&area);
                field = FindItem(item, 7);
                area = (**field).bounds;
                InvalRect(&area);
            }
            break;
        case 6:
            pageSound = false;
            StopEffect();
            QueueAction(PageIndex);
            break;
        case 8:
            if (pageSound && EffectBusy()) {
                pageSound = false;
                StopEffect();
            } else {
                StartEffect(pageNumber + 6000);
                pageSound = true;
            }
            break;
        }
        break;
    case closeItem:
        pageSound = false;
        StopEffect();
        break;
    default:
        return 0;
    }
    return 1;
}

/* A negative list result is a single click. A double click accepts
   the new selection and returns to the guide. */
unsigned long PageIndex(ItemHandle item, ItemEvent *event)
{
    Cell cell;
    ItemHandle field;
    ListHandle list;
    short i;
    Str255 text;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDPItem(item, 3, WagonList, 128);
            field = FindItem(item, 3);
            list = (ListHandle)(**field).data;
            LAddRow(73, 0, list);
            cell.v = cell.h = 0;
            for (i = 1; i <= 73; i++) {
                GetIndString(text, 3150, i);
                LSetCell(text + 1, text[0], cell, list);
                cell.v++;
            }
            selectedPage = pageNumber;
            cell.v = pageNumber - 1;
            LSetSelect(true, cell, list);
            LAutoScroll(list);
            SetItemSize(item, 3, 12);
            SetItemFace(item, 3, normal);
            SetItemSize(item, 4, 14);
            SetItemFace(item, 4, normal);
            SetDialogKeys(item, 2, 2, 1, 0, 1, 0, 1);
        }
        return DIALOG_RESOURCE(centerStyle, 6170);
    case keyItem:
        return 0;
    case clickItem:
        switch (event->detail.where.h) {
        case 3:
            if (event->detail.where.v < 0) {
                selectedPage = -event->detail.where.v;
                break;
            }
            selectedPage = event->detail.where.v;
            /* Fall through. */
        case 1:
            pageNumber = selectedPage;
            /* Fall through. */
        case 2:
            pageNumber = -pageNumber;
            ClearDialogKeys();
            QueueAction(TrailDialog);
            break;
        }
        break;
    default:
        return 0;
    }
    return 1;
}

/* Pad single-digit page numbers with two spaces before appending the
   guide's total page count. */
unsigned long DrawPageNumber(ItemHandle item, ItemEvent *event)
{
    short font, face, mode, size;
    Str255 text, number;

    switch (event->kind) {
    case openItem:
        break;
    case drawItem:
        font = qd.thePort->txFont;
        face = qd.thePort->txFace;
        mode = qd.thePort->txMode;
        size = qd.thePort->txSize;
        SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
        TextMode(srcCopy);
        TextFont(6322);
        TextFace(normal);
        TextSize(12);
        MoveTo(0, 12);
        if (pageNumber < 10)
            CopyString(pageNumberSpace, text);
        else
            text[0] = 0;
        NumToString(pageNumber, number);
        AppendString(number, text);
        AppendString(pageTotalSuffix, text);
        DrawString(text);
        SetOrigin(0, 0);
        TextMode(mode);
        TextFont(font);
        TextFace(face);
        TextSize(size);
        break;
    case closeItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* Three consecutive topics share a word-length string resource. */
unsigned long DrawPageText(ItemHandle item, ItemEvent *event)
{
    short font, face, mode, size;
    long group, index;
    Rect bounds;
    Handle text;
    short length;

    switch (event->kind) {
    case openItem:
        break;
    case drawItem:
        font = qd.thePort->txFont;
        face = qd.thePort->txFace;
        mode = qd.thePort->txMode;
        size = qd.thePort->txSize;
        SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
        group = (pageNumber - 1) / 3;
        index = (pageNumber - 1) % 3 + 1;
        GetWordString(3151 + group, index, &text, &length);
        if (text) {
            HLock(text);
            TextMode(srcCopy);
            TextFont(6322);
            TextFace(normal);
            TextSize(12);
            bounds.top = 0;
            bounds.left = 0;
            bounds.bottom = 160;
            bounds.right = 230;
            TextBox(*text, length, &bounds, 0);
            DisposeHandle(text);
            SetOrigin(0, 0);
            TextMode(mode);
            TextFont(font);
            TextFace(face);
            TextSize(size);
        }
        break;
    case closeItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* Use the same numbered string as the guide index. Place the baseline
   one font ascent below the top of the title area. */
unsigned long DrawPageTitle(ItemHandle item, ItemEvent *event)
{
    short font, face, mode, size;
    Str255 title;
    FontInfo info;

    switch (event->kind) {
    case openItem:
        break;
    case drawItem:
        font = qd.thePort->txFont;
        face = qd.thePort->txFace;
        mode = qd.thePort->txMode;
        size = qd.thePort->txSize;
        TextMode(srcCopy);
        TextFont(6322);
        TextFace(bold);
        TextSize(14);
        GetIndString(title, 3150, pageNumber);
        SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
        GetFontInfo(&info);
        MoveTo(0, info.ascent);
        DrawString(title);
        SetOrigin(0, 0);
        TextMode(mode);
        TextFont(font);
        TextFace(face);
        TextSize(size);
        break;
    case closeItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* While a leg is in progress, show the departure landmark. On
   arrival the same route flags select the destination topic. */
void ChoosePage(void)
{
    short landmark, firstFork, secondFork;

    landmark = displayGame->landmark;
    /* The two route bits choose which landmark page to use where
       the trail branches. Page numbers follow the guide's own order. */
    firstFork = displayGame->routeChoice & 1;
    secondFork = displayGame->routeChoice & 2;
    if (displayGame->legLength - displayGame->milesLeft != displayGame->legLength) {
        switch (landmark) {
        case -1: pageNumber = 35; break;
        case 0: pageNumber = 35; break;
        case 1: pageNumber = 40; break;
        case 2: pageNumber = 8; break;
        case 3: pageNumber = 28; break;
        case 4: pageNumber = 14; break;
        case 5: pageNumber = 29; break;
        case 6: pageNumber = 36; break;
        case 7: pageNumber = 64; break;
        case 8:
            if (firstFork)
                pageNumber = 64;
            else
                pageNumber = 26;
            break;
        case 9: pageNumber = 34; break;
        case 10: pageNumber = 63; break;
        case 11: pageNumber = 27; break;
        case 12: pageNumber = 62; break;
        case 13: pageNumber = 25; break;
        case 14: pageNumber = 32; break;
        case 15:
            if (secondFork)
                pageNumber = 32;
            else
                pageNumber = 30;
            break;
        case 16: pageNumber = 18; break;
        default: pageNumber = 1;
        }
    } else {
        /* On arrival use the destination page. The next leg starts at
           this same page, so each fork appears one case earlier here. */
        switch (landmark) {
        case -1: pageNumber = 35; break;
        case 0: pageNumber = 40; break;
        case 1: pageNumber = 8; break;
        case 2: pageNumber = 28; break;
        case 3: pageNumber = 14; break;
        case 4: pageNumber = 29; break;
        case 5: pageNumber = 36; break;
        case 6: pageNumber = 64; break;
        case 7:
            if (firstFork)
                pageNumber = 64;
            else
                pageNumber = 26;
            break;
        case 8: pageNumber = 34; break;
        case 9: pageNumber = 63; break;
        case 10: pageNumber = 27; break;
        case 11: pageNumber = 62; break;
        case 12: pageNumber = 25; break;
        case 13: pageNumber = 32; break;
        case 14:
            if (secondFork)
                pageNumber = 32;
            else
                pageNumber = 30;
            break;
        case 15: pageNumber = 18; break;
        case 16: pageNumber = 72; break;
        default: pageNumber = 1;
        }
    }
}

/* WST# begins with a count followed by word-aligned records.
   Copy the selected entry without its two-byte length prefix. */
void GetWordString(short id, short index, Handle *text, short *length)
{
    short count;
    Handle strings;
    Ptr p;

    *text = 0;
    *length = 0;
    strings = GetResource('WST#', id);
    if (strings) {
        HLock(strings);
        count = **(short **)strings;
        if (!count || index > count || index < 1) {
            HUnlock(strings);
            return;
        }
        p = *strings + 2;
        while (--index) {
            if ((long)p & 1)
                ++p;
            p += *(short *)p + 2;
        }
        if ((long)p & 1)
            ++p;
        *length = *(short *)p;
        p += 2;
        if (PtrToHand(p, text, *length))
            *text = 0;
        HUnlock(strings);
    }
}

/* A negative page suppresses the normal progress-based choice. */
void OpenGuidePage(short page)
{
    pageNumber = -page;
    QueueAction(TrailDialog);
}

unsigned long NoticeAction(ItemHandle item, ItemEvent *event)
{
    Str255 text;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(text, 2050, 1);
            ParamText(text, 0, 0, 0);
        } else
            SetItemAlignment(item, 1, 1);
        return DIALOG_RESOURCE(captionStyle, 5400);
    default:
        return 1;
        /* As in RaftDialog, this break preserves the unreachable return. */
        break;
    }
    return 1;
}

/* A click or the end of the sound returns to the trail. With effects
   off, wait 60 timer ticks and then 540 more. */
unsigned long DeathAction(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        deathNotice = 0;
        if ((**item).data) {
            StartEffect(9001);
            SetDPItem(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 9150, 19150, 0, displayDepth, false);
            deathSilent = !effectsEnabled;
            StartTimer(item, 60);
            deathDelay = 0;
        }
        return DIALOG_RESOURCE(sceneStyle, 5300);
    case tickItem:
        if (!deathSilent) {
            if (!EffectBusy()) {
                StopEffect();
                CloseAction(DeathAction);
                OpenTrail();
            }
        } else if (!deathDelay) {
            deathDelay = 1;
            StopTimer(item);
            StartTimer(item, 540);
        } else {
            CloseAction(DeathAction);
            StopEffect();
            OpenTrail();
        }
        break;
    case clickItem:
        CloseAction(DeathAction);
        OpenTrail();
        break;
    case closeItem:
        StopEffect();
        picturesActive = true;
        deathNotice = 0;
        StopTimer(item);
        break;
    default:
        return 1;
    }
    return 1;
}

/* Replace the queued picture action with the one for this selection. */
void ShowEventPicture(long base, long alternate, const EventChoice *choice)
{
    pictureBase = base;
    alternateBase = alternate;
    pictureSelection = choice->selection;
    secondPicture = choice->second;
    pictureFlag = choice->flag;
    pictureSound = choice->sound;
    alternateSound = choice->alternateSound;
    CloseAction(EventPicture);
    QueueAction(EventPicture);
}

/* Service sound and optional color cycling until the picture times out
   after eight seconds. The corner icon opens the related guide page. */
unsigned long EventPicture(ItemHandle item, ItemEvent *event)
{
    Rect corner;

    switch (event->kind) {
    case openItem:
        picturesActive = true;
        pictureEndTick = TickCount() + 480;
        if ((**item).data) {
            if (alternateSound)
                StartEffect(pictureSound);
            else
                PlayEffect(pictureSound);
            SetDPItem(item, 1, DrawEventPicture, 0);
            SetItemPicture(item, 1, pictureBase + pictureSelection,
                alternateBase + pictureSelection, 0, displayDepth, false);
            StartTimer(item, 4);
            deathDelay = 0;
        }
        return DIALOG_RESOURCE(centerStyle, 6370);
    case tickItem:
        ServiceSound();
        if (!(**item).suspendCount && hasColorQD && pictureFlag)
            CyclePictureColors();
        if (TickCount() >= pictureEndTick) {
            CloseAction(EventPicture);
            OpenTrail();
        }
        break;
    case clickItem:
        GetCornerRect(item, &corner);
        CloseAction(EventPicture);
        if (PtInRect(pictureClick, &corner) && secondPicture)
            OpenGuidePage(secondPicture);
        else
            OpenTrail();
        break;
    case closeItem:
        picturesActive = false;
        StopEffect();
        StopTimer(item);
        break;
    default:
        return 1;
    }
    return 1;
}

/* Main2 uses this 32-pixel square for a point-in-rectangle test. */
void GetCornerRect(ItemHandle item, Rect *rect)
{
    *rect = (**item).bounds;
    rect->top = rect->bottom - 32;
    rect->left = rect->right - 32;
    OffsetRect(rect, 5, -11);
}

/* The corner icon links to a numbered guide page. A click elsewhere
   only closes the picture. */
unsigned long DrawEventPicture(ItemHandle item, ItemEvent *event)
{
    Boolean handled;
    ImageListHandle images;
    ImageList *spec;
    Handle icon;
    Rect corner;
    Point where;

    /* The original initializes this flag but never tests it. */
    handled = false;
    images = (ImageListHandle)(**item).data;
    switch (event->kind) {
    case openItem:
        if (!images) {
            spec = (ImageList *)event->detail.message;
            if (spec) {
                images = OpenImages(spec->monoID, spec->colorID, spec->first, spec->count, spec->depth);
                (**item).data = (Handle)images;
                KeepImages(images, 0, 1);
            }
        }
        break;
    case clickItem:
        if ((**item).kind >= 0) {
            while (StillDown())
                ;
            GetMouse(&where);
            pictureClick = where;
            return PtInRect(where, &(**item).bounds);
        }
        return 0;
    case drawItem:
        if (preferColor && hasColorQD)
            icon = (Handle)GetCIcon(6002);
        else
            icon = GetIcon(6002);
        if (images) {
            if (event->detail.where.h)
                SetImageDepth(images, event->detail.where.h);
            DrawImageAt(images, 0, (**item).bounds.left, (**item).bounds.top, srcCopy);
        }
        GetCornerRect(item, &corner);
        if (secondPicture) {
            if (preferColor && hasColorQD) {
                PlotCIcon(&corner, (CIconHandle)icon);
                DisposeCIcon((CIconHandle)icon);
            } else
                PlotIcon(&corner, icon);
        }
        break;
    case closeItem:
        if (images)
            DisposeImages(images);
        break;
    case suspendEvent:
        if (images)
            PurgeImages(images, 0, 1);
        break;
    case resumeEvent:
        if (images)
            KeepImages(images, 0, 1);
        break;
    default:
        return 0;
    }
    return 1;
}

/* The five MENU resources number their items starting at 1.
   Desk accessories and the system's Edit handler use the Toolbox. */
void ExitGame(void)
{
    ClearTransfer();
    if (sessionState == 0)
        EndSession();
    else if (sessionState == 1) {
        LeaveLobby();
        CloseAction(OccupationHelp);
        CloseAction(StoreHelp);
        EndSession();
    } else if (sessionState == 2)
        ConfirmExit(2, 0);
}

/* Export the journal as a SimpleText document. During travel the
   text is rebuilt from messages only for the duration of the write. */
void ExportTrailLog(void)
{
    Str63 name;
    SFReply reply;
    Point where;
    Rect *bounds;
    Handle handle;
    short error;

    handle = GetResource('DLOG', -3999);
    if (!handle)
        ReportError(ResError(), exportResourceError);
    HLock(handle);
    bounds = (Rect *)*handle;
    CenterDialogBounds(bounds);
    HUnlock(handle);
    where.v = bounds->top;
    where.h = bounds->left;
    InitCursor();
    SFPutFile(where, exportPrompt, logName, 0, &reply);
    if (reply.good) {
        CopyString(reply.fName, name);
        exportVolume = reply.vRefNum;
        FSDelete(name, exportVolume);
        error = Create(name, exportVolume, 'ttxt', 'TEXT');
        if (sessionState == 2 && !error) {
            InitJournal();
            ExportMessages(modelText);
        }
        if (!error)
            error = OpenExport(name, &exportFile);
        else
            return;
        if (!error) {
            handle = (Handle)TEGetText(modelText);
            HLock(handle);
            error = WriteExport(exportFile, *handle, (unsigned short)(**modelText).teLength);
            HUnlock(handle);
        }
        if (sessionState == 2 && !error)
            InitJournal();
        if (exportFile != -1)
            CloseFile(&exportFile);
        if (error)
            FSDelete(name, exportVolume);
    }
}

/* Release any buffers kept while restoring a journey. Clearing each
   pointer lets cancellation and normal completion share this cleanup. */
void ClearTransfer(void)
{
    if (restoreNames) {
        DisposePtr(restoreNames);
        restoreNames = 0;
    }
    if (restoreGame) {
        DisposePtr(restoreGame);
        restoreGame = 0;
    }
    if (restore) {
        DisposePtr((Ptr)restore);
        restore = 0;
    }
    if (restoreData) {
        DisposePtr(restoreData);
        restoreData = 0;
    }
}

void RestoreJourney(void)
{
    Record *party;
    MenuHandle menu;
    short i;

    menu = GetMHandle(1001);
    EnableItem(menu, 6);
    DisableItem(menu, 1);
    PrepareRestore();
    /* LoadJourney returns zero or one. This call tests its low byte. */
    if (!(Boolean)LoadJourney())
        EndSession();
    else {
        game->flags = 0;
        game->host = sender;
        game->hostRoute = senderRoute;
        game->pauseSlot = 255;
        if (game->option581 == 2)
            game->option581 = 1;
        for (i = 0; i < maxPlayers; ++i)
            restore->status[i] = 255;
        for (i = 0; i < game->slotCount; ++i) {
            if (game->slots[i] != 255) {
                localSlot = i;
                restore->status[i] = 0;
                party = &game->records[game->slots[i]];
                party->wagonFlags = 0;
                party->extraFlags = 0;
                party->requestedItem = 255;
            }
        }
        if (documentType == 'CDDC') {
            resumedJournal = 1;
            resumeSingle = 1;
            activityDepth = 0;
            game->records[game->slots[localSlot]].recipient = sender;
            game->records[game->slots[localSlot]].route = senderRoute;
            game->count = 1;
            game->recordCount = 1;
            game->flags = trainActive;
            CopyModel(game, displayGame);
            CopyModel(game, savedGame);
            ResumeJourney();
        } else {
            restore->sender = sender;
            restore->route = senderRoute;
            restore->count = game->count;
            restore->phase = 0;
            CopyString(game->gameName, restore->gameName);
            BlockMove(game->leaderNames, restore->leaders, sizeof(game->leaderNames));
            QueueAction(ChooseRestoredWagon);
        }
    }
}

/* An active journey defers quitting until the player answers the save
   prompt. Return false while that decision is pending. */
Boolean RequestQuit(void)
{
    Boolean quit;

    ClearTransfer();
    if (sessionState == 1) {
        LeaveLobby();
        QuitApplication();
        quit = true;
    } else if (sessionState == 2) {
        ConfirmQuit(2, 0);
        quit = false;
    } else {
        QuitApplication();
        quit = true;
    }
    return quit;
}

void CancelRestore(void)
{
    ClearTransfer();
    EndSession();
}

/* Put the trail view behind the save prompt for ending the current
   journey and keeping the application open. */
void ConfirmExit(long state, long message)
{
#pragma unused(message)
    switch (state) {
    case 2:
        QueueAction(ShowTrail);
        QueueAction(SaveBeforeExit);
        break;
    }
}

/* End a solo journey locally or send event 7 to end the shared session.
   If saving fails, return to the trail. */
unsigned long SaveBeforeExit(ItemHandle item, ItemEvent *event)
{
    Str255 text;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(text, 3000, 2);
            ParamText(text, 0, 0, 0);
            SetDialogKeys(item, 2, 2, 1, 0, 1, 0, 1);
        }
        return DIALOG_RESOURCE(mapStyle, 5230);
    case clickItem:
        if (event->detail.where.h == 3) {
            if (displayGame->count == 1)
                EndSession();
            else
                SendPartyEvent(broadcast, 0, 7, 0, 0, 0);
        } else if (!(displayGame->flags & trainMoving)) {
            if (SaveJourney()) {
                if (displayGame->count == 1)
                    EndSession();
                else
                    SendPartyEvent(broadcast, 0, 7, 0, 0, 0);
            } else
                OpenTrail();
        } else
            QueueAction(SaveAfterTravel);
        break;
    }
    return 1;
}

/* Quit locally for one wagon or send event 8 to quit a shared game.
   Saving first requires the wagons to be stopped. */
unsigned long SaveBeforeQuit(ItemHandle item, ItemEvent *event)
{
    Str255 text;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            SetDialogKeys(item, 2, 2, 1, 0, 1, 0, 1);
            GetIndString(text, 3000, 3);
            ParamText(text, 0, 0, 0);
        }
        return DIALOG_RESOURCE(mapStyle, 5230);
    case clickItem:
        if (event->detail.where.h == 3) {
            if (displayGame->count == 1)
                QuitApplication();
            else
                SendPartyEvent(broadcast, 0, 8, 0, 0, 0);
        } else if (!(displayGame->flags & trainMoving)) {
            if (SaveJourney()) {
                if (displayGame->count == 1)
                    QuitApplication();
                else
                    SendPartyEvent(broadcast, 0, 8, 0, 0, 0);
            } else
                OpenTrail();
        } else
            QueueAction(SaveAfterTravel);
        break;
    }
    return 1;
}

/* Show the trail behind the prompt that asks whether to save before
   closing the application. */
void ConfirmQuit(long state, long message)
{
#pragma unused(message)
    switch (state) {
    case 2:
        QueueAction(ShowTrail);
        QueueAction(SaveBeforeQuit);
        break;
    }
}

/* The wagons must stop before the player can save. Dismissing this
   notice returns to the trail without writing a file. */
unsigned long SaveAfterTravel(ItemHandle item, ItemEvent *event)
{
    Str255 text;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(text, 3024, 2);
            ParamText(text, 0, 0, 0);
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        }
        return DIALOG_RESOURCE(centerStyle, 6320);
    case clickItem:
        CloseAction(SaveAfterTravel);
        OpenTrail();
        return 1;
    }
    return 0;
}

/* Enable saving, journal export and ending the journey. Disable loading
   another journey and release the temporary restore data. */
void ResumeJourney(void)
{
    MenuHandle menu;

    menu = GetMHandle(1001);
    EnableItem(menu, 6);
    EnableItem(menu, 4);
    EnableItem(menu, 2);
    DisableItem(menu, 1);
    OpenTrail();
    sessionState = 2;
    ClearTransfer();
}

void PrepareRestore(void)
{
    if (!restore)
        restore = (RestoredSession *)NewPtrClear(sizeof(RestoredSession));
    InitJournal();
}

/* Keep the previous wagon selected as the available rows change.
   A single available wagon is selected automatically. */
short FillRestoreList(ListHandle list, unsigned char *slots, short *selection)
{
    Cell cell;
    short count, row, i;

    row = -1;
    if (*selection != -1)
        count = slots[*selection];
    else
        count = -1;
    cell.v = cell.h = 0;
    for (i = 0; i < maxPlayers; ++i) {
        if (restore->status[i] == 0) {
            slots[cell.v] = i;
            LAddRow(1, cell.v, list);
            LSetCell(restore->leaders[i] + 1, restore->leaders[i][0], cell, list);
            if (count == i)
                row = cell.v;
            ++cell.v;
        }
    }
    count = cell.v;
    if (count) {
        if (cell.v == 1)
            row = 0;
        if (row != -1) {
            cell.v = row;
            LSetSelect(true, cell, list);
            *selection = row;
        } else
            *selection = -1;
    } else
        *selection = -1;
    return count;
}

/* The selected wagon becomes record zero when continuing alone.
   Keep the original slot so its leader name still matches. */
unsigned long ChooseRestoredWagon(ItemHandle item, ItemEvent *event)
{
    short i;
    ItemHandle field;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDialogKeys(item, 2, 2, 1, 0, 1, 0, 1);
            SetDPItem(item, 3, WagonList, 128);
            field = FindItem(item, 3);
            restoreList = (ListHandle)(**field).data;
            restoreRow = -1;
            restorePhase = restore->phase;
            restoreCount = FillRestoreList(restoreList, restoreSlots, &restoreRow);
            transferStatus = -3;
            StartTimer(item, 15);
        }
        return DIALOG_RESOURCE(fullWindowStyle, 9180);
    case tickItem:
        switch (transferStatus) {
        case -3:
        case -2:
            break;
        case 1:
            localSlot = restoreSlots[restoreRow];
            ResumeJourney();
            break;
        case 2:
            transferStatus = -3;
            break;
        case -1:
        case 3:
            transferStatus = -3;
            break;
        default:
            transferStatus = -3;
        }
        break;
    case clickItem:
        switch (event->detail.where.h) {
        case 3:
            /* A single click only selects a row. A double click also
               continues as though the player had pressed the accept button. */
            if (event->detail.where.v < 0) {
                restoreRow = -event->detail.where.v - 1;
                break;
            }
            restoreRow = event->detail.where.v - 1;
            /* Fall through. */
        case 1:
            if (restoreRow == -1 || restoreRow >= restoreCount)
                CancelRestore();
            else {
                resumedJournal = 1;
                activityDepth = 0;
                localSlot = restoreSlots[restoreRow];
                /* Keep the saved slot number, but move its wagon to record
                   zero and mark every other slot vacant. */
                for (i = 0; i < game->slotCount; ++i) {
                    if (i != localSlot)
                        game->slots[i] = 255;
                }
                if (game->slots[localSlot] != 0) {
                    game->records[0] = game->records[game->slots[localSlot]];
                    game->slots[localSlot] = 0;
                }
                game->records[0].recipient = sender;
                game->records[0].route = senderRoute;
                game->count = 1;
                game->recordCount = 1;
                game->flags = trainActive;
                CopyModel(game, displayGame);
                CopyModel(game, savedGame);
                ResumeJourney();
            }
            break;
        case 2:
            CancelRestore();
            break;
        }
        break;
    case closeItem:
        ClearDialogKeys();
        StopTimer(item);
        break;
    }
    return 1;
}

/* Slide lower entries down, leaving equal scores in their old order. */
short InsertScore(long score, Str255 text)
{
    short rank, i;

    rank = QualifyingRank(score);
    if (rank == -1)
        return -1;
    if (rank < 9)
        for (i = 9; i > rank; i--)
            legends.entries[i] = legends.entries[i - 1];
    legends.entries[rank].points = score;
    CopyString(text, legends.entries[rank].name);
    if (legends.count < legends.capacity)
        legends.count++;
    return rank;
}

void SaveScores(void)
{
    WriteScores(scoreCategory, &legends);
    UnlockScores();
}

void ReadScores(short train)
{
    scoreCategory = train;
    LoadScores(train, &legends);
}

short FindScore(ConstStr255Param name, long score)
{
    short i;

    for (i = 0; i < legends.count; i++)
        if (!CompareNames(name, legends.entries[i].name) && legends.entries[i].points == score)
            return i;
    return -1;
}

/* An unused row in the legends list returns zero points and a Pascal
   string of length zero. */
void GetScore(short index, long *score, Str255 name)
{
    if (index < legends.count) {
        *score = legends.entries[index].points;
        CopyString(legends.entries[index].name, name);
    } else {
        *score = 0;
        name[0] = 0;
    }
}

short ScoreCount(void)
{
    return legends.count;
}

void OpenScoreFile(short train)
{
    LockScores();
    RefreshScores(train, &legends);
}

/* Preserve the original shift bound. Removing a middle entry also
   copies the unused successor into the old final slot. At capacity
   that final read extends past the table in the MPW build. */
void DeleteScore(short rank)
{
    short i;

    if (rank >= 0 && rank <= legends.count - 1) {
        if (rank < legends.count - 1)
            for (i = rank; i < legends.count; i++)
                legends.entries[i] = legends.entries[i + 1];
        legends.count--;
    }
}

void RemoveScore(ConstStr255Param name, long score)
{
    short rank = FindScore(name, score);

    if (rank != -1)
        DeleteScore(rank);
}

/* A score of zero never qualifies. A non-full list can accept a
   positive score even when it falls below every previous entry. */
short QualifyingRank(long score)
{
    short rank;

    if (score < 1)
        return -1;
    for (rank = 0; rank < legends.count; rank++)
        if (score > legends.entries[rank].points)
            return rank;
    if (legends.count < 10)
        return rank;
    return -1;
}

/* The caller tests for zero to identify an exact match. */
short CompareNames(ConstStr255Param left, ConstStr255Param right)
{
    short length = left[0];
    short otherLength = right[0];
    short i;

    if (length != otherLength)
        return -1;

    i = length;
    while (i > 0) {
        if (left[i] != right[i])
            return -1;
        i--;
    }
    return i;
}

void LoadMain2Segment(void)
{
}

/* Buttons one through three correspond to the three model values
   starting at zero. Button four explains the choice. */
unsigned long ChoosePace(ItemHandle item, ItemEvent *event)
{
#pragma unused(item)
    short pace;

    switch (event->kind) {
    case openItem:
        return DIALOG_RESOURCE(centerStyle, 6050);
    case clickItem:
        if (event->detail.where.h == 4)
            QueueAction(PaceHelp);
        else {
            pace = event->detail.where.h - 1;
            if (pace != displayGame->pace)
                ChangePace(2, pace);
            else
                QueueAction(SamePace);
        }
        break;
    }
    return 1;
}

/* Each pace label begins with a capital letter. The notice inserts
   the label in the middle of a sentence. */
unsigned long SamePace(ItemHandle item, ItemEvent *event)
{
    Str255 text;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(text, 3009, displayGame->pace + 1);
            text[1] += 'a' - 'A';
            ParamText(text, 0, 0, 0);
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        }
        return DIALOG_RESOURCE(centerStyle, 6051);
    case clickItem:
        ClearDialogKeys();
        OpenTrail();
        break;
    }
    return 1;
}

/* Dismissing Help returns to the pace choices so the player can still
   decide how fast to travel. */
unsigned long PaceHelp(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if (!(**item).data)
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        (**item).attributes = helpStyle;
        return DIALOG_RESOURCE(centerStyle, 6060);
    case clickItem:
        ClearDialogKeys();
        QueueAction(ChoosePace);
        break;
    }
    return 1;
}

/* Pace applies to the entire wagon train. Send the dated event
   and the model command with the same zero-based choice. */
void ChangePace(long action, long pace)
{
    switch (action) {
    case 2:
        BroadcastTrailAction(5, pace);
        SendModelCommand(2, pace, 0, 0);
        break;
    }
    OpenTrail();
}

/* Compare the wagon before departure with the local copy after
   the last rock. Survivors see the landing dialog first. */
void FinishRafting(void)
{
    Record *party;
    Handle effect;
    short i;

    StopEffect();
    raftDamage.slot = localSlot;
    raftDamage.command = 61;
    party = &displayGame->records[displayGame->slots[localSlot]];
    for (i = 0; i < 5; ++i)
        raftDamage.drowned[i] = false;
    for (i = 0; i < 8; ++i)
        raftDamage.lost[i] = party->supplies[i] - raftParty.supplies[i];
    for (i = 0; i < 5; ++i)
        if (raftDrowned[i])
            raftDamage.drowned[i] = true;
    if (raftParty.living)
        QueueAction(RaftLanding);
    else {
        SendMessage(2, displayGame->host, displayGame->hostRoute,
                    &raftDamage, sizeof(raftDamage), true);
        CloseAction(RaftDialog);
        effect = GetResource('snd ', 9006);
        if (effect)
            HUnlock(effect);
    }
}

/* Each wagon chooses its own rations. A repeated choice only
   opens the notice and leaves the model alone. */
unsigned long ChooseRations(ItemHandle item, ItemEvent *event)
{
#pragma unused(item)
    /* Dialog buttons begin at one. A signed offset converts the
       selection to the model's zero-based ration number. */
    enum { rationButtonOffset = -1 };

    switch (event->kind) {
    case openItem:
        return DIALOG_RESOURCE(centerStyle, 6030);
    case clickItem:
        if (event->detail.where.h == 4)
            QueueAction(RationsHelp);
        else if ((short)(event->detail.where.h + rationButtonOffset)
                 == displayGame->records[displayGame->slots[localSlot]].rations)
            QueueAction(SameRations);
        else {
            ChangeRations((short)(event->detail.where.h + rationButtonOffset));
            OpenTrail();
        }
        break;
    }
    return 1;
}

/* Lowercase every capital so that the two-word label also fits
   naturally into the dialog sentence. */
unsigned long SameRations(ItemHandle item, ItemEvent *event)
{
    Str255 text;
    short i;
    signed char letter;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(text, 3010, displayGame->records[displayGame->slots[localSlot]].rations + 1);
            for (i = text[0]; i > 0; --i) {
                letter = text[i];
                if (letter >= 'A' && letter <= 'Z')
                    text[i] += 'a' - 'A';
            }
            ParamText(text, 0, 0, 0);
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        }
        return DIALOG_RESOURCE(centerStyle, 6031);
    case clickItem:
        ClearDialogKeys();
        OpenTrail();
        break;
    }
    return 1;
}

/* Clear the Help dialog's key bindings before reopening the wagon's
   ration choices. */
unsigned long RationsHelp(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if (!(**item).data)
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        (**item).attributes = helpStyle;
        return DIALOG_RESOURCE(centerStyle, 6040);
    case clickItem:
        ClearDialogKeys();
        QueueAction(ChooseRations);
        break;
    }
    return 1;
}

/* The low five bits identify the wagon. The upper bits carry
   its new ration level in the dated event. */
void ChangeRations(unsigned char rations)
{
    DatedEvent message;

    SendModelCommand(0, rations, 0, 0);
    message.year = displayGame->year;
    message.month = displayGame->month;
    message.day = displayGame->day;
    message.event = 43;
    message.detail = (rations << 5) + localSlot;
    SendMessage(0, broadcast, 0, &message, sizeof(message), true);
}

/* A tipped or swamped wagon gets an itemized loss report. For a
   normal crossing the dialog just shows the outcome string. The
   two timer intervals together span 180 ticks. */
unsigned long EndCrossing(ItemHandle item, ItemEvent *event)
{
    Str255 text;
    short index;

    switch (event->kind) {
    case openItem:
        crossingDamage = crossingResult == tipped || crossingResult == swamped;
        if (!(**item).data) {
            crossingReported = false;
            if (crossingDamage) {
                RiverLosses();
                reportInterval = GameRandom(180);
                reportRemaining = 0;
                (**item).attributes = lossStyle;
            } else {
                reportInterval = 3;
                reportRemaining = 0;
                if (crossingResult == stuckInMud)
                    index = 2;
                else if (crossingResult == wetSupplies)
                    index = 3;
                else
                    index = 1;
                GetIndString(text, 3021, index);
                ParamText(text, 0, 0, 0);
            }
            RefreshLandmark();
        } else {
            if (crossingDamage)
                SetDPItem(item, 3, DrawCrossingLosses, 0);
            StartTimer(item, reportInterval);
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        }
        if (crossingDamage)
            return DIALOG_RESOURCE(centerStyle, 6330);
        return DIALOG_RESOURCE(centerStyle, 6320);
    case clickItem:
        reportRemaining = 0;
        reportInterval = 180;
        /* A click skips the rest of the delay. */
    case tickItem:
        if (reportRemaining)
            OpenTrail();
        else {
            reportRemaining = 180 - reportInterval;
            StopTimer(item);
            StartTimer(item, reportRemaining);
            if (!reportRemaining)
                ++reportRemaining;
        }
        break;
    case closeItem:
        crossingActive = 0;
        StopTimer(item);
        if (!crossingReported) {
            SendCrossingLosses();
            crossingReported = true;
        }
        if (deathNotice) {
            game->flags &= ~trainMoving;
            QueueAction(DeathAction);
            QueueAction(NoticeAction);
        }
        break;
    default:
        return 0;
    }
    return 1;
}

/* Center each new heading and erase both margins so a shorter date or
   weather label leaves no stray letters. */
void DrawStatusHeading(ConstStr255Param text, short baseline, short width)
{
    Rect area;

    area.left = 0;
    area.right = (width - StringWidth(text)) / 2;
    area.bottom = baseline + 2;
    area.top = area.bottom - 12;
    EraseRect(&area);
    MoveTo(area.right, baseline);
    DrawString(text);
    area.left = qd.thePort->pnLoc.h;
    area.right = width;
    EraseRect(&area);
}

/* Clear the old text up to the start of the new right-aligned string. */
void DrawAmount(ConstStr255Param text, short left, short baseline)
{
    Rect area;

    area.left = left;
    area.bottom = baseline + 2;
    area.top = baseline - 10;
    area.right = 116 - StringWidth(text);
    EraseRect(&area);
    MoveTo(area.right, baseline);
    DrawString(text);
}

void DrawStatusLabel(short index, short baseline)
{
    Str255 text;

    GetIndString(text, 3013, index);
    MoveTo(3, baseline);
    DrawString(text);
}

/* Set the text style before the dialog opens. Once its items exist,
   attach the live status panel, pictures and thermometer. */
unsigned long ShowStatus(ItemHandle item, ItemEvent *event)
{
    if (event->kind == openItem) {
        if ((**item).data) {
            SetDPItem(item, 1, MonitorStatus, 0);
            SetDPItem(item, 2, DisplayPicture, 0);
            SetItemPicture(item, 2, 5600, 15600, displayGame->weather, displayDepth, false);
            SetDPItem(item, 3, DisplayPicture, 0);
            SetItemPicture(item, 3, 5600, 15600, 10, displayDepth, false);
            SetDPItem(item, 4, DrawThermometer, 0);
        } else {
            (**item).attributes.face = normal;
            (**item).attributes.size = 12;
        }
        return DIALOG_RESOURCE(statusStyle, 5600);
    }
    return 0;
}

/* The initial paint includes fixed labels. Later updates replace
   the values and alternate the emphasis on low food, poor health
   and heavy wagons. STR# 3012 holds two strings per weather code. */
void DrawStatus(ItemHandle item, Boolean full)
{
    unsigned char pace, slot;
    short i, state;
    unsigned char crossingWagons;
    long amount, weight;
    ItemHandle scene;
    Record *party;
    short *supplies;
    short font, face, mode, size;
    Str255 text, suffix;

    SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
    slot = savedGame->slots[localSlot];
    font = qd.thePort->txFont;
    face = qd.thePort->txFace;
    mode = qd.thePort->txMode;
    size = qd.thePort->txSize;
    TextMode(srcCopy);
    TextFont(6322);
    if (full) {
        TextFace(bold);
        TextSize(14);
        GetIndString(text, 3013, 1);
        DrawStatusHeading(text, 18, 119);
    }
    TextSize(12);
    if (full) {
        GetIndString(text, 3013, 10);
        MoveTo(37, 129);
        DrawString(text);
        GetIndString(text, 3013, 11);
        MoveTo(41, 177);
        DrawString(text);
    }
    TextFace(normal);
    GetIndString(text, 3014, savedGame->month);
    text[++text[0]] = ' ';
    NumToString(savedGame->day, suffix);
    AppendString(suffix, text);
    text[++text[0]] = ',';
    text[++text[0]] = ' ';
    NumToString(savedGame->year, suffix);
    AppendString(suffix, text);
    DrawStatusHeading(text, 34, 119);

    /* A weather change also replaces the scene behind the panel.
       String list 3012 supplies two lines for each weather code. */
    if (savedGame->weather != displayedWeather) {
        scene = FindAction(TrailScene);
        if (scene) {
            refreshingScene = true;
            CloseAction(TrailScene);
            QueueAction(TrailScene);
            refreshingScene = false;
        }
        displayedWeather = savedGame->weather;
    }
    GetIndString(text, 3012, savedGame->weather * 2 + 1);
    DrawStatusHeading(text, 90, 53);
    GetIndString(text, 3012, savedGame->weather * 2 + 2);
    DrawStatusHeading(text, 102, 53);

    if (full) {
        DrawStatusLabel(6, 141);
        DrawStatusLabel(7, 153);
        DrawStatusLabel(3, 189);
        DrawStatusLabel(4, 201);
        DrawStatusLabel(5, 213);
        DrawStatusLabel(2, 225);
        DrawStatusLabel(14, 237);
        DrawStatusLabel(13, 248);
    }
    NumToString(savedGame->milesLeft, text);
    GetIndString(suffix, 3013, 9);
    AppendString(suffix, text);
    DrawAmount(text, 75, 141);
    FormatAmount((unsigned short)savedGame->totalMiles, text);
    AppendString(suffix, text);
    MoveTo(116 - StringWidth(text), 153);
    DrawString(text);
    pace = savedGame->pace + 1;
    GetIndString(text, 3009, pace);
    DrawAmount(text, 60, 189);
    GetIndString(text, 3010, savedGame->records[slot].rations + 1);
    DrawAmount(text, 60, 201);

    /* The food warning uses the combined supply. The health label
       changes every 35 points, with the worst band starting at 105. */
    supplies = savedGame->records[slot].supplies;
    amount = supplies[food] + supplies[freshFood];
    FormatAmount(amount, text);
    GetIndString(suffix, 3013, 8);
    AppendString(suffix, text);
    if (amount <= 100 && statusBlink >= 1)
        TextFace(bold);
    DrawAmount(text, 56, 213);
    TextFace(normal);
    GetIndString(text, 3007, savedGame->records[slot].groupHealth / 35 + 1);
    if (savedGame->records[slot].groupHealth / 35 + 1 >= 4 && statusBlink >= 1)
        TextFace(bold);
    DrawAmount(text, 56, 225);
    TextFace(normal);
    weight = savedGame->records[slot].weight;
    FormatAmount(weight, text);
    GetIndString(suffix, 3013, 8);
    AppendString(suffix, text);
    if (weight >= 2750 && statusBlink >= 1)
        TextFace(bold);
    DrawAmount(text, 56, 237);
    TextFace(normal);

    /* A crossing takes priority over the train's travel flags. */
    crossingWagons = 0;
    for (i = 0; i < savedGame->slotCount; ++i) {
        if (savedGame->slots[i] != 255) {
            party = &savedGame->records[savedGame->slots[i]];
            if (party->extraFlags & 2)
                ++crossingWagons;
        }
    }
    if (crossingWagons)
        state = 11;
    else if (savedGame->flags & trainResting)
        state = 4;
    else if (!(savedGame->flags & trainMoving))
        state = 10;
    else if (savedGame->flags & trainDelayed)
        state = 5;
    else if (savedGame->flags & trainMoving)
        state = 9;
    GetIndString(text, 3009, state);
    if ((state == 8 || state == 4 || state == 5 || state == 13) && statusBlink < 1)
        TextFace(bold);
    DrawAmount(text, 40, 248);
    TextFace(normal);

    /* Alternate the emphasis on successive paints. The travel state
       and the three warnings above use opposite phases. */
    if (statusBlink < 1)
        ++statusBlink;
    else
        statusBlink = 0;
    TextFont(font);
    TextFace(face);
    TextMode(mode);
    TextSize(size);
    SetOrigin(0, 0);
}

/* The serial is a byte although the update counter is a long.
   Once the counter exceeds 255 the equality test always fails. */
unsigned long MonitorStatus(ItemHandle item, ItemEvent *event)
{
    unsigned long handled = 1;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            StartTimer(item, 15);
            if (displayGame->slots[localSlot] != 255)
                CopyModel(displayGame, savedGame);
            SetItemPicture((**item).parent, 2, 5600, 15600,
                           savedGame->weather, displayDepth, true);
        }
        break;
    case tickItem:
        if (statusSerial != modelUpdates) {
            statusSerial = modelUpdates;
            if (displayGame->weather != savedGame->weather) {
                if (displayGame->weather == dustWeather)
                    SetItemPicture((**item).parent, 2, 20300, 20300, 0, displayDepth, true);
                else
                    SetItemPicture((**item).parent, 2, 5600, 15600,
                                   displayGame->weather, displayDepth, true);
            }
            if (displayGame->slots[localSlot] != 255 && displayGame->flags != 0)
                CopyModel(displayGame, savedGame);
            else
                break;
            if (!(**item).suspendCount)
                DrawStatus(item, false);
        }
        break;
    case drawItem:
        DrawStatus(item, true);
        break;
    case closeItem:
        StopTimer(item);
        break;
    default:
        handled = 0;
    }
    return handled;
}

unsigned long DrawThermometer(ItemHandle item, ItemEvent *event)
{
    short step;
    RGBColor background, foreground;
    Rect area;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            displayedTemperature = 0;
            StartTimer(item, 15);
        }
        break;
    case tickItem:
        if (savedGame->temperature == displayedTemperature)
            break;
        displayedTemperature = savedGame->temperature;
        if ((**item).suspendCount)
            break;
        /* Fall through to draw the new level. */
    case drawItem:
        area = (**item).bounds;
        step = (area.bottom - area.top) / 5;
        area.top = area.bottom - displayedTemperature * step;
        if (colorDisplay) {
            GetForeColor(&foreground);
            GetBackColor(&background);
            RGBForeColor(&thermometerColor);
            BackColor(whiteColor);
        }
        PaintRect(&area);
        area.bottom = area.top;
        area.top = (**item).bounds.top;
        EraseRect(&area);
        if (colorDisplay) {
            RGBBackColor(&background);
            RGBForeColor(&foreground);
        }
        break;
    case closeItem:
        StopTimer(item);
        break;
    default:
        return 0;
    }
    return 1;
}

/* Align the occupation label to the left of center and the name of
   the profession to the right. Restore the caller's text settings. */
void DrawOccupation(ItemHandle item)
{
    short font, face, mode, size;
    short y, width, center;
    Str255 text;
    Item *field;

    SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
    field = *item;
    center = (field->bounds.right - field->bounds.left) / 2;
    font = qd.thePort->txFont;
    face = qd.thePort->txFace;
    mode = qd.thePort->txMode;
    size = qd.thePort->txSize;
    TextMode(srcCopy);
    TextFont(6322);
    TextFace(normal);
    TextSize(12);
    GetIndString(text, 3005, 9);
    width = StringWidth(text);
    y = 16;
    MoveTo(center - width, y);
    DrawString(text);
    MoveTo(center + 4, y);
    GetIndString(text, 3005, statusOccupation);
    DrawString(text);
    TextFont(font);
    TextFace(face);
    TextMode(mode);
    TextSize(size);
    SetOrigin(0, 0);
}

/* Follow the selected wagon's slot to its party record. Occupations
   start at zero, while the names in string list 3005 start at one. */
unsigned long ShowOccupation(ItemHandle item, ItemEvent *event)
{
    unsigned char index;
    Record *party;
    unsigned long handled = true;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            index = displayGame->slots[statusSlot];
            party = &displayGame->records[index];
            statusOccupation = party->occupation + 1;
        }
        break;
    case drawItem:
        DrawOccupation(item);
        break;
    default:
        handled = false;
    }
    return handled;
}

/* Address the five Str15 entries at the base of the union. MPW
   scales a short subscript in a word for this view, but uses a
   long offset when subscripting the nested array directly. */
#define statusNames ((Str15 *)&wagonText)

/* Fit long names at a smaller size. A member without a specific
   illness shows the general health rating of the wagon. */
void DrawPartyHealth(ItemHandle item)
{
    short font, face, mode, size;
    short i, width, pointSize;
    unsigned short center;
    Rect area;
    Str255 text;
    short y;
    Item *field;

    SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
    field = *item;
    center = (field->bounds.right - field->bounds.left) / 2;
    font = qd.thePort->txFont;
    face = qd.thePort->txFace;
    mode = qd.thePort->txMode;
    size = qd.thePort->txSize;
    TextMode(srcCopy);
    TextFont(6322);
    TextFace(normal);
    TextSize(12);
    area.left = 0;
    y = 16;
    for (i = 0; i < statusMembers; ++i) {
        CopyString(statusNames[i], text);
        width = StringWidth(text);
        /* Reserve ten pixels for the separator. A reduced name is
           drawn immediately so the separator can stay at normal size. */
        if (width > center - 10) {
            pointSize = 11;
            do {
                TextSize(pointSize--);
                width = StringWidth(text);
            } while (width > center - 10);
            MoveTo(0, y);
            DrawString(text);
            text[0] = 0;
            TextSize(12);
        }
        AppendString(nameDash, text);
        area.right = center - StringWidth(text);
        area.bottom = y + 2;
        area.top = area.bottom - 14;
        MoveTo(area.right, y);
        DrawString(text);
        if (memberConditions[i] != healthyMember)
            GetIndString(text, 3008, memberConditions[i] + 1);
        else
            GetIndString(text, 3007, statusHealth / 35 + 1);
        /* Erase the tail of the old condition when the new label is shorter. */
        area.left = center + StringWidth(text);
        area.right = (**item).bounds.right - (**item).bounds.left;
        EraseRect(&area);
        MoveTo(center, y);
        DrawString(text);
        y += 14;
    }
    TextFont(font);
    TextFace(face);
    TextMode(mode);
    TextSize(size);
    SetOrigin(0, 0);
}

/* Keep the names loaded at opening and redraw when a condition
   or the wagon's general health changes. */
unsigned long ShowPartyHealth(ItemHandle item, ItemEvent *event)
{
    short i;
    unsigned char index;
    Record *party;
    long previous;
    Boolean changed;
    unsigned long handled = true;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            StartTimer(item, 60);
            index = displayGame->slots[statusSlot];
            party = &displayGame->records[index];
            statusHealth = party->groupHealth;
            statusMembers = party->members;
            /* The leader occupies row zero, but only the companions have
               names in the wagon record. Their array starts at zero. */
            CopyString(displayGame->leaderNames[statusSlot], statusNames[0]);
            for (i = 0; i < statusMembers; ++i) {
                memberConditions[i] = party->healthCondition[i];
                if (i > 0)
                    CopyString(party->names[i - 1], statusNames[i]);
            }
        }
        break;
    case tickItem:
        changed = false;
        index = displayGame->slots[statusSlot];
        party = &displayGame->records[index];
        previous = statusHealth;
        statusHealth = party->groupHealth;
        if (statusHealth != previous)
            changed = true;
        for (i = 0; i < statusMembers; ++i) {
            previous = memberConditions[i];
            memberConditions[i] = party->healthCondition[i];
            if (memberConditions[i] != previous)
                changed = true;
        }
        /* Keep the cached conditions current even while a covering
           panel prevents drawing. */
        if (changed && !(**item).suspendCount)
            DrawPartyHealth(item);
        break;
    case drawItem:
        DrawPartyHealth(item);
        break;
    case closeItem:
        StopTimer(item);
        break;
    default:
        handled = false;
    }
    return handled;
}

#undef statusNames

/* Install the three readouts and invalidate the cached money and
   health when the model resumes with a pending refresh. */
unsigned long WagonStatus(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            statusSlot = localSlot;
            StartTimer(item, 60);
            SetDPItem(item, 3, ShowOccupation, 0);
            SetDPItem(item, 1, ShowSupplies, 0);
            SetDPItem(item, 2, ShowPartyHealth, 0);
        } else
            (**item).attributes = lossStyle;
        return DIALOG_RESOURCE(centerStyle, 6183);
    case tickItem:
        if (refreshWagon && displayGame->flags != 0) {
            refreshWagon = 0;
            statusMoney = -1;
            statusHealth = -1;
        }
        return 1;
    case closeItem:
        StopTimer(item);
        return 1;
    }
    return 0;
}

/* Stock counts occupy the first eight rows. Show oxen in pairs,
   choose singular or plural labels and show money in whole dollars. */
void DrawSupplies(ItemHandle item)
{
    short font, face, mode, size;
    short i, amount, y, column;
    Rect area;
    Str255 text, money;
    Item *field;

    SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
    field = *item;
    column = (field->bounds.right - field->bounds.left) * 5 / 14;
    font = qd.thePort->txFont;
    face = qd.thePort->txFace;
    mode = qd.thePort->txMode;
    size = qd.thePort->txSize;
    TextMode(srcCopy);
    TextFont(6322);
    TextFace(normal);
    TextSize(12);
    area.left = 0;
    for (i = 0; i < 8; ++i) {
        y = 14 * i + 16;
        if (i == oxen)
            amount = (statusSupplies[i] + 1) / 2;
        else
            amount = statusSupplies[i];
        FormatAmount(amount, text);
        area.right = column - StringWidth(text);
        area.bottom = y + 2;
        area.top = area.bottom - 14;
        EraseRect(&area);
        MoveTo(area.right, y);
        DrawString(text);
        MoveTo(column + 6, y);
        /* String list 3030 has the eight plurals first, followed by
           the eight singular forms in the same supply order. */
        if (amount == 1)
            amount = i + 9;
        else
            amount = i + 1;
        GetIndString(text, 3030, amount);
        AppendString(supplySpaces, text);
        DrawString(text);
    }
    y = 128;
    text[0] = 1;
    text[1] = '$';
    FormatMoney(statusMoney, money);
    /* Shorten the Pascal string by the decimal point and two cents digits. */
    money[0] -= 3;
    AppendString(money, text);
    area.right = column - StringWidth(text);
    area.bottom = y + 2;
    area.top = area.bottom - 14;
    EraseRect(&area);
    MoveTo(area.right, y);
    DrawString(text);
    MoveTo(column + 6, y);
    GetIndString(text, 3016, 1);
    DrawString(text);
    TextFont(font);
    TextFace(face);
    TextMode(mode);
    TextSize(size);
    SetOrigin(0, 0);
}

unsigned long ShowSupplies(ItemHandle item, ItemEvent *event)
{
    short i;
    unsigned char index;
    Record *party;
    long previous;
    Boolean changed;
    unsigned long handled = true;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            StartTimer(item, 60);
            index = displayGame->slots[statusSlot];
            party = &displayGame->records[index];
            for (i = 0; i < 8; ++i)
                statusSupplies[i] = party->supplies[i];
            statusMoney = party->cents;
        }
        break;
    case tickItem:
        changed = false;
        /* Resolve the slot afresh on each tick. A value of 255 means
           the wagon has left, so leave the last counts on display. */
        index = displayGame->slots[statusSlot];
        if (index != 255) {
            party = &displayGame->records[index];
            for (i = 0; i < 8; ++i) {
                previous = statusSupplies[i];
                statusSupplies[i] = party->supplies[i];
                if (statusSupplies[i] != previous)
                    changed = true;
            }
            previous = statusMoney;
            statusMoney = party->cents;
            if (statusMoney != previous)
                changed = true;
            if (changed && displayGame->flags != 0 && !(**item).suspendCount)
                DrawSupplies(item);
        }
        break;
    case drawItem:
        DrawSupplies(item);
        break;
    case closeItem:
        StopTimer(item);
        break;
    default:
        handled = false;
    }
    return handled;
}

/* Each landmark has three pairs of strings. The even entry is
   the traveler's remark. The odd entry is a portrait letter. */
unsigned long TalkToTraveler(ItemHandle item, ItemEvent *event)
{
    Str255 text;
    short portrait, voice;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            (**item).attributes.face = normal;
            (**item).attributes.size = 12;
            GetIndString(text, 3101 + displayGame->landmark, speaker * 2);
            ParamText(text, 0, 0, 0);
        } else {
            GetIndString(text, 3101 + displayGame->landmark, speaker * 2 - 1);
            portrait = text[1] - 'A' + 1;
            SetDPItem(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 6180 + portrait, 16180 + portrait, 1, displayDepth, false);
            SetDPItem(item, 2, DisplayPicture, 0);
            SetItemPicture(item, 2, 6180, 16180, 1, displayDepth, false);
            voice = 3100 + displayGame->landmark * 10 + speaker + 10;
            StartEffect(voice);
        }
        return DIALOG_RESOURCE(centerStyle, 6080);
    case closeItem:
        StopEffect();
        return 1;
    }
    return 0;
}

/* With multiple wagons, the model may allow a conversation with
   another player. Otherwise cycle through the local travelers. */
void BeginTalk(void)
{
    if (displayGame->count > 1 && displayGame->allowWagonTalk)
        QueueAction(TalkOptions);
    else {
        if (++speaker > 3)
            speaker = 1;
        CloseAction(TalkToTraveler);
        QueueAction(TalkToTraveler);
    }
}

/* The player can start a fresh wagon message, request a pause from the
   model or cycle through the three local speakers. */
unsigned long TalkOptions(ItemHandle item, ItemEvent *event)
{
#pragma unused(item)
    Str255 text;

    switch (event->kind) {
    case openItem:
        return DIALOG_RESOURCE(centerStyle, 6070);
    case clickItem:
        switch (event->detail.where.h) {
        case 1:
            GetIndString(text, 3015, 1);
            CopyString(text, talkPrompt);
            talkLine1[0] = 0;
            talkLine2[0] = 0;
            wagonText.talk.lastLine[0] = 0;
            QueueAction(TalkToWagon);
            break;
        case 2:
            SendModelCommand(12, broadcast, sender, senderRoute);
            break;
        case 3:
            if (++speaker > 3)
                speaker = 1;
            QueueAction(TalkToTraveler);
            break;
        }
        return 1;
    }
    return 0;
}

unsigned long TalkToWagon(ItemHandle item, ItemEvent *event)
{
    ItemHandle field;
    Cell cell;
    short i;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetItemSize(item, 3, 12);
            SetItemFace(item, 3, normal);
            SetItemSize(item, 4, 14);
            SetItemFace(item, 4, normal);
            SetDPItem(item, 3, WagonList, 0);
            field = FindItem(item, 3);
            talkList = (ListHandle)(**field).data;
            talkRows = FillWagonList(talkList, 2, talkSlots);
            SetDialogKeys(item, 3, 3, 2, 0, 31, 0, 1);
        } else
            ParamText(talkPrompt, talkLine1, talkLine2, wagonText.talk.lastLine);
        return DIALOG_RESOURCE(centerStyle, 6090);
    case clickItem:
        switch (event->detail.where.h) {
        case 5:
            for (i = 0, cell.h = 0; i < talkRows; ++i) {
                cell.v = i;
                LSetSelect(true, cell, talkList);
            }
            break;
        case 3:
            if (event->detail.where.v < 0)
                break;
            /* Fall through to accept the selected rows. */
        case 1:
            recipientCount = 0;
            cell.v = cell.h = 0;
            i = 0;
            while (LGetSelect(true, &cell, talkList)) {
                if (displayGame->slots[talkSlots[cell.v]] != 255) {
                    recipients[i] = talkSlots[cell.v];
                    ++recipientCount;
                    ++i;
                }
                ++cell.v;
            }
            talkPrompt[0] = 0;
            talkLine1[0] = 0;
            talkLine2[0] = 0;
            wagonText.talk.lastLine[0] = 0;
            if (recipientCount == 0) {
                QueueAction(TalkOptions);
                return 1;
            }
            if (recipientCount == 1) {
                CopyString(wagonText.talk.to, talkPrompt);
                CopyString(displayGame->leaderNames[recipients[0]], talkLine1);
            } else if (recipientCount == displayGame->count - 1) {
                recipientCount = 1;
                recipients[0] = broadcast;
            }
            QueueAction(WriteToWagons);
            break;
        case 2:
            ClearDialogKeys();
            OpenTrail();
            break;
        }
        break;
    }
    return 1;
}

/* A private message includes the recipient count and slot numbers
   after its Pascal string. A broadcast carries just the string. */
unsigned long WriteToWagons(ItemHandle item, ItemEvent *event)
{
    struct {
        DatedEvent header;
        Str255 text;
    } message;
    short length, i;

    switch (event->kind) {
    case openItem:
        if ((**item).data)
            SetDialogKeys(item, 2, 2, 1, 0, 31, 0, 0);
        else
            ParamText(talkPrompt, talkLine1, talkLine2, wagonText.talk.lastLine);
        return DIALOG_RESOURCE(centerStyle, 6100);
    case clickItem:
        switch (event->detail.where.h) {
        case 1:
            ItemText(item, 4, message.text);
            if (message.text[0] != 0) {
                message.header.year = displayGame->year;
                message.header.month = displayGame->month;
                message.header.day = displayGame->day;
                message.header.detail = localSlot;
                /* Both forms go to the entire train. The recipient list follows
                   the text without changing the Pascal string's length byte. */
                if (recipients[0] != broadcast) {
                    message.header.event = 118;
                    length = message.text[0];
                    message.text[++length] = recipientCount;
                    for (i = 0; i < recipientCount; ++i)
                        message.text[++length] = recipients[i];
                    length = length + 7;
                } else {
                    message.header.event = 119;
                    length = message.text[0] + 7;
                }
                /* Count six header bytes and the length byte. */
                SendMessage(0, broadcast, 0, &message, length, true);
                SetItemText(item, 4, wagonText.talk.empty);
                SelectItemText(item, 4, 0, 32000);
            }
            break;
        case 2:
            OpenTrail();
            break;
        }
        return 1;
    case closeItem:
        ClearDialogKeys();
        break;
    default:
        return 0;
    }
    return 1;
}

/* Quote in units the player sees, using paired oxen and whole
   dollars. Keep the final team of oxen out of any counteroffer. */
void SetupTrade(void)
{
    short available[9], held[9], prices[9];
    short done;
    long wantedCost, paymentCost;
    float value, rate;
    short low, high;
    short maximum;
    long quantity;
    short payment, i;

    done = 0;
    if (displayGame->count == 1) {
        low = 80;
        high = 120;
    } else {
        low = 100;
        high = 150;
    }

    /* Compare prices in cents per trading unit. A cash unit is one
       dollar and the store's box price covers twenty rounds. */
    for (i = 0; i <= 8; ++i) {
        if (i == cash) {
            held[cash] = displayGame->records[displayGame->slots[localSlot]].cents / 100;
            prices[cash] = 100;
        } else {
            if (i == oxen)
                held[oxen] = displayGame->records[displayGame->slots[localSlot]].supplies[oxen] / 2;
            else
                held[i] = displayGame->records[displayGame->slots[localSlot]].supplies[i];
            if (i == bullets)
                prices[i] = basePrices[i] / 20;
            else
                prices[i] = basePrices[i];
        }
        available[i] = 1;
    }
    available[wantedItem] = 0;
    available[freshFood] = 0;

    /* Draw a different item in payment. Fresh food forces a redraw.
       The flags track which alternatives have already failed. */
    while (!done) {
        do {
            payment = GameRandom(9);
            if (payment == freshFood)
                payment = wantedItem;
        } while (payment == wantedItem);
        wantedCost = prices[wantedItem];
        paymentCost = prices[payment];
        /* Convert the request into units of the proposed payment, then
           apply a random percentage and drop any fractional unit. */
        value = (float)wantedCost / (float)paymentCost * (float)wantedQuantity;
        if (wantedItem == cash)
            value /= 100;
        rate = ((float)GameRandom(high - low + 1) + (float)low) / 100.0;
        quantity = rate * value;
        if (quantity < 1)
            quantity = 1;
        if (held[payment] > quantity || (payment != oxen && held[payment] == quantity))
            done = 1;
        else {
            available[payment] = 0;
            quantity = 0;
            for (i = 0; i <= 8; ++i)
                quantity += available[i];
            /* If every alternative has failed, check the exception for a
               small request from a wagon with little remaining stock. */
            if (!quantity) {
                done = 1;
                switch (wantedItem) {
                case oxen: maximum = 2; break;
                case clothing: maximum = 3; break;
                case bullets: maximum = 20; break;
                case wheels:
                case axles:
                case tongues: maximum = 1; break;
                case food: maximum = 100; break;
                case freshFood: maximum = 100; break;
                case cash: maximum = 5;
                }
                if (held[oxen] <= 5 && held[clothing] <= 5 && held[bullets] <= 20 &&
                    held[wheels] <= 1 && held[axles] <= 1 && held[tongues] <= 1 &&
                    held[food] <= 100 && held[cash] <= 1000 && held[freshFood] <= 100 &&
                    wantedQuantity <= maximum) {
                    payment = wantedItem;
                    quantity = wantedQuantity;
                } else {
                    payment = noItem;
                    quantity = 0;
                }
            }
        }
    }
    if (payment == oxen)
        quantity = quantity * 2;
    else if (payment == cash)
        quantity = quantity * 100;
    priceItem = payment;
    priceQuantity = quantity;
}

void BeginTrade(void)
{
    if (!tradeOpen && displayGame->count == 1) {
        skipTrade = 1;
        QueueAction(RequestTrade);
    }
}

/* The trade form supplies the reason for rejecting an empty or oversized
   request. Dismissing the notice returns to the trail. */
unsigned long TradeRefused(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data)
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        return DIALOG_RESOURCE(centerStyle, 6290);
    case clickItem:
        switch (event->detail.where.h) {
        case 1:
            CloseAction(TradeRefused);
            OpenTrail();
            break;
        }
        break;
    }
    return 1;
}

/* The trader first quotes a price and shows the supplies already
   aboard. Recheck capacity and the payment before accepting. */
unsigned long TradeAction(ItemHandle item, ItemEvent *event)
{
    short portrait, result;
    Str32 healthy;
    Str255 number, amount, wantedName, priceAmount, priceName, text;
    Purchase change;
    DatedTrade message;

    switch (event->kind) {
    case openItem:
        /* The first call sets the text substitutions before the dialog
           exists. Use one refusal threshold for solo play and another
           for a wagon train, both on a roll from 0 to 999. */
        if (!(**item).data) {
            if (displayGame->count == 1)
                result = 333;
            else
                result = 500;
            priceName[0] = 0;
            priceAmount[0] = 0;
            wantedName[0] = 0;
            amount[0] = 0;
            stockLabel[0] = 0;
            if (GameRandom(1000) <= result)
                noTrade = 1;
            else {
                noTrade = 0;
                SetupTrade();
                if (priceItem == noItem)
                    noTrade = 1;
                else {
                    GetIndString(stockLabel, 2051, 3);
                    if (priceItem == cash) {
                        priceAmount[0] = 1;
                        priceAmount[1] = '$';
                        NumToString(priceQuantity / 100, priceName);
                        AppendString(priceName, priceAmount);
                        priceName[0] = 0;
                        AppendSupply(amount, cash, displayGame->records[displayGame->slots[localSlot]].cents);
                    } else {
                        /* Count oxen in yokes for both price and stock. List 3011
                           keeps singular names eight places after their plural forms. */
                        if (priceItem == oxen) {
                            result = displayGame->records[displayGame->slots[localSlot]].supplies[priceItem] / 2;
                            priceQuantity /= 2;
                            CopyString(healthyText, healthy);
                            if (result == 1)
                                portrait = 8;
                            else
                                portrait = 0;
                            FormatAmount(result, number);
                            AppendString(number, amount);
                            AppendString(healthy, amount);
                            GetIndString(number, 3011, portrait + 1);
                            AppendString(number, amount);
                        } else
                            AppendSupply(amount, priceItem,
                                displayGame->records[displayGame->slots[localSlot]].supplies[priceItem]);
                        NumToString(priceQuantity, priceAmount);
                        result = priceQuantity == 1 ? 8 : 0;
                        GetIndString(priceName, 3011, priceItem + result + 1);
                    }
                    ReplaceString(stockAmountKey, stockLabel, amount);
                }
            }

            /* Reuse the amount buffer for the requested side now that
               the stock label contains its own copy. */
            if (wantedItem == cash) {
                amount[0] = 1;
                amount[1] = '$';
                NumToString(wantedQuantity / 100, wantedName);
                AppendString(wantedName, amount);
                wantedName[0] = 0;
            } else {
                NumToString(wantedQuantity, amount);
                result = wantedQuantity == 1 ? 8 : 0;
                GetIndString(wantedName, 3011, wantedItem + result + 1);
            }
            if (noTrade)
                GetIndString(text, 2051, 1);
            else {
                GetIndString(text, 2051, 2);
                ReplaceString(priceAmountKey, text, priceAmount);
                if (priceItem == cash)
                    ReplaceString(priceUnitSpace, text, priceName);
                else
                    ReplaceString(priceUnitKey, text, priceName);
            }
            ReplaceString(wantedAmountKey, text, amount);
            if (wantedItem == cash)
                ReplaceString(wantedUnitSpace, text, wantedName);
            else
                ReplaceString(wantedUnitKey, text, wantedName);
            ParamText(text, 0, 0, 0);
            (**item).attributes.face = normal;
            (**item).attributes.size = 12;
        } else {
            /* The second call has actual controls. A refusal suppresses
               the offer controls but still displays a trader portrait. */
            if (noTrade) {
                SuspendIndexedItem(item, 4);
                SuspendIndexedItem(item, 5);
                SuspendIndexedItem(item, 6);
            } else
                SetItemText(item, 6, stockLabel);
            portrait = GameRandom(22);
            if (portrait == 15)
                portrait = 21;
            else if (portrait == 17)
                portrait = 22;
            ++portrait;
            SetDPItem(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 6180 + portrait, 16180 + portrait, portrait, displayDepth, false);
            SetDPItem(item, 2, DisplayPicture, 0);
            SetItemPicture(item, 2, 6180, 16180, 1, displayDepth, false);
        }
        return DIALOG_RESOURCE(centerStyle, 6310);

    case clickItem:
        switch (event->detail.where.h) {
        case 5:
            /* Item 5 accepts the quote. The wagon may have changed since
               the offer appeared, so check space first and payment second. */
            result = dealReady;
            switch (wantedItem) {
            case oxen:
                if (displayGame->records[displayGame->slots[localSlot]].supplies[oxen] +
                    wantedQuantity * 2 > supplyLimits.count[oxen])
                    result = noRoomForOffer;
                break;
            case cash:
            case noItem:
                break;
            default:
                if (displayGame->records[displayGame->slots[localSlot]].supplies[wantedItem] +
                    wantedQuantity > ((unsigned short *)&supplyLimits)[wantedItem])
                    result = noRoomForOffer;
            }
            if (result == dealReady) {
                switch (priceItem) {
                case cash:
                    if (displayGame->records[displayGame->slots[localSlot]].cents < priceQuantity)
                        result = missingPayment;
                    break;
                case oxen:
                    if (displayGame->records[displayGame->slots[localSlot]].supplies[oxen] < priceQuantity * 2)
                        result = missingPayment;
                    break;
                case noItem:
                    break;
                default:
                    if (displayGame->records[displayGame->slots[localSlot]].supplies[priceItem] < priceQuantity)
                        result = missingPayment;
                }
            }

            /* Each nibble in the message identifies one side of the
               transaction. The journal orders them by sender. */
            switch (result) {
            case missingPayment:
                message.notice.kind = 76;
                message.notice.first = 255;
                message.notice.second = localSlot;
                message.notice.items = wantedItem | (priceItem << 4);
                message.notice.requested = wantedQuantity;
                message.notice.payment = priceQuantity;
                break;
            case noRoomForOffer:
                message.notice.kind = 78;
                message.notice.first = 255;
                message.notice.second = localSlot;
                message.notice.items = wantedItem | (priceItem << 4);
                message.notice.requested = wantedQuantity;
                message.notice.payment = priceQuantity;
                break;
            default:
                for (result = 0; result < 8; result++)
                    change.items[result] = 0;
                if (wantedItem == cash) {
                    change.items[priceItem] = priceItem == oxen ? -priceQuantity * 2 : -priceQuantity;
                    change.cents = wantedQuantity;
                } else if (priceItem == cash) {
                    change.items[wantedItem] = wantedItem == oxen ? wantedQuantity * 2 : wantedQuantity;
                    change.cents = -priceQuantity;
                } else {
                    change.items[priceItem] = priceItem == oxen ? -priceQuantity * 2 : -priceQuantity;
                    change.items[wantedItem] = wantedItem == oxen ? wantedQuantity * 2 : wantedQuantity;
                    change.cents = 0;
                }
                change.slot = localSlot;
                change.command = 20;
                SendMessage(2, displayGame->host, displayGame->hostRoute, &change, sizeof(change), true);
                message.notice.kind = 79;
                message.notice.first = localSlot;
                message.notice.second = 255;
                message.notice.items = priceItem | (wantedItem << 4);
                message.notice.requested = priceQuantity;
                message.notice.payment = wantedQuantity;
            }
            message.year = displayGame->year;
            message.month = displayGame->month;
            message.day = displayGame->day;
            SendMessage(0, broadcast, 0, &message, sizeof(message), true);
            break;
        case 4:
            break;
        }
        OpenTrail();
        break;
    case closeItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* An individual game queues the trader immediately. In a wagon train
   the request goes to the model and the other travelers. */
unsigned long RequestTrade(ItemHandle item, ItemEvent *event)
{
    short quantity;
    Record *party;
    long value;
    Str255 text;
    DatedTrade message;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDPItem(item, 4, RadioUPanel, DIALOG_RESOURCE(centerStyle, 6121));
            wantedItem = 0;
        } else {
            GetIndString(text, 3015, 3);
            ParamText(text, 0, 0, 0);
            SetDialogKeys(item, 2, 2, 1, 1, 4, 0, 0);
        }
        return DIALOG_RESOURCE(centerStyle, 6120);
    case clickItem:
        switch (event->detail.where.h) {
        case 4:
            /* The list is one-based and offers cash in place of fresh food. */
            wantedItem = event->detail.where.v - 1;
            if (wantedItem == freshFood)
                wantedItem = cash;
            break;
        case 1:
            ItemText(item, 3, text);
            StringToNum(text, &value);
            if (value < 0)
                wantedQuantity = 0;
            else
                wantedQuantity = value;
            /* Cash travels in cents. For oxen keep the request in yokes
               and double only the count used to check carrying capacity. */
            switch (wantedItem) {
            case cash:
                wantedQuantity *= 100;
                break;
            case oxen:
                quantity = wantedQuantity * 2;
                break;
            default:
                quantity = wantedQuantity;
            }
            if (wantedQuantity > 0 && wantedItem != noItem) {
                party = &displayGame->records[displayGame->slots[localSlot]];
                switch (wantedItem) {
                case cash:
                case noItem:
                    break;
                default:
                    if (quantity + party->supplies[wantedItem] > ((unsigned short *)&supplyLimits)[wantedItem]) {
                        if (wantedItem == oxen)
                            GetIndString(text, 3015, 21);
                        else
                            GetIndString(text, 3015, 4);
                        ParamText(text, 0, 0, 0);
                        QueueAction(TradeRefused);
                        return 1;
                    }
                }
                /* Send the request to the host and a separate dated record
                   to every journal. A local trade goes straight to the quote. */
                if (!skipTrade) {
                    SendModelCommand(1, (unsigned char)wantedItem, wantedQuantity, 0);
                    message.year = displayGame->year;
                    message.month = displayGame->month;
                    message.day = displayGame->day;
                    message.notice.kind = 71;
                    message.notice.first = 0;
                    message.notice.second = localSlot;
                    message.notice.items = wantedItem;
                    message.notice.requested = wantedQuantity;
                    message.notice.payment = 0;
                    SendMessage(0, broadcast, 0, &message, sizeof(message), true);
                }
            } else {
                GetIndString(text, 3015, 13);
                ParamText(text, 0, 0, 0);
                QueueAction(TradeRefused);
                return 1;
            }
            RestoreDialogKeys();
            if (skipTrade)
                QueueAction(TradeAction);
            else
                OpenTrail();
            break;
        case 2:
            OpenTrail();
            break;
        }
        break;
    }
    return 1;
}

#pragma segment Attract

/* DITL 9010 puts Load Game and Travel the Trail at items 2 and 3.
   Clicking elsewhere returns to the title. */
unsigned long LegendsDialog(ItemHandle item, ItemEvent *event)
{
    MenuHandle gameMenu;

    switch (event->kind) {
    case openItem:
        if (!(**item).data)
            ParamText(legendParameter, 0, 0, 0);
        else {
            ReadScores(0);
            InitLegends(item);
        }
        return DIALOG_RESOURCE(fullWindowStyle, 9010);
    case tickItem:
        if (effectsEnabled) {
            if (!EffectBusy()) {
                StopEffect();
                QueueAction(TitleDialog);
            }
        } else
            QueueAction(TitleDialog);
        break;
    case clickItem:
        gameMenu = GetMHandle(1003);
        switch (event->detail.where.h) {
        case 2:
            DisableItem(gameMenu, 1);
            RestoreJourney();
            break;
        case 3:
            DisableItem(gameMenu, 1);
            EnterLobby();
            break;
        default:
            QueueAction(TitleDialog);
            break;
        }
        break;
    case closeItem:
        StopEffect();
        StopTimer(item);
        break;
    }
    return 1;
}

/* Draw each player's rank, name and points, followed by the title in
   STR# 3004. Greenhorn, Adventurer and Trail Guide start at 0, 3000
   and 6000 points respectively. */
unsigned long DrawLegends(ItemHandle item, ItemEvent *event)
{
    long score;
    short count;
    ItemStyle style;
    Str255 text;
    FontInfo font;
    Item *panel;
    short left, y, spacing, i;

    switch (event->kind) {
    case openItem:
        break;
    case clickItem:
        return PictureClick(item, 0);
    case keyItem:
        return 0;
    case drawItem:
        UseItemStyle(item, &style);
        GetFontInfo(&font);
        panel = *item;
        left = panel->bounds.left;
        y = panel->bounds.top + font.ascent;
        spacing = font.ascent + font.descent + font.leading;
        count = ScoreCount();
        if (!count) {
            GetIndString(text, 3000, 4);
            MoveTo((left + (**item).bounds.right - StringWidth(text)) / 2, y + 3 * spacing);
            DrawString(text);
        } else {
            for (i = 0; i < count; i++) {
                MoveTo(left, y);
                NumToString(i + 1, text);
                DrawString(text);
                DrawChar('.');
                MoveTo(left + 2 * font.widMax, y);
                GetScore(i, &score, text);
                DrawString(text);
                FormatAmount(score, text);
                MoveTo((**item).bounds.right - StringWidth(text), y);
                DrawString(text);
                /* Each 3000 points advances one title. The last title covers
                   all higher scores. String list entries start at one. */
                score /= 3000;
                if (score > 2)
                    score = 2;
                GetIndString(text, 3004, score + 1);
                MoveTo((**item).bounds.right - 150, y);
                DrawString(text);
                y += spacing;
            }
        }
        UseItemStyle(0, &style);
        break;
    case closeItem:
    case tickItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* When sound is enabled the timer checks whether the effect has finished.
   Without sound the legends remain on screen for 600 ticks. */
void InitLegends(ItemHandle item)
{
    short i;

    if (effectsEnabled) {
        StartTimer(item, 300);
        if (!EffectBusy() && !raftPaused)
            StartEffect(2000);
    } else
        StartTimer(item, 600);
    SetDPItem(item, 4, DrawLegends, 0);
    for (i = 0; i < 5; ++i) {
        SetDPItem(item, 5 + i, DisplayPicture, 0);
        SetItemPicture(item, 5 + i, 9010, 19010, i, displayDepth, false);
    }
    SetItemAlignment(item, 10, 1);
}

/* The title enables journal export only when the journal has text.
   With sound off the title waits a full minute before showing scores. */
unsigned long TitleDialog(ItemHandle item, ItemEvent *event)
{
    MenuHandle gameMenu, fileMenu;
    Handle text;

    switch (event->kind) {
    case openItem:
        if (!(**item).data)
            ParamText(titleParameter, 0, 0, 0);
        else {
            ClearDialogKeys();
            /* While the title music plays, check for its end every five
               seconds. Without music the timer itself ends the title. */
            if (effectsEnabled)
                StartTimer(item, 300);
            else
                StartTimer(item, 3600);
            swapColors = false;
            SetDPItem(item, 1, TitlePicture, 0);
            TextFont(6322);
            TextSize(14);
            TextFace(bold);
            fileMenu = GetMHandle(1001);
            if (modelText) {
                text = (**modelText).hText;
                if (GetHandleSize(text))
                    EnableItem(fileMenu, 4);
                else
                    DisableItem(fileMenu, 4);
            }
            EnableItem(fileMenu, 7);
            if (effectsEnabled && !raftPaused && !EffectBusy())
                StartEffect(2000);
        }
        return DIALOG_RESOURCE(fullWindowStyle, 9000);
    case tickItem:
        if (effectsEnabled) {
            if (!EffectBusy()) {
                StopEffect();
                QueueAction(LegendsDialog);
            }
        } else
            QueueAction(LegendsDialog);
        break;
    case clickItem:
        gameMenu = GetMHandle(1003);
        fileMenu = GetMHandle(1001);
        switch (event->detail.where.h) {
        case 2:
            StopEffect();
            DisableItem(gameMenu, 1);
            DisableItem(fileMenu, 4);
            RestoreJourney();
            break;
        case 3:
            StopEffect();
            DisableItem(gameMenu, 1);
            DisableItem(fileMenu, 4);
            EnterLobby();
            break;
        default:
            StopEffect();
            QueueAction(LegendsDialog);
            break;
        }
        break;
    case closeItem:
        StopEffect();
        StopTimer(item);
        break;
    }
    return 1;
}

/* The title is one sprite anchored at (9,9). If the drawing surface
   was lost, close and reopen the item before repainting the visible area. */
unsigned long TitlePicture(ItemHandle item, ItemEvent *event)
{
    short reset;
    SpriteState *sprite;
    ItemEvent change;
    Rect bounds;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            StartTimer(item, 0);
            titleImages = OpenImages(9001, 19001, 0, 1, displayDepth);
            titleFrames = (SpriteFrame *)NewPtr(2 * sizeof(SpriteFrame));
            LoadFrames(titleImages, titleFrames, 0, 1, true);
            bounds = (**item).bounds;
            InitAnimator(&titleAnimator, &bounds, 0, displayDepth, displayDevice);
            titleFlag = false;
            sprite = CreateSprite(&titleAnimator, 0, 0, titleFrames, 0, 0, 0);
            SetFrameRange(sprite, 0, 0, 0, 0);
            ShiftSprite(sprite, 0, 9 - sprite->current.position.h, 9 - sprite->current.position.v);
            ShowSprite(sprite);
            titleTime = TickCount();
        }
        break;
    case tickItem:
        ServiceSound();
        break;
    case drawItem:
        reset = event->detail.where.h;
        if (reset) {
            change.kind = closeItem;
            TitlePicture(item, &change);
            change.kind = openItem;
            TitlePicture(item, &change);
        }
        /* An update can expose only part of the picture. Paint that
           region without advancing the animation clock. */
        bounds = (**qd.thePort->visRgn).rgnBBox;
        StepAnimator(&titleAnimator, &bounds, false, true);
        break;
    case closeItem:
        CloseAnimator(&titleAnimator);
        DisposeImages(titleImages);
        DisposePtr((Ptr)titleFrames);
        StopTimer(item);
        break;
    case clickItem:
        break;
    default:
        return 0;
    }
    return 1;
}

#pragma segment Animator

void LoadAnimatorSegment(void)
{
}

#pragma segment Main3

/* Independence and the six forts have stores. An approaching
   wagon must finish the leg before it can buy supplies. */
void VisitStore(void)
{
    signed char stop;
    Boolean available;

    stop = displayGame->landmark + 1;
    if (displayGame->milesLeft != 0 || (stop != 0 && stop != 3 && stop != 5
        && stop != 8 && stop != 11 && stop != 13 && stop != 15))
        available = false;
    else
        available = true;
    if (available) {
        storeMode = 0;
        QueueAction(BuySupplies);
    } else
        QueueAction(StoreUnavailable);
}

/* Fill the shared notice dialog with the store message when the wagon is
   between stops or the stop has no store. */
unsigned long StoreUnavailable(ItemHandle item, ItemEvent *event)
{
    Str255 text;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(text, 3024, 1);
            ParamText(text, 0, 0, 0);
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        }
        return DIALOG_RESOURCE(centerStyle, 6320);
    case clickItem:
        ClearDialogKeys();
        CloseAction(StoreUnavailable);
        OpenTrail();
        return 1;
    }
    return 0;
}

/* Store the previous landmark, model and journal state in a version 2
   record. Offer another filename if the write fails. */
short SaveJourney(void)
{
    StandardFileReply reply;
    Boolean done;
    short saved;

    done = false;
    while (!done) {
        reply.sfFile = journeyFile;
        if (!ChooseSaveName(&reply))
            return 0;
        journeyFile = reply.sfFile;
        savedJourney = 0;
        savedJourney = (SavedJourney *)NewPtr(sizeof(SavedJourney));
        if (!savedJourney)
            ReportError(MemError(), saveAllocationError);
        savedJourney->signature = 'MECC';
        savedJourney->version = 2;
        CopyString(savedGameName, savedJourney->name);
        savedJourney->landmark = previousLandmark;
        savedJourney->model = *savedGame;
        savedJourney->journal = journalState;
        if (!WriteSavedGame()) {
            done = true;
            saved = 1;
        }
    }
    if (savedJourney)
        DisposePtr((Ptr)savedJourney);
    return saved;
}

/* The Finder supplies the FSSpec directly on an Open Documents event.
   Clear the transient game flags before the restored model goes live. */
short LoadJourney(void)
{
    StandardFileReply reply;
    short i, error;

    if (!openSavedJourney) {
        if (ChooseSavedGame(&reply)) {
            journeyFile = reply.sfFile;
            documentType = reply.sfType;
        } else
            return 0;
    }
    savedJourney = 0;
    savedJourney = (SavedJourney *)NewPtr(sizeof(SavedJourney));
    if (!savedJourney)
        ReportError(MemError(), loadAllocationError);
    OpenGameFile();
    error = ReadGameData();
    if (error) {
        if (savedJourney)
            DisposePtr((Ptr)savedJourney);
        return 0;
    }
    CloseGameFile();
    if (savedJourney->version != 2) {
        if (savedJourney)
            DisposePtr((Ptr)savedJourney);
        ShowWarning(wrongVersionMessage);
        openSavedJourney = false;
        return 0;
    }
    openSavedJourney = false;
    previousLandmark = savedJourney->landmark;
    savedJourney->model.flags = 0;
    for (i = 0; i < savedJourney->model.slotCount; ++i) {
        if (savedJourney->model.slots[i] != 255) {
            savedJourney->model.records[i].wagonFlags = 0;
            savedJourney->model.records[i].extraFlags = 0;
        }
    }
    *game = savedJourney->model;
    journalState = savedJourney->journal;
    if (savedJourney)
        DisposePtr((Ptr)savedJourney);
    return 1;
}

/* ioFlFndrInfo holds the Finder's file type and creator codes.
   The file dialog hides a file when this filter returns true. */
pascal Boolean ExcludeFile(ParmBlkPtr file)
{
    Boolean matches;

    matches = file->fileParam.ioFlFndrInfo.fdType == 'CDDC' &&
              file->fileParam.ioFlFndrInfo.fdCreator == 'OTCD';
    return !matches;
}

void CloseGameFile(void)
{
    if (gameFile == -1)
        ReportError(-51, gameCloseError);
    FSClose(gameFile);
    FlushVol(0, journeyFile.vRefNum);
    gameFile = -1;
}

/* Replace the chosen file with a Finder document large enough for the
   journey record and journal. Delete the incomplete file on error. */
short WriteSavedGame(void)
{
    short error;
    ParamBlockRec request;

    HDelete(journeyFile.vRefNum, journeyFile.parID, journeyFile.name);
    error = HCreate(journeyFile.vRefNum, journeyFile.parID, journeyFile.name, 'OTCD', 'CDDC');
    if (!error) {
        if (!OpenGameFile()) {
            request.ioParam.ioCompletion = 0;
            request.ioParam.ioRefNum = gameFile;
            request.ioParam.ioMisc = (Ptr)(sizeof(SavedJourney) + journalBytes);
            error = PBSetEOF(&request, false);
            if (error)
                ReportFileError(error, false);
        }
    } else
        ReportFileError(error, false);
    if (!error)
        error = WriteGameData();
    if (gameFile != -1)
        CloseGameFile();
    if (error)
        HDelete(journeyFile.vRefNum, journeyFile.parID, journeyFile.name);
    return error;
}

/* Retry contention with a random delay. For a permission error,
   try unlocking the file before opening it again. */
short OpenGameFile(void)
{
    short error, attempts;
    long ticks;

    attempts = 10;
    while (attempts > 0) {
        error = HOpen(journeyFile.vRefNum, journeyFile.parID, journeyFile.name,
                      fsRdWrPerm, &gameFile);
        if (!error)
            attempts = 0;
        else {
            attempts--;
            switch (error) {
            case -54:
                error = HRstFLock(journeyFile.vRefNum, journeyFile.parID, journeyFile.name);
                if (error)
                    attempts = 0;
                break;
            case -49:
                Delay(30 + GameRandom(30), &ticks);
                break;
            default:
                attempts = 0;
            }
        }
    }
    if (error)
        ReportFileError(error, false);
    return error;
}

/* The fixed journey record starts at byte zero. The next 10,240 bytes
   hold the journal text. */
short ReadGameData(void)
{
    short error;
    ParamBlockRec request;

    request.ioParam.ioCompletion = 0;
    request.ioParam.ioRefNum = gameFile;
    request.ioParam.ioBuffer = (Ptr)savedJourney;
    request.ioParam.ioReqCount = sizeof(SavedJourney);
    request.ioParam.ioPosMode = fsFromStart;
    request.ioParam.ioPosOffset = 0;
    error = PBRead(&request, false);
    if (error) {
        ReportFileError(error, false);
        return error;
    }
    request.ioParam.ioCompletion = 0;
    request.ioParam.ioRefNum = gameFile;
    request.ioParam.ioBuffer = (Ptr)journalData;
    request.ioParam.ioReqCount = journalBytes;
    request.ioParam.ioPosMode = fsFromMark;
    request.ioParam.ioPosOffset = 0;
    error = PBRead(&request, false);
    if (error)
        ReportFileError(error, false);
    return error;
}

/* Write the record and journal consecutively. If the journal write
   reports a locked disk, retry both writes from byte zero. */
short WriteGameData(void)
{
    short error;
    ParamBlockRec request;

    do {
        request.ioParam.ioCompletion = 0;
        request.ioParam.ioRefNum = gameFile;
        request.ioParam.ioBuffer = (Ptr)savedJourney;
        request.ioParam.ioReqCount = sizeof(SavedJourney);
        request.ioParam.ioPosMode = fsFromStart;
        request.ioParam.ioPosOffset = 0;
        error = PBWrite(&request, false);
        if (error)
            GameWriteError(error);
        request.ioParam.ioCompletion = 0;
        request.ioParam.ioRefNum = gameFile;
        request.ioParam.ioBuffer = (Ptr)journalData;
        request.ioParam.ioReqCount = journalBytes;
        request.ioParam.ioPosMode = fsFromMark;
        request.ioParam.ioPosOffset = 0;
        error = PBWrite(&request, false);
        if (error) {
            GameWriteError(error);
            if (error != -44) {
                ReportFileError(error, false);
                return error;
            }
        }
    } while (error);
    return error;
}

/* Error -44 means the disk is write-protected. Eject it so the player
   can unlock it before trying again. */
void GameWriteError(short error)
{
    ParamBlockRec request;
    Str255 text;

    if (error != -44)
        ReportFileError(error, false);
    else {
        GetIndString(text, 3000, 17);
        request.ioParam.ioCompletion = 0;
        request.ioParam.ioNamePtr = 0;
        request.ioParam.ioVRefNum = journeyFile.vRefNum;
        PBEject(&request);
        ShowWarning(text);
    }
}

/* System 7 supplies Standard File. Older systems return an SFReply
   with a working directory number instead of a volume and parent ID. */
Boolean ChooseSavedGame(StandardFileReply *reply)
{
    Point where;
    SFReply oldReply;
    Rect *bounds;
    Handle dialog;

    if (systemInfo.systemVersion >= 0x0700)
        dialog = GetResource('DLOG', -6042);
    else
        dialog = GetResource('DLOG', -4000);
    if (!dialog)
        ReportError(ResError(), getFileError);
    HLock(dialog);
    bounds = (Rect *)*dialog;
    CenterDialogBounds(bounds);
    HUnlock(dialog);
    where.v = bounds->top;
    where.h = bounds->left;
    if (systemInfo.systemVersion >= 0x0700)
        StandardGetFile((FileFilterProcPtr)ExcludeFile, -1, 0, reply);
    else {
        SFGetFile(where, openPrompt, (FileFilterProcPtr)ExcludeFile, -1, 0, 0, &oldReply);
        GetFileLocation(&oldReply, reply);
    }
    return reply->sfGood;
}

/* Use the current journey name as the default. Systems before 7 need the
   older save dialog and a reply conversion. */
Boolean ChooseSaveName(StandardFileReply *reply)
{
    Point where;
    SFReply oldReply;
    Rect *bounds;
    Handle dialog;

    if (systemInfo.systemVersion >= 0x0700)
        dialog = GetResource('DLOG', -6043);
    else
        dialog = GetResource('DLOG', -3999);
    if (!dialog)
        ReportError(ResError(), putFileError);
    HLock(dialog);
    bounds = (Rect *)*dialog;
    CenterDialogBounds(bounds);
    HUnlock(dialog);
    where.v = bounds->top;
    where.h = bounds->left;
    if (systemInfo.systemVersion >= 0x0700)
        StandardPutFile(savePrompt, reply->sfFile.name, reply);
    else {
        SFPutFile(where, confirmSavePrompt, reply->sfFile.name, 0, &oldReply);
        GetFileLocation(&oldReply, reply);
    }
    return reply->sfGood;
}

/* Resolve the old dialog's working directory into a volume and parent
   folder ID. Copy the filename with its Pascal length byte. */
void GetFileLocation(SFReply *oldReply, StandardFileReply *reply)
{
    OSErr error;
    long process;

    reply->sfGood = oldReply->good;
    reply->sfReplacing = oldReply->copy;
    reply->sfType = oldReply->fType;
    error = GetWDInfo(oldReply->vRefNum, &reply->sfFile.vRefNum,
                      &reply->sfFile.parID, &process);
    BlockMove((Ptr)oldReply->fName, (Ptr)reply->sfFile.name, oldReply->fName[0] + 1);
    reply->sfScript = -1;
    reply->sfFlags = 0;
    reply->sfIsFolder = false;
    reply->sfIsVolume = false;
    reply->sfReserved1 = 0;
    reply->sfReserved2 = 0;
}

/* Only a lone wagon between stops can start a hunt. Cancel any remaining
   rest days before checking ammunition and other activity. */
void HuntRequest(void)
{
    Record *party;

    if (displayGame->milesLeft == 0 || (unsigned short)displayGame->totalMiles == 0)
        QueueAction(HuntNearTown);
    else if (displayGame->count == 1) {
        party = &displayGame->records[displayGame->slots[localSlot]];
        if (game->flags & trainResting) {
            game->flags &= ~trainResting;
            game->restDays = 0;
        }
        if (party->supplies[bullets] <= 0) {
            hunting = false;
            QueueAction(HuntNoBullets);
        } else if (CountFlags(displayGame, -1, 240, 2))
            SysBeep(1);
        else {
            game->flags &= ~trainMoving;
            BroadcastTrailAction(3, 0);
            hunting = true;
            BeginHunt();
        }
    }
}

/* Return to the trail on a click or after 600 ticks. Closing the dialog
   stops its timer and unlocks the hunting sounds. */
unsigned long HuntResults(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDPItem(item, 3, DrawHuntResults, 0);
            StartTimer(item, 600);
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        }
        return DIALOG_RESOURCE(centerStyle, 6340);
    case clickItem:
    case tickItem:
        OpenTrail();
        return 1;
    case closeItem:
        ClearDialogKeys();
        StopTimer(item);
        CloseHunt();
        break;
    default:
        return 0;
    }
    return 1;
}

/* Choose the report that fits the haul. The party may bring back all the
   meat, reach its carrying limit or run out of wagon space. */
unsigned long DrawHuntResults(ItemHandle item, ItemEvent *event)
{
    Rect bounds;
    Str255 pounds, shots, carried, text;
    ItemStyle saved;

    switch (event->kind) {
    case drawItem:
        UseItemStyle(item, &saved);
        TextFace(bold);
        bounds = (**item).bounds;
        if (foodShot == foodBroughtBack) {
            GetIndString(text, 3022, 2);
            NumToString(foodBroughtBack, pounds);
            NumToString(bulletsUsed, shots);
            ReplaceString(huntFirstNameKey, text, pounds);
            ReplaceString(huntFirstValueKey, text, shots);
        } else {
            if (foodBroughtBack == huntCarryLimit)
                GetIndString(text, 3022, 5);
            else
                GetIndString(text, 3022, 6);
            NumToString(foodShot, pounds);
            NumToString(bulletsUsed, shots);
            NumToString(foodBroughtBack, carried);
            ReplaceString(huntPartyKey, text, pounds);
            ReplaceString(huntAmountKey, text, shots);
            ReplaceString(huntUnitKey, text, carried);
        }
        GetIndString(pounds, 3022, 7);
        AppendString(pounds, text);
        TextBox(&text[1], text[0], &bounds, 0);
        UseItemStyle(0, &saved);
        break;
    default:
        return 0;
    }
    return 1;
}

/* Use the shared notice dialog for unsafe weather. A click or the
   300-tick timer returns the player to the trail. */
unsigned long HuntBadWeather(ItemHandle item, ItemEvent *event)
{
    Str255 text;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(text, 3022, 4);
            ParamText(text, 0, 0, 0);
        } else {
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
            StartTimer(item, 300);
        }
        return DIALOG_RESOURCE(centerStyle, 6320);
    case clickItem:
    case tickItem:
        OpenTrail();
        return 1;
    case closeItem:
        StopTimer(item);
        break;
    }
    return 0;
}

/* At mile zero use the departure town. At later stops insert the current
   landmark's name in the hunting warning. */
unsigned long HuntNearTown(ItemHandle item, ItemEvent *event)
{
    Str255 text, place;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(text, 3022, 1);
            if ((unsigned short)displayGame->totalMiles == 0)
                GetIndString(place, 3002, 1);
            else
                GetIndString(place, 3002, displayGame->landmark + 2);
            ReplaceString(huntReturnKey, text, place);
            ParamText(text, 0, 0, 0);
        } else
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        return DIALOG_RESOURCE(centerStyle, 6320);
    case clickItem:
        OpenTrail();
        return 1;
    }
    return 0;
}

/* Show the ammunition warning in the shared notice dialog and return to
   the trail on acknowledgment or after 300 ticks. */
unsigned long HuntNoBullets(ItemHandle item, ItemEvent *event)
{
    Str255 text;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(text, 3022, 3);
            ParamText(text, 0, 0, 0);
        } else {
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
            StartTimer(item, 300);
        }
        return DIALOG_RESOURCE(centerStyle, 6320);
    case clickItem:
    case tickItem:
        OpenTrail();
        return 1;
    case closeItem:
        StopTimer(item);
        break;
    }
    return 0;
}

void LoadMain3Segment(void)
{
}

/* GetMHandle looks up the menu by ID. Item zero controls the whole menu. */
void DisableMenu(short id)
{
    DisableItem(GetMHandle(id), 0);
}

void EnableMenu(short id)
{
    EnableItem(GetMHandle(id), 0);
}

void ProcessMenu(long choice, short modifiers)
{
    short menu, item;
    Str255 name;
    Record *party;
    long ticks;

    /* The Menu Manager packs the menu ID above the one-based item number. */
    menu = HiWord(choice);
    item = LoWord(choice);
    switch (menu) {
    case 1000:
        switch (item) {
        case 1:
            AboutDialog(modifiers);
            break;
        default:
            GetItem(GetMHandle(1000), item, name);
            OpenDeskAcc(name);
            break;
        }
        break;
    case 1001:
        switch (item) {
        case 1:
            StopEffect();
            DisableItem(GetMHandle(1003), 1);
            RestoreJourney();
            break;
        case 2:
            StopEffect();
            /* During travel, show a notice. SaveAfterTravel returns
               to the trail without writing a file. */
            if (!(displayGame->flags & trainMoving))
                SaveJourney();
            else
                QueueAction(SaveAfterTravel);
            break;
        case 4:
            StopEffect();
            ExportTrailLog();
            break;
        case 6:
            StopEffect();
            ExitGame();
            break;
        case 7:
            StopEffect();
            party = &displayGame->records[displayGame->slots[localSlot]];
            if (party->wagonFlags & wagonShopping)
                PressButton(activeDialog, (unsigned short)activeCancel);
            Delay(30, &ticks);
            RequestQuit();
            break;
        }
        break;
    case 1002:
        /* Edit commands start at zero. Give the game first chance
           before passing the command to a desk accessory. */
        if (!(Boolean)EditCommand(item - 1))
            SystemEdit(item - 1);
        break;
    case 1003:
        GameMenu(item);
        break;
    case 1004:
        ManagementMenu(item);
        break;
    }
    HiliteMenu(0);
}

/* The installed Apple event handlers call this empty error hook
   even though the release application does not display the error. */
void CheckAppleError(OSErr result)
{
#pragma unused(result)
}

/* Connect the Finder's launch, open, print and quit requests to the
   game. The print handler displays a warning. */
void InstallAppleEvents(void)
{
    OSErr error;

    error = AEInstallEventHandler(kCoreEventClass, kAEOpenApplication,
                                  (EventHandlerProcPtr)HandleOpenApplication, 0, false);
    if (error)
        CheckAppleError(error);
    error = AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments,
                                  (EventHandlerProcPtr)HandleOpenDocuments, 0, false);
    if (error)
        CheckAppleError(error);
    error = AEInstallEventHandler(kCoreEventClass, kAEPrintDocuments,
                                  (EventHandlerProcPtr)HandlePrintDocuments, 0, false);
    if (error)
        CheckAppleError(error);
    error = AEInstallEventHandler(kCoreEventClass, kAEQuitApplication,
                                  (EventHandlerProcPtr)HandleQuitApplication, 0, false);
    if (error)
        CheckAppleError(error);
}

/* Pass high-level events to the Apple Event Manager only on systems that
   provide it. */
void ProcessAppleEvents(EventRecord event)
{
    OSErr error;

    if (appleEventsAvailable) {
        error = AEProcessAppleEvent(&event);
        if (error)
            CheckAppleError(error);
    }
}

/* A missing "miss" attribute means the handler read all required
   parameters. A present one means the handler must decline this event. */
OSErr CheckRequiredParameters(AppleEvent event)
{
    OSErr result;
    DescType type;
    Size size;

    result = AEGetAttributePtr(&event, keyMissedKeywordAttr, typeWildCard,
                               &type, 0, 0, &size);
    if (result == errAEDescNotFound)
        return noErr;
    if (!result)
        return errAEEventNotHandled;
    return result;
}

/* Main3 installs this handler for the open-application Apple event.
   It copies both descriptors, then checks only the request. */
pascal OSErr HandleOpenApplication(const AppleEvent *event, AppleEvent *reply, long refCon)
{
#pragma unused(refCon)
    AppleEvent request;
    AppleEvent response;
    OSErr error;

    request = *event;
    response = *reply;
    error = CheckRequiredParameters(request);
    if (error)
        return error;
    return noErr;
}

/* The Finder can supply a list of documents. On the first pass
   the game accepts just one file and checks its Finder type. */
pascal OSErr HandleOpenDocuments(const AppleEvent *event, AppleEvent *reply, long refCon)
{
#pragma unused(refCon)
    FSSpec file;
    AEDescList documents;
    long count, size, i;
    AEKeyword keyword;
    DescType type;
    FInfo info;
    Str255 text;
    AppleEvent request;
    AppleEvent response;
    OSErr error;

    request = *event;
    response = *reply;
    error = AEGetParamDesc(&request, keyDirectObject, typeAEList, &documents);
    if (error)
        CheckAppleError(error);
    error = CheckRequiredParameters(request);
    if (error)
        return error;
    if (!sessionState) {
        error = AECountItems(&documents, &count);
        i = 1;
        while (i <= count) {
            error = AEGetNthPtr(&documents, i, typeFSS, &keyword, &type,
                                (Ptr)&file, sizeof file, &size);
            if (error)
                CheckAppleError(error);
            error = HGetFInfo(file.vRefNum, file.parID, file.name, &info);
            documentType = info.fdType;
            if (documentType == 'CDCF') {
                /* A configuration supplied by the Finder replaces the temporary
                   default file created during startup. */
                if (configCreated) {
                    HDelete(configPath.vRefNum, configPath.parID,
                            configPath.name);
                    configCreated = false;
                }
                configPath = file;
                configMode = 0;
                LoadConfiguration();
                SetConfigMode();
                break;
            } else if (documentType == 'CDDF')
                break;
            else {
                /* Leave RestoreJourney to the next pass through the event loop. */
                journeyFile = file;
                openSavedJourney = true;
                break;
            }
        }
    } else {
        error = AEInteractWithUser(0x7fffffff, 0, (IdleProcPtr)ServiceIdle);
        GetIndString(text, 3000, 24);
        ShowWarning(text);
    }
    error = AEDisposeDesc(&documents);
    return error;
}

/* This edition answers a Print Documents request with an alert. */
pascal OSErr HandlePrintDocuments(const AppleEvent *event, AppleEvent *reply, long refCon)
{
#pragma unused(refCon)
    AEDescList documents;
    Str255 text;
    AppleEvent request;
    AppleEvent response;
    OSErr error;

    request = *event;
    response = *reply;
    error = AEGetParamDesc(&request, keyDirectObject, typeAEList, &documents);
    if (error)
        CheckAppleError(error);
    error = CheckRequiredParameters(request);
    if (error)
        return error;
    error = AEInteractWithUser(0x7fffffff, 0, (IdleProcPtr)ServiceIdle);
    GetIndString(text, 3000, 8);
    ShowWarning(text);
    error = AEDisposeDesc(&documents);
    return noErr;
}

/* If the wagon is shopping, press the store's Cancel button before
   passing the Finder's quit request to the game. */
pascal OSErr HandleQuitApplication(const AppleEvent *event, AppleEvent *reply, long refCon)
{
#pragma unused(refCon)
    Record *party;
    AppleEvent request;
    AppleEvent response;
    OSErr error;

    request = *event;
    response = *reply;
    error = CheckRequiredParameters(request);
    if (error)
        return error;
    party = &displayGame->records[displayGame->slots[localSlot]];
    if (party->wagonFlags & wagonShopping)
        PressButton(activeDialog, (unsigned short)activeCancel);
    error = RequestQuit();
    return error;
}

void ClearAppleAction(void)
{
    CloseAction(MessageAction);
}

/* The low bit of each frame number survives from the older two-frame
   layout. The division by two is still present although the landmark
   and weather immediately replace that picture number. */
unsigned long TrailScene(ItemHandle item, ItemEvent *event)
{
    short landmark, picture, frame, scene;
    Boolean snowy, wet;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDPItem(item, 1, DisplayPicture, 0);
            picture = trailSceneFrames[scene = displayGame->landmark + 1];
            frame = picture % 2;
            picture = picture / 2;
            landmark = scene;
            picture = landmark * 10;
            snowy = game->totalSnow > 0;
            wet = game->weather > 1;
            /* Each landmark gets ten picture IDs. Wet weather adds one,
               snow cover adds two. Landmark 12 ignores snow cover. */
            if (landmark == 12 && wet)
                ++picture;
            else if (landmark != 12 && wet && !snowy)
                ++picture;
            else if (landmark != 12 && !wet && snowy)
                picture += 2;
            else if (landmark != 12 && wet && snowy)
                picture += 3;
            sceneSoundTime = TickCount() + 60;
            SetItemPicture(item, 1, 5400 + picture, 15400 + picture,
                           frame, displayDepth, false);
            StartTimer(item, 4);
        }
        return DIALOG_RESOURCE(sceneStyle, 5300);
    case tickItem:
        ServiceSound();
        /* Let the picture appear for a second. Clear the deadline
           after starting the sound so later ticks leave it alone. */
        if (!(**item).suspendCount && sceneSoundTime && TickCount() > sceneSoundTime) {
            StartEffect(displayGame->landmark + 1001);
            sceneSoundTime = 0;
        }
        if (displayGame->milesLeft) {
            QueueAction(ShowTrail);
            QueueAction(MapPanel);
        }
        break;
    case closeItem:
        sceneSoundTime = 0;
        if (!refreshingScene)
            StopEffect();
        StopTimer(item);
        break;
    default:
        return 0;
    }
    return 1;
}

/* The left panel tracks the local wagon's ration icon. The timer
   requests a repaint only after the displayed model changes. */
unsigned long RationsPanel(ItemHandle item, ItemEvent *event)
{
    short rations;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDPItem(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 5000, 15000, 0, displayDepth, false);
            displayedRations = displayGame->records[displayGame->slots[localSlot]].rations;
            SetButtonIcon(item, 5, 6030 + displayedRations, false);
            StartTimer(item, 8);
        }
        return DIALOG_RESOURCE(rationsStyle, 5000);
    case tickItem:
        /* Button 5 uses consecutive icon IDs starting at 6030. The
           wagon's ration code is already the offset into that group. */
        rations = displayGame->records[displayGame->slots[localSlot]].rations;
        if (rations != displayedRations) {
            displayedRations = rations;
            SetButtonIcon(item, 5, 6030 + displayedRations, true);
        }
        break;
    case clickItem:
        switch (event->detail.where.h) {
        case 2:
            OpenTrail();
            break;
        case 3:
            QueueAction(TrailDialog);
            QueueAction(MessageAction);
            break;
        case 4:
            QueueAction(ShowTrail);
            QueueAction(MessageAction);
            QueueAction(WagonStatus);
            break;
        case 5:
            QueueAction(ChooseRations);
            QueueAction(MessageAction);
            break;
        case 6:
            VisitStore();
            break;
        }
        break;
    case closeItem:
        StopTimer(item);
        break;
    }
    return 1;
}

unsigned long LandmarkCaption(ItemHandle item, ItemEvent *event)
{
    Str255 place;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(place, 3002, displayGame->landmark + 2);
            if (displayGame->landmark + 2 == 2 || displayGame->landmark + 2 == 3
                || displayGame->landmark + 2 == 10 || displayGame->landmark + 2 == 13)
                ReplaceString(articleText, place, emptyArticle);
            ParamText(place, 0, 0, 0);
        } else
            SetItemAlignment(item, 1, 1);
        return DIALOG_RESOURCE(captionStyle, 5400);
    default:
        return 0;
        break;  /* MPW keeps the unreachable success return below. */
    }
    return 1;
}

/* Overlay the route on picture 5200 and reopen the trail display
   once per new arrival before the final landmark. */
unsigned long MapPanel(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            StartTimer(item, 15);
            SetDPItem(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 5200, 15200, 0, displayDepth, false);
            SetDPItem(item, 2, UpdateMap, 0);
        }
        return DIALOG_RESOURCE(mapStyle, 5200);
    case tickItem:
        if (displayGame->landmark != arrivedLandmark && displayGame->milesLeft == 0
            && displayGame->landmark < 16 && displayGame->landmark != previousLandmark) {
            arrivedLandmark = displayGame->landmark;
            OpenTrail();
        }
        break;
    case closeItem:
        StopTimer(item);
        break;
    default:
        return 0;
    }
    return 1;
}

/* The timer watches the saved mileage. A redraw event always repaints,
   including the first draw after a suspended map becomes visible. */
unsigned long UpdateMap(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            mapMiles = 0;
            StartTimer(item, 15);
            OpenMapPaths();
        }
        break;
    case tickItem:
        if (mapMiles == (unsigned short)savedGame->totalMiles)
            break;
        mapMiles = savedGame->totalMiles;
        if ((**item).suspendCount)
            break;
        /* Fall through to repaint after a change in mileage. */
    case drawItem:
        DrawMap();
        break;
    case closeItem:
        CloseMapPaths();
        StopTimer(item);
        break;
    default:
        return 0;
    }
    return 1;
}

/* Returning from the crossing must refresh the landmark view even
   though the model may still be at the same landmark. */
void RefreshLandmark(void)
{
    previousLandmark = displayGame->landmark - 1;
}

/* The right panel follows the shared pace. The hunt button checks
   for severe weather before checking whether the party can leave. */
unsigned long PacePanel(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDPItem(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 5800, 15800, 0, displayDepth, false);
            displayedPace = displayGame->pace;
            SetButtonIcon(item, 5, 6050 + displayedPace, false);
            StartTimer(item, 8);
        }
        return DIALOG_RESOURCE(paceStyle, 5800);
    case tickItem:
        /* Another wagon can change the train's pace. Keep button 5
           in step with the model using the icon group starting at 6050. */
        if (displayGame->pace != displayedPace) {
            displayedPace = displayGame->pace;
            SetButtonIcon(item, 5, 6050 + displayedPace, true);
        }
        break;
    case clickItem:
        switch (event->detail.where.h) {
        case 2:
            BeginTrade();
            QueueAction(MessageAction);
            break;
        case 3:
            BeginTalk();
            QueueAction(MessageAction);
            break;
        case 4:
            QueueAction(RestDialog);
            QueueAction(ShowTrail);
            QueueAction(MessageAction);
            break;
        case 5:
            QueueAction(ChoosePace);
            QueueAction(MessageAction);
            break;
        case 6:
            if (displayGame->weather >= 7)
                QueueAction(HuntBadWeather);
            else if (!CountFlags(displayGame, -1, wagonPaused, 0))
                HuntRequest();
            break;
        }
        break;
    case closeItem:
        StopTimer(item);
        break;
    }
    return 1;
}

/* The map and a landmark scene share the middle of the trail screen.
   At a stop, reopening the display can toggle between the two. */
void OpenTrail(void)
{
    if (displayGame->landmark < arrivedLandmark) {
        arrivedLandmark = -1;
        previousLandmark = -2;
    }
    QueueAction(RationsPanel);
    if (displayGame->milesLeft != 0 || displayGame->landmark >= 16
        || displayGame->landmark == previousLandmark) {
        QueueAction(ShowTrail);
        QueueAction(MapPanel);
    } else if ((!FindAction(MapPanel) && !FindAction(TrailScene)) || FindAction(MapPanel)) {
        QueueAction(TrailScene);
        QueueAction(LandmarkCaption);
    } else {
        QueueAction(ShowTrail);
        QueueAction(MapPanel);
    }
    QueueAction(MessageAction);
    QueueAction(ShowStatus);
    if (displayGame->flags & trainMoving)
        QueueAction(TimeOutAction);
    else
        QueueAction(ContinueAction);
    QueueAction(PacePanel);
    ClearDialogKeys();
}

/* Count only the completed legs in the current path. A previous
   landmark in another path means this path starts at step zero. */
short CompletedMapSteps(short leg, long pathIndex)
{
    short first, steps, last;
    short path = pathIndex;

    steps = 0;
    first = -1;
    switch (leg) {
    case 0: case 1: case 2: case 3: case 4: case 5: case 6:
        if (path == firstStretch)
            first = 0;
        break;
    case 7: case 8: case 9:
        if (path == greenRiverCutoff || path == fortBridgerRoute)
            first = 7;
        break;
    case 10: case 11: case 12: case 13:
        if (path == middleStretch)
            first = 10;
        break;
    case 14: case 15:
        if (path == dallesCutoff || path == fortWallaWallaRoute)
            first = 14;
        break;
    case 16:
        if (path == finalAlternate || path == finalNormal)
            first = 16;
        break;
    }
    last = leg;
    if (first >= 0)
        for (leg = first; leg <= last; ++leg)
            steps += MapLegSteps(leg);
    return steps;
}

/* Each fork has its own pair of resources with common endpoints.
   GetHandleSize returns bytes and each map step occupies two. */
void CountMapSteps(short path, short *count, short *length)
{
    *length = (short)GetHandleSize((Handle)mapPaths[path]) / 2;
    switch (path) {
    case firstStretch:
        MapProgress(-1, 6, count, length, path);
        break;
    case greenRiverCutoff:
        MapProgress(6, 9, count, length, path);
        break;
    case fortBridgerRoute:
        MapProgress(6, 9, count, length, path);
        break;
    case middleStretch:
        MapProgress(9, 13, count, length, path);
        break;
    case dallesCutoff:
        MapProgress(13, 15, count, length, path);
        break;
    case fortWallaWallaRoute:
        MapProgress(13, 15, count, length, path);
        break;
    case finalAlternate:
        MapProgress(15, 16, count, length, path);
        break;
    case finalNormal:
        MapProgress(15, 16, count, length, path);
        break;
    }
}

/* The first square marks Independence. Each route bit chooses the
   set of offsets to follow at one of the three forks. */
void DrawMap(void)
{
    Rect square, *marker;
    RGBColor red, foreground;

    if ((unsigned short)displayGame->totalMiles > 0) {
        if (colorDisplay) {
            red.red = 65535;
            red.green = red.blue = 0;
            GetForeColor(&foreground);
            RGBForeColor(&red);
        } else {
            ForeColor(blackColor);
        }
        marker = &square;
        SetRect(marker, 294, 192, 296, 194);
        PaintRect(marker);
        DrawMapPath(firstStretch, marker);
        if (displayGame->routeChoice & 1)
            DrawMapPath(greenRiverCutoff, marker);
        else
            DrawMapPath(fortBridgerRoute, marker);
        DrawMapPath(middleStretch, marker);
        if (displayGame->routeChoice & 2)
            DrawMapPath(dallesCutoff, marker);
        else
            DrawMapPath(fortWallaWallaRoute, marker);
        if (displayGame->routeChoice & 4)
            DrawMapPath(finalAlternate, marker);
        else
            DrawMapPath(finalNormal, marker);
        if (colorDisplay)
            RGBForeColor(&foreground);
    }
}

/* Leave the marker at this path's endpoint for the next path. */
void DrawMapPath(short path, Rect *marker)
{
    short count, length, i;
    MapPath offsets;

    CountMapSteps(path, &count, &length);
    if (count > 0 && count > length)
        count = length;
    if (count > 0) {
        offsets = mapPaths[path];
        for (i = 0; i < count; ++i) {
            OffsetRect(marker, (*offsets)[i].h, (*offsets)[i].v);
            PaintRect(marker);
        }
    }
}

/* On legs 8 and 15 the shortcut leaves miles unassigned, as on the
   CD. MPW returns the incoming D6 word in these cases. The matching
   step count is zero, but the caller still performs the division. */
short MapLegMiles(short leg)
{
    short miles;

    switch (leg) {
    case 7:
        if (displayGame->routeChoice & 1)
            miles = legMiles[leg].alternate;
        else
            miles = legMiles[leg].normal;
        break;
    case 8:
        if (!(displayGame->routeChoice & 1))
            miles = legMiles[leg].normal;
        break;
    case 14:
        if (displayGame->routeChoice & 2)
            miles = legMiles[leg].alternate;
        else
            miles = legMiles[leg].normal;
        break;
    case 15:
        if (!(displayGame->routeChoice & 2))
            miles = legMiles[leg].normal;
        break;
    default:
        miles = legMiles[leg].normal;
        break;
    }
    return miles;
}

/* A bypassed leg contributes no steps. The two paths at each fork
   meet again at the next common landmark. */
short MapLegSteps(short leg)
{
    short steps;

    steps = 0;
    switch (leg) {
    case 7:
        if (displayGame->routeChoice & 1)
            steps = mapSteps[leg].alternate;
        else
            steps = mapSteps[leg].normal;
        break;
    case 8:
        if (!(displayGame->routeChoice & 1))
            steps = mapSteps[leg].normal;
        break;
    case 9:
        if (displayGame->routeChoice & 1)
            steps = mapSteps[leg].alternate;
        else
            steps = mapSteps[leg].normal;
        break;
    case 14:
        if (displayGame->routeChoice & 2)
            steps = mapSteps[leg].alternate;
        else
            steps = mapSteps[leg].normal;
        break;
    case 15:
        if (!(displayGame->routeChoice & 2))
            steps = mapSteps[leg].normal;
        break;
    case 16:
        if (displayGame->routeChoice & 4)
            steps = mapSteps[leg].alternate;
        else
            steps = mapSteps[leg].normal;
        break;
    default:
        steps = mapSteps[leg].normal;
        break;
    }
    return steps;
}

void CloseMapPaths(void)
{
    short path;

    for (path = 0; path < 8; ++path)
        ReleaseResource((Handle)mapPaths[path]);
}

void OpenMapPaths(void)
{
    short path;

    for (path = 0; path < 8; ++path)
        mapPaths[path] = (MapPath)GetResource('HVof', 128 + path);
}

/* Draw the entire path after its last leg, none before it, and a
   proportional share of the current leg while the party is traveling. */
void MapProgress(short before, short end, short *count, short *length, short path)
{
    short last, miles, steps, remaining;

    last = displayGame->landmark - 1;
    if (last < before) {
        *count = 0;
        *length = -1;
    } else if (last >= end) {
        *count = *length;
    } else {
        if (last >= 0)
            *count = CompletedMapSteps(last, path);
        else
            *count = 0;
        miles = MapLegMiles(last + 1);
        steps = MapLegSteps(last + 1);
        remaining = displayGame->milesLeft;
        *count += (long)(miles - remaining) * steps / miles;
    }
}

/* Send the accumulated losses once. After the last wagon finishes,
   the host broadcasts the arrival and the dialog clears the clip. */
unsigned long RaftLanding(ItemHandle item, ItemEvent *event)
{
    Str255 text;
    short waiting;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            if (displayGame->count == 1)
                GetIndString(text, 3026, 1);
            else
                GetIndString(text, 3026, 2);
            ParamText(text, 0, 0, 0);
            (**item).attributes = welcomeStyle;
            (**item).attributes.alignment = 1;
        } else {
            StartTimer(item, 60);
            raftReported = false;
        }
        return DIALOG_RESOURCE(foregroundStyle, 9202);
    case tickItem:
        if (raftReported) {
            waiting = CountFlags(displayGame, -1, 0, 1);
            if (!waiting) {
                Handle effect;
                RgnHandle empty;

                StopTimer(item);
                if (displayGame->host == sender && displayGame->hostRoute == senderRoute) {
                    SendPartyEvent(broadcast, 0, 6, 0, 0, 0);
                    game->flags = trainFinished;
                }
                effect = GetResource('snd ', 9006);
                if (effect)
                    HUnlock(effect);
                empty = NewRgn();
                SetClip(empty);
                DisposeRgn(empty);
            }
        } else {
            SendMessage(2, displayGame->host, displayGame->hostRoute,
                        &raftDamage, sizeof(raftDamage), true);
            raftReported = true;
        }
        break;
    }
    return 1;
}

#pragma segment Buy

/* DITL 9030 serves both the first store and later stops. At startup
   the accepted order becomes the wagon's initial inventory. Later
   purchases send the host a change in supplies and cash. */
unsigned long BuySupplies(ItemHandle item, ItemEvent *event)
{
    Str255 text, place, heading;
    long quantity;
    ItemStyle style;
    Purchase purchase;
    DatedSupplies notice;
    Record *party;
    short i, landmark, picture, have;
    long balance;
    Boolean rejected;

    switch (event->kind) {
    case openItem:
        style.font = 6322;
        style.size = 12;
        style.mode = srcCopy;
        style.alignment = 0;
        if ((**item).data) {
            style.face = bold;
            ApplyItemStyle(item, 28, &style);
            ApplyItemStyle(item, 29, &style);
            style.alignment = -1;
            ApplyItemStyle(item, 10, &style);
            ApplyItemStyle(item, 11, &style);
            ApplyItemStyle(item, 12, &style);
            ApplyItemStyle(item, 26, &style);
            ApplyItemStyle(item, 14, &style);
            /* Items 17 through 23 are quantity fields in supply order.
               StoreField keeps the running order up to date while typing. */
            for (i = 0; i < 7; ++i)
                SetItemAction(item, i + 17, StoreField);
            style.face = bold;
            style.alignment = 1;
            style.size = 14;
            ApplyItemStyle(item, 2, &style);
            SetDPItem(item, 27, DrawStock, 0);
            SetDPItem(item, 13, OrderPanel, 0);
            SetDPItem(item, 24, DrawPrices, 0);
            if (storeMode) {
                picture = 0;
                SetDialogKeys(0, 0, 0, 0, 1, 2, 7, 0);
            } else {
                SetDialogKeys(0, 0, 0, 2, 1, 2, 7, 0);
                landmark = displayGame->landmark;
                if (landmark == -1)
                    picture = 0;
                else if (landmark < 3)
                    picture = 4;
                else if (landmark < 5)
                    picture = 2;
                else if (landmark < 11)
                    picture = 3;
                else if (landmark < 13)
                    picture = 1;
                else
                    picture = 5;
            }
            SetDPItem(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 9030 + picture, 19030 + picture, 0, displayDepth, false);
            if (storeMode)
                SuspendIndexedItem(item, 25);
            else
                SuspendIndexedItem(item, 16);
        } else {
            style.face = normal;
            (**item).attributes = style;

            /* An order at a trail stop uses the current wagon balance.
               Before departure the money still belongs to the lobby record. */
            if (!storeMode) {
                ++activityDepth;
                SendModelCommand(7, 0, 0, 0);
                FormatMoney(displayGame->records[displayGame->slots[localSlot]].cents, text);
                if (displayGame->landmark == -1)
                    GetIndString(place, 3016, 2);
                else
                    GetIndString(place, 3002, displayGame->landmark + 2);
                GetIndString(heading, 3016, 4);
            } else {
                FormatMoney(lobby.cents, text);
                GetIndString(place, 3016, 2);
                GetIndString(heading, 3016, 3);
            }
            ParamText(place, text, heading, 0);
        }
        return DIALOG_RESOURCE(fullWindowStyle, 9030);
    case clickItem:
        /* The startup store offers Help in place of Cancel. */
        switch (event->detail.where.h) {
        case 16:
            QueueAction(StoreHelp);
            break;
        case 25:
            OpenTrail();
            break;
        case 15:
            /* Read the fields again in case the timer has not yet
               seen the last edit. Check each line in dialog order. */
            rejected = false;
            if (storeMode)
                balance = lobby.cents;
            else {
                party = &displayGame->records[displayGame->slots[localSlot]];
                balance = party->cents;
            }
            for (i = 0; i < 7; ++i) {
                ItemText(item, i + 17, text);
                StringToNum(text, &quantity);
                if (storeMode) {
                    balance -= basePrices[i] * quantity;
                    if ((i == 0 && !quantity) || (i == 6 && !quantity)) {
                        rejected = true;
                        QueueAction(NeedOxenOrFood);
                        break;
                    }
                } else
                    balance -= basePrices[i] * quantity * storePercent[displayGame->landmark + 1] / 100;
                if (balance < 0) {
                    rejected = true;
                    QueueAction(NeedFunds);
                    break;
                }

                /* The store charges by yoke and box. Check wagon capacity
                   in individual oxen and rounds after computing the price. */
                if (i == 0)
                    quantity *= 2;
                else if (i == 2)
                    quantity *= 20;
                if (storeMode)
                    have = 0;
                else
                    have = party->supplies[i];
                if (quantity + have > ((unsigned short *)&supplyLimits)[i]) {
                    rejected = true;
                    orderItem = i;
                    if (i == 0)
                        orderAmount = quantity / 2;
                    else
                        orderAmount = quantity;
                    QueueAction(TooMuch);
                    break;
                }
                if (storeMode)
                    lobby.supplies[i] = quantity;
                else
                    purchase.items[i] = quantity;
            }
            if (!rejected) {
                if (storeMode) {
                    lobby.cents = balance;
                    lobby.status = 4;
                    lobby.supplies[7] = 0;
                    lobbyTime = TickCount();
                    StartLocalJourney();
                } else {
                    /* The journal gets quantities. Only the host gets
                       the cash adjustment, as a signed difference. */
                    if (balance != party->cents) {
                        notice.year = displayGame->year;
                        notice.month = displayGame->month;
                        notice.day = displayGame->day;
                        notice.supplies.kind = 67;
                        notice.supplies.slot = localSlot;
                        notice.supplies.oxen = purchase.items[0];
                        notice.supplies.clothes = purchase.items[1];
                        notice.supplies.stock = purchase.items[2];
                        notice.supplies.wheels = purchase.items[3];
                        notice.supplies.axles = purchase.items[4];
                        notice.supplies.tongues = purchase.items[5];
                        notice.supplies.food = purchase.items[6];
                        notice.supplies.fresh = 0;
                        purchase.items[7] = 0;
                        notice.supplies.cents = 0;
                        SendMessage(0, broadcast, 0, &notice, sizeof(notice), true);
                        purchase.cents = balance - party->cents;
                        purchase.slot = localSlot;
                        purchase.command = 20;
                        SendMessage(2, displayGame->host, displayGame->hostRoute,
                                    &purchase, sizeof(purchase), true);
                    }
                    OpenTrail();
                }
            }
            break;
        }
        break;
    case closeItem:
        ClearDialogKeys();
        UpdateWagonWeights();
        if (!storeMode) {
            SendModelCommand(8, 0, 0, 0);
            --activityDepth;
        }
        break;
    }
    return 1;
}

/* DITL 9032 and 9035 report distinct reasons a purchase cannot
   complete. The single OK button restores the store's bindings. */
unsigned long NeedFunds(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, -1);
        }
        return DIALOG_RESOURCE(overlayStyle, 9032);
    case clickItem:
        RestoreDialogKeys();
        CloseAction(NeedFunds);
        break;
    }
    return 1;
}

/* The initial order must include both oxen and food. Give keyboard
   control back to the store when the player dismisses the warning. */
unsigned long NeedOxenOrFood(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, -1);
        }
        return DIALOG_RESOURCE(overlayStyle, 9035);
    case clickItem:
        RestoreDialogKeys();
        CloseAction(NeedOxenOrFood);
        break;
    }
    return 1;
}

/* While the order is visible, poll its seven edit fields every
   15 ticks. A changed quantity invalidates the line totals. */
unsigned long OrderPanel(ItemHandle item, ItemEvent *event)
{
    Str255 text;
    long amount;
    short i;
    Boolean changed;
    unsigned long handled = 1;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            StartTimer(item, 15);
            for (i = 0; i < 7; ++i)
                order[i] = 0;
        }
        break;
    case tickItem:
        if (!(**item).suspendCount) {
            changed = false;
            for (i = 0; i < 7; ++i) {
                ItemText((**item).parent, i + 17, text);
                StringToNum(text, &amount);
                if (order[i] != amount) {
                    changed = true;
                    order[i] = amount;
                }
            }
            if (changed)
                DrawOrder(item);
        }
        break;
    case drawItem:
        DrawOrder(item);
        break;
    case closeItem:
        StopTimer(item);
        break;
    default:
        handled = 0;
    }
    return handled;
}

/* Truncate to cents after multiplying each whole line by the local
   markup. Erase only the space to the left of the new amount. */
void DrawOrder(ItemHandle item)
{
    Rect bounds;
    Str255 text, amount;
    ItemStyle saved;
    short i;
    long cost, total;

    UseItemStyle(item, &saved);
    SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
    total = 0;
    bounds.left = 0;
    for (i = 0; i < 7; ++i) {
        if (i == 0) {
            text[0] = 1;
            text[1] = '$';
        } else
            text[0] = 0;
        if (storeMode)
            cost = basePrices[i] * order[i];
        else
            cost = basePrices[i] * order[i] * storePercent[displayGame->landmark + 1] / 100;
        FormatMoney(cost, amount);
        AppendString(amount, text);
        bounds.right = 52 - StringWidth(text);
        bounds.bottom = i * 18 + 13;
        bounds.top = bounds.bottom - 13;
        EraseRect(&bounds);
        MoveTo(bounds.right, bounds.bottom - 2);
        DrawString(text);
        total += cost;
    }
    text[0] = 1;
    text[1] = '$';
    FormatMoney(total, amount);
    AppendString(amount, text);
    bounds.right = 52 - StringWidth(text);
    bounds.bottom = 139;
    bounds.top = bounds.bottom - 13;
    EraseRect(&bounds);
    MoveTo(bounds.right, bounds.bottom - 2);
    DrawString(text);
    SetOrigin(0, 0);
    UseItemStyle(0, &saved);
}

/* Play the store's help sound while the panel is open. On dismissal,
   stop playback and restore the order form's keys. */
unsigned long StoreHelp(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, -1);
            StartEffect(10003);
        }
        return DIALOG_RESOURCE(overlayStyle, 9031);
    case clickItem:
        StopEffect();
        RestoreDialogKeys();
        CloseAction(StoreHelp);
        break;
    }
    return 1;
}

/* Allow four digits for pounds of food, one for each spare part and two
   for yokes, clothes or ammunition boxes. */
unsigned long StoreField(ItemHandle item, ItemEvent *event)
{
#pragma unused(event)
    long field;

    field = FieldNumber(item);
    if (field == 7)
        activeDigits = 4;
    else if (field > 3 && field < 7)
        activeDigits = 1;
    else
        activeDigits = 2;
    return 1;
}

/* Right-align each unit price. The initial order uses base prices and
   later purchases use the current stop's percentage. */
unsigned long DrawPrices(ItemHandle item, ItemEvent *event)
{
    ItemStyle saved;
    Str255 text, amount;
    short i, left;

    if (event->kind == drawItem) {
        UseItemStyle(item, &saved);
        SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
        for (i = 0; i < 7; ++i) {
            if (i == 0) {
                text[0] = 1;
                text[1] = '$';
            } else
                text[0] = 0;
            if (storeMode)
                FormatMoney(basePrices[i], amount);
            else
                FormatMoney(basePrices[i] * storePercent[displayGame->landmark + 1] / 100, amount);
            AppendString(amount, text);
            left = 62 - StringWidth(text);
            MoveTo(left, i * 18 + 11);
            DrawString(text);
        }
        SetOrigin(0, 0);
        UseItemStyle(0, &saved);
        return 1;
    }
    return 0;
}

/* The first store shows the purchase limits. Later stores show
   current inventory converted to the displayed selling units. */
unsigned long DrawStock(ItemHandle item, ItemEvent *event)
{
    ItemStyle saved;
    Str255 text;
    Record *party;
    short i, quantity, left;

    if (event->kind == drawItem) {
        UseItemStyle(item, &saved);
        SetOrigin(-(**item).bounds.left, -(**item).bounds.top);
        party = &displayGame->records[displayGame->slots[localSlot]];
        for (i = 0; i < 7; ++i) {
            if (storeMode)
                quantity = ((unsigned short *)&supplyLimits)[i];
            else
                quantity = party->supplies[i];
            if (i == 0)
                quantity = (quantity + 1) / 2;
            else if (i == 2)
                quantity /= 20;
            NumToString(quantity, text);
            left = 33 - StringWidth(text);
            MoveTo(left, i * 18 + 11);
            DrawString(text);
        }
        SetOrigin(0, 0);
        UseItemStyle(0, &saved);
        return 1;
    }
    return 0;
}

/* On a later purchase, insert the word "more" before the supply.
   Item zero is the special oxen message about grazing space. */
unsigned long TooMuch(ItemHandle item, ItemEvent *event)
{
    Str255 quantity, more, name;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
            FormatAmount(orderAmount, quantity);
            if (orderAmount == 1)
                GetIndString(name, 3011, orderItem + 8);
            else
                GetIndString(name, 3011, orderItem + 1);
            if (storeMode)
                ParamText(quantity, noMore, name, 0);
            else {
                GetIndString(more, 3011, 18);
                ParamText(quantity, more, name, 0);
            }
        }
        if ((long)orderItem == 0)
            return DIALOG_RESOURCE(overlayStyle, 9034);
        return DIALOG_RESOURCE(overlayStyle, 9033);
    case clickItem:
        RestoreDialogKeys();
        CloseAction(TooMuch);
        break;
    }
    return 1;
}

#pragma segment Display

void LoadDisplaySegment(void)
{
}

/* Without palette support, fall back to monochrome on a color screen.
   Machine type 7 (the Macintosh SE/30) is exempt from this check. */
void PrepareDisplay(void)
{
    Str255 text;

    preferColor = colorResources;
    hasColorQD = systemInfo.hasColorQD;
    imageBuffer = 0;
    imageBuffer = NewHandle(11000);
    if (hasColorQD) {
        hasPaletteExtensions = NGetTrapAddress(0xab03, ToolTrap) !=
                               NGetTrapAddress(_Unimplemented, ToolTrap);
        if (hasPaletteExtensions)
            secondBuffer = NewHandle(11000);
        else
            secondBuffer = 0;
    }
    colorDisplay = false;
    displayDepth = 1;
    displayDevice = 0;
    ParamText(emptyParam0, emptyParam1, emptyParam2, emptyParam3);
    ClearActions();
    ResetTimers();
    ChooseDisplay(0, &displayDevice, &displayDepth);
    if (preferColor && hasColorQD && !hasPaletteExtensions &&
            displayDepth > 1 && systemInfo.machineType != envSE30) {
        GetIndString(text, 2049, 1);
        CautionMessage(text);
        preferColor = false;
        displayDepth = 1;
    }
    colorDisplay = displayDepth != 1 && preferColor;
}

/* The main monitor loses the height of the menu bar. Secondary screens
   use their entire device rectangle. */
void InitializeDisplay(GrafPtr window, Boolean color, Boolean center)
{
#pragma unused(color)
    ItemEvent event;
    Rect screen;
    short top;

    SetGamePalette(window, false);
    displayRoot = NewItem();
    (**displayRoot).attributes = welcomeStyle;
    event.kind = openItem;
    event.detail.message = (unsigned long)window;
    WindowItem(displayRoot, &event);
    if (center) {
        if (displayDevice) {
            screen = (**displayDevice).gdRect;
            if (displayDevice == GetMainDevice())
                screen.top += 20;
        } else {
            screen = qd.screenBits.bounds;
            screen.top += 20;
        }
        top = (screen.bottom + screen.top - window->portRect.bottom + window->portRect.top) / 2;
        if (top > 20)
            top += 9;
        MoveWindow(window, (screen.right + screen.left - window->portRect.right +
                            window->portRect.left) / 2, top, false);
    }
    ShowWindow(window);
    InvalRect(&(**displayDevice).gdRect);
}

/* The display handles Edit commands while its window is in front.
   Pasting replaces the selection, so only the net size counts. */
long EditCommand(short command)
{
    GrafPtr saved;
    unsigned short size, selected;

    if (FrontWindow() == (WindowPtr)(**displayRoot).data) {
        if (activeEdit && editingItem && !(**editingItem).suspendCount) {
            SetItemPort(editingItem, &saved);
            switch (command) {
            case 2:
                TECut(activeEdit);
                break;
            case 3:
                TECopy(activeEdit);
                break;
            case 4:
                selected = (**activeEdit).selEnd - (**activeEdit).selStart;
                size = TEGetScrapLen();
                if (size + (**activeEdit).teLength - selected <= activeDigits)
                    TEPaste(activeEdit);
                else
                    SysBeep(1);
                break;
            case 5:
                SelectField(editingItem, 0, 32767);
                TEDelete(activeEdit);
                break;
            }
            SetItemPort(0, &saved);
        }
        return 1;
    }
    return 0;
}

/* Deliver mouse, keyboard, activation and update events to the root
   item. On an update the window may have moved to another monitor. */
Boolean DisplayEvent(EventRecord *event)
{
    Boolean handled;
    char key;
    Str255 text;
    short depth;
    GDHandle device;
    Point origin;
    Rect bounds;
    WindowPtr window;
    EventRecord pending;
    ItemEvent action;

    handled = false;
    ProcessActions();
    switch (event->what) {
    case mouseDown:
        switch (FindWindow(event->where, &window)) {
        case inContent:
            if (window == (WindowPtr)(**displayRoot).data && window == FrontWindow()) {
                action.kind = clickItem;
                action.detail.where = event->where;
                action.modifiers = event->modifiers;
                (**displayRoot).handle(displayRoot, &action);
                handled = true;
            }
            break;
        }
        break;
    case autoKey:
        key = event->message & charCodeMask;
        if ((event->modifiers & cmdKey) || key == 3 || key == 13)
            break;
        /* Fall through. */
    case keyDown:
        action.kind = keyItem;
        action.detail.message = event->message;
        action.modifiers = event->modifiers;
        handled = (**displayRoot).handle(displayRoot, &action);
        break;
    case activateEvt:
        if ((WindowPtr)event->message == (WindowPtr)(**displayRoot).data) {
            action.modifiers = event->modifiers;
            if (event->modifiers & activeFlag)
                action.kind = activateItem;
            else
                action.kind = deactivateItem;
            (**displayRoot).handle(displayRoot, &action);
            if (action.kind == activateItem) {
                ResetTick();
                SetGamePalette((WindowPtr)(**displayRoot).data, true);
            }
        }
        break;
    case updateEvt:
        if ((WindowPtr)event->message == (WindowPtr)(**displayRoot).data) {
            SetItemPort(displayRoot, &window);
            bounds = (**displayRoot).bounds;
            origin.h = bounds.left;
            origin.v = bounds.top;
            LocalToGlobal(&origin);
            bounds.right = origin.h + (bounds.right - bounds.left);
            bounds.bottom = origin.v + (bounds.bottom - bounds.top);
            bounds.left = origin.h;
            bounds.top = origin.v;
            SetItemPort(0, &window);
            ChooseDisplay(&bounds, &device, &depth);
            colorDisplay = depth != 1 && preferColor;
            action.kind = drawItem;
            action.detail.where.v = displayDepth;
            if (displayDepth != depth || displayDevice != device) {
                if (hasColorQD && !hasPaletteExtensions && depth > 1) {
                    GetIndString(text, 2049, 1);
                    CautionMessage(text);
                    preferColor = false;
                    displayDepth = 1;
                    colorDisplay = false;
                } else
                    displayDepth = depth;
                displayDevice = device;
                SetGamePalette((WindowPtr)(**displayRoot).data, true);
            } else
                depth = 0;
            action.detail.where.h = depth;
            action.modifiers = event->modifiers;
            (**displayRoot).handle(displayRoot, &action);
            handled = true;
        }
        break;
    }
    if (!EventAvail(updateMask, &pending))
        CheckTimers();
    return handled;
}

/* Before hiding the root window, restore the system table and invalidate
   the display so the next window can redraw using its own palette. */
void HideDisplay(WindowPtr window)
{
    PaletteHandle palette;
    CTabHandle colors;
    short entries;
    short usage;

    if (window == (WindowPtr)(**displayRoot).data) {
        if (colorDisplay) {
            usage = pmTolerant;
            if (displayDepth == 4) {
                colors = GetCTable(4);
                entries = (**colors).ctSize;
            } else if (displayDepth >= 8) {
                colors = GetCTable(8);
                entries = (**colors).ctSize;
            } else
                return;
            if (colors) {
                palette = GetPalette(window);
                if (palette)
                    DisposePalette(palette);
                palette = NewPalette(entries, colors, usage, 0);
                if (palette) {
                    SetPalette(window, palette, true);
                    ActivatePalette(window);
                }
                DisposeCTable(colors);
            }
            InvalRect(&(**displayDevice).gdRect);
        }
        HideWindow(window);
    }
}

void FreeImageBuffers(void)
{
    if (imageBuffer)
        DisposeHandle(imageBuffer);
    if (secondBuffer)
        DisposeHandle(secondBuffer);
}

/* Install the depth-specific game palette. Replacing the old palette
   is optional when a window is first attached. */
void SetGamePalette(WindowPtr window, Boolean replace)
{
    CTabHandle colors;
    PaletteHandle palette;
    short entries;
    short usage;

    if (colorDisplay) {
        if (hasPaletteExtensions)
            usage = pmTolerant | pmExplicit;
        else
            usage = pmTolerant;
        if (displayDepth == 4) {
            colors = GetCTable(1004);
            entries = 16;
        } else if (displayDepth >= 8) {
            colors = GetCTable(1008);
            entries = (**colors).ctSize;
        } else
            return;
        if (colors) {
            if (replace) {
                palette = GetPalette(window);
                if (palette)
                    DisposePalette(palette);
            }
            palette = NewPalette(entries, colors, usage, 0);
            if (palette) {
                SetPalette(window, palette, true);
                ActivatePalette(window);
            }
            DisposeCTable(colors);
            SaveGameColors();
        }
    }
}

/* Prefer the deepest intersecting display. The game uses the
   monochrome path on a two-bit display. */
void ChooseDisplay(Rect *area, GDHandle *device, short *depth)
{
    GDHandle choice, current;
    Rect overlap;
    short bits, candidate;

    bits = 1;
    choice = 0;
    if (preferColor && hasColorQD) {
        choice = GetMainDevice();
        if (area && !SectRect(area, &(**choice).gdRect, &overlap))
            choice = GetMaxDevice(area);
        bits = (**(**choice).gdPMap).pixelSize;
        current = GetDeviceList();
        do {
            if (!area || SectRect(area, &(**current).gdRect, &overlap)) {
                candidate = (**(**current).gdPMap).pixelSize;
                if ((candidate != 2 && candidate > bits) ||
                    (candidate == 1 && bits == 2)) {
                    bits = candidate;
                    choice = current;
                }
            }
            current = GetNextDevice(current);
        } while (current);
        if (bits == 2)
            bits = 1;
    }
    *depth = bits;
    *device = choice;
}

/* Item text attributes follow the data handle. A null item restores
   the graphics port or text style supplied by an earlier call. */
void SetItemPort(ItemHandle item, GrafPtr *saved)
{
    if (item) {
        GetPort(saved);
        while ((**item).parent)
            item = (**item).parent;
        SetPort((GrafPtr)(**item).data);
        if (colorDisplay)
            RGBBackColor(&displayColor);
    } else
        SetPort(*saved);
}

/* Save the current QuickDraw text settings before applying an item's
   style. Pass a null item to restore the saved settings. */
short UseItemStyle(ItemHandle item, ItemStyle *style)
{
    ItemStyle selected;

    if (item) {
        selected = (**item).attributes;
        style->font = qd.thePort->txFont;
        style->face = qd.thePort->txFace;
        style->mode = qd.thePort->txMode;
        style->size = qd.thePort->txSize;
        style->alignment = 0;
        style = &selected;
    }
    TextFont(style->font);
    TextFace(style->face);
    TextMode(style->mode);
    TextSize(style->size);
    return style->alignment;
}

/* Top-level items link backwards from the most recent child. */
ItemHandle FindAction(ItemAction action)
{
    ItemHandle item;

    item = (**displayRoot).child;
    while (item) {
        if ((**item).action == action)
            break;
        item = (**item).previous;
    }
    return item;
}

/* A full queue silently drops new requests. */
void QueueAction(ItemAction action)
{
    if (actionCount < maxActions)
        actionQueue[actionCount++] = action;
}

/* Notify and release the first top-level item with this action. */
void CloseAction(ItemAction action)
{
    ItemHandle item;
    ItemEvent event;

    item = (**displayRoot).child;
    while (item) {
        if ((**item).action == action) {
            event.kind = closeItem;
            event.detail.message = 0;
            (**item).handle(item, &event);
            DisposeItem(item);
            break;
        }
        item = (**item).previous;
    }
}

/* Event 1 delivers an action pointer to the root handler. Read
   the count each time in case that handler queues another action. */
void ProcessActions(void)
{
    short i;
    ItemAction *action;
    ItemEvent event;

    event.kind = openItem;
    action = actionQueue;
    i = 0;
    while (i++ < actionCount) {
        event.detail.message = (unsigned long)*action++;
        (**displayRoot).handle(displayRoot, &event);
    }
    actionCount = 0;
}

void ClearActions(void)
{
    actionCount = 0;
}

/* Clear all timer owners and record the current tick so the next check
   starts from a fresh clock reading. */
void ResetTimers(void)
{
    short i;

    for (i = 0; i < maxTimers; ++i) {
        timers[i].item = 0;
    }
    timerCount = 0;
    lastTick = TickCount();
}

/* A single item may occupy several timer slots. */
void StartTimer(ItemHandle item, unsigned long interval)
{
    short i;
    ItemTimer *timer;

    if (timerCount < maxTimers) {
        for (i = 0; i < maxTimers; ++i) {
            timer = &timers[i];
            if (!timer->item) {
                timerCount++;
                timer->elapsed = 0;
                timer->interval = interval;
                timer->item = item;
                break;
            }
        }
    }
}

/* Remove the first matching timer. DisposeItem removes them all. */
void StopTimer(ItemHandle item)
{
    short i;
    ItemTimer *timer;

    if (timerCount) {
        for (i = 0; i < maxTimers; ++i) {
            timer = &timers[i];
            if (timer->item == item) {
                timer->item = 0;
                timerCount--;
                break;
            }
        }
    }
}

/* An interval of zero runs on every pass. Other intervals count
   observations of a new tick, so a long pause adds just one step.
   Event 6 is delivered in the root window's graphics port. */
void CheckTimers(void)
{
    ItemEvent event;
    GrafPtr port;
    Boolean tick;
    short i;
    ItemTimer *timer;

    tick = false;
    if (timerCount) {
        GetPort(&port);
        SetPort((GrafPtr)(**displayRoot).data);
        event.kind = tickItem;
        event.detail.message = 0;
        if (lastTick < TickCount()) {
            lastTick = TickCount();
            tick = true;
        }
        i = maxTimers;
        timer = timers;
        while (i--) {
            if (timer->item && (tick || !timer->interval)) {
                ++timer->elapsed;
                if (timer->elapsed >= timer->interval) {
                    timer->elapsed = 0;
                    (**timer->item).handle(timer->item, &event);
                }
            }
            ++timer;
        }
        SetPort(port);
    }
}

/* Restart the timing reference without discarding active timers. */
void ResetTick(void)
{
    lastTick = TickCount();
}

/* Measure the text after replacing the selection with a character or
   the TextEdit scrap. The field, selection and scrap must fit Str255. */
short TextFits(char c, short paste, short width, TEHandle edit)
{
    short insertWidth;
    short selectedWidth;
    short currentWidth;
    Str255 insert;
    Str255 current;
    Str255 selected;
    Handle text;
    Handle scrap;
    short i;
    short j;
    short start;
    short end;

    currentWidth = 0;
    selectedWidth = 0;
    insertWidth = 0;
    insert[0] = 0;
    if (paste) {
        scrap = TEScrapHandle();
        /* Display reads the scrap length here. StringWidth below
           supplies the measurement used in the comparison. */
        i = TEGetScrapLen();
        HLock(scrap);
        GetIText(scrap, insert);
        HUnlock(scrap);
    } else {
        insert[0] = 1;
        insert[1] = c;
    }
    insertWidth = StringWidth(insert);

    current[0] = 0;
    text = (Handle)TEGetText(edit);
    HLock(text);
    GetIText(text, current);
    HUnlock(text);
    currentWidth = StringWidth(current);

    HLock((Handle)edit);
    selected[0] = 0;
    start = (**edit).selStart;
    end = (**edit).selEnd;
    if (end > start) {
        for (i = start + 1, j = 1; i <= end; ++i, ++j)
            selected[j] = current[i];
        selected[0] = end - start;
        selectedWidth = StringWidth(selected);
    } else
        selectedWidth = 0;
    HUnlock((Handle)edit);

    i = insertWidth + currentWidth - selectedWidth;
    if (i <= width)
        return true;
    return false;
}

/* The dialog owns one TextEdit session shared by all its fields. The
   text handle belongs to the item, so switching fields can replace the
   handle directly. Clipboard checks allow for the selected text. */
unsigned long EditField(ItemHandle item, ItemEvent *event)
{
    Rect bounds;
    char key;
    unsigned short selected, size;

    switch (event->kind) {
    case openItem:
        activeEdit = TENew(&qd.thePort->portRect, &qd.thePort->portRect);
        if (activeEdit) {
            DisposeHandle((**activeEdit).hText);
            (**activeEdit).hText = 0;
        }
        break;
    case tickItem:
        if (editingItem && !(**editingItem).suspendCount)
            TEIdle(activeEdit);
        break;
    case clickItem:
        if (item == editingItem) {
            TEClick(event->detail.where, (event->modifiers & shiftKey) != 0, activeEdit);
            return 1;
        }
        return 0;
    case keyItem:
        if (FrontWindow() != trailPort)
            return 1;
        if (item == editingItem) {
            if (!(**editingItem).suspendCount) {
                selected = (**activeEdit).selEnd - (**activeEdit).selStart;
                key = event->detail.message & charCodeMask;
                if (event->modifiers & cmdKey) {
                    if (key >= 'a' && key <= 'z')
                        key -= 'a' - 'A';
                    switch (key) {
                    case 'X':
                        TECut(activeEdit);
                        break;
                    case 'C':
                        TECopy(activeEdit);
                        break;
                    case 'V':
                        /* Pasting replaces the selection. Check the new length
                           before testing the text width in pixels. */
                        size = TEGetScrapLen();
                        if (size + (**activeEdit).teLength - selected <= activeDigits) {
                            if (limitEditWidth) {
                                if (TextFits(key, 1, editWidth, activeEdit))
                                    TEPaste(activeEdit);
                                else
                                    SysBeep(1);
                            } else
                                TEPaste(activeEdit);
                        } else
                            SysBeep(1);
                        break;
                    case '.':
                        if (activeCancel)
                            PressButton((**item).parent, activeCancel);
                        break;
                    default:
                        return 0;
                    }
                } else {
                    if (activeDigits < 1)
                        activeDigits = 10;
                    /* Escape and forward delete both act as backspace. */
                    if (key == 27 || key == 127)
                        key = 8;
                    if (key == 13 || key == 3) {
                        if (activeFields <= 1 && activeAccept)
                            PressButton((**item).parent, activeAccept);
                        else
                            NextField((**item).parent);
                    } else if ((key >= 28 && key <= 255) || key == 8) {
                        /* Left and right move the caret. Up and down
                           select the previous or next field. */
                        if (key == 28 || key == 29 || key == 8)
                            TEKey(key, activeEdit);
                        else if (key == 30)
                            PreviousField((**item).parent);
                        else if (key == 31)
                            NextField((**item).parent);
                        else if ((**activeEdit).teLength - selected < activeDigits) {
                            if (activeRestrictEntry) {
                                if (key >= '0' && key <= '9')
                                    TEKey(key, activeEdit);
                                else
                                    SysBeep(1);
                            } else if (limitEditWidth) {
                                if (TextFits(key, 0, editWidth, activeEdit))
                                    TEKey(key, activeEdit);
                                else
                                    SysBeep(1);
                            } else
                                TEKey(key, activeEdit);
                        } else
                            SysBeep(1);
                    }
                }
            }
        } else
            return 0;
        break;
    case drawItem:
        if (item != editingItem)
            return 0;
        bounds = (**qd.thePort->visRgn).rgnBBox;
        TEUpdate(&bounds, activeEdit);
        break;
    case closeItem:
        TEDispose(activeEdit);
        activeEdit = 0;
        break;
    case activateItem:
        if (item) {
            if (item != editingItem && !(**item).suspendCount) {
                if (editingItem && !(**editingItem).suspendCount)
                    TEDeactivate(activeEdit);
                /* Switch the shared TextEdit record to the new field's handle.
                   The old field keeps its text when it loses focus. */
                editingItem = item;
                bounds = (**editingItem).bounds;
                (**activeEdit).hText = (**editingItem).data;
                (**activeEdit).teLength = GetHandleSize((**activeEdit).hText);
                (**activeEdit).viewRect = bounds;
                UpdateEditText(item);
                /* Single-line fields scroll horizontally. */
                if (bounds.bottom - bounds.top < (**activeEdit).lineHeight * 3 / 2) {
                    bounds.right = 32767;
                    TEAutoView(true, activeEdit);
                }
                (**activeEdit).destRect = bounds;
                TECalText(activeEdit);
                TESetSelect(0, 0, activeEdit);
                TEActivate(activeEdit);
            }
        } else if (editingItem) {
            if (!(**editingItem).suspendCount)
                TEActivate(activeEdit);
        } else
            return 0;
        break;
    case deactivateItem:
        if (editingItem) {
            if (item) {
                if (item == editingItem) {
                    if (!(**editingItem).suspendCount)
                        TEDeactivate(activeEdit);
                    editingItem = 0;
                    return 1;
                }
            } else {
                if (!(**editingItem).suspendCount)
                    TEDeactivate(activeEdit);
                return 1;
            }
        }
        return 0;
    default:
        return 0;
    }
    return 1;
}

/* The child list starts at the last item in dialog order. Ignore
   the disabled bit when testing for an edit field. */
long FirstField(ItemHandle item)
{
    if (item) {
        item = (**item).child;
        while ((**item).previous)
            item = (**item).previous;
        while (item) {
            if (((**item).kind & 127) == 16) {
                SelectField(item, 0, 32767);
                return 1;
            }
            item = (**item).next;
        }
    }
    return 0;
}

/* The child link points to the end of the dialog. Walk back to the first
   editable item encountered and select all its text. */
long LastField(ItemHandle item)
{
    if (item) {
        item = (**item).child;
        while (item) {
            if (((**item).kind & 127) == 16) {
                SelectField(item, 0, 32767);
                return 1;
            }
            item = (**item).previous;
        }
    }
    return 0;
}

/* Move within the dialog that owns the active field. Wrap from its first
   editable field to its last. */
long PreviousField(ItemHandle item)
{
    if (item == (**editingItem).parent) {
        item = (**editingItem).previous;
        while (item) {
            if (((**item).kind & 127) == 16) {
                SelectField(item, 0, 32767);
                return 1;
            }
            item = (**item).previous;
        }
        return LastField((**editingItem).parent);
    }
    return 0;
}

/* Skip noneditable items and select the entire next field, wrapping to
   the first field in the same dialog. */
long NextField(ItemHandle item)
{
    if (item == (**editingItem).parent) {
        item = (**editingItem).next;
        while (item) {
            if (((**item).kind & 127) == 16) {
                SelectField(item, 0, 32767);
                return 1;
            }
            item = (**item).next;
        }
        return FirstField((**editingItem).parent);
    }
    return 0;
}

/* The first three quantities accept two digits, replacement parts
   one digit and food four. FieldNumber counts only editable items. */
/* Walk the dialog from the first child. Only editable items have a
   field number, independent of each item's position in the DITL. */
long FieldNumber(ItemHandle item)
{
    ItemHandle field;
    unsigned short index = 0;

    field = (**(**item).parent).child;
    while (field && (**field).previous)
        field = (**field).previous;
    while (field) {
        if (((**field).kind & 127) == 16) {
            ++index;
            if (field == item)
                return index;
        }
        field = (**field).next;
    }
    /* The caller supplies an editable child of this dialog. There is no
       separate return for a missing item in the shipped routine. */
}

void SelectField(ItemHandle item, short start, short end)
{
    ItemEvent event;

    event.kind = activateItem;
    if (EditField(item, &event))
        TESetSelect(start, end, activeEdit);
}

/* Only the active edit field has a TextEdit record to update. */
Boolean UpdateEditText(ItemHandle item)
{
    ItemStyle saved;
    FontInfo info;
    ItemStyle *style;

    if (item == editingItem) {
        UseItemStyle(editingItem, &saved);
        style = &(**item).attributes;
        (**activeEdit).txFont = style->font;
        (**activeEdit).txFace = style->face;
        (**activeEdit).txMode = style->mode;
        (**activeEdit).txSize = style->size;
        TESetJust(style->alignment, activeEdit);
        GetFontInfo(&info);
        (**activeEdit).lineHeight = info.ascent + info.descent + info.leading;
        (**activeEdit).fontAscent = info.ascent;
        UseItemStyle(0, &saved);
        TECalText(activeEdit);
        return true;
    }
    return false;
}

ItemHandle NewItem(void)
{
    ItemHandle item;

    item = (ItemHandle)NewHandleClear(sizeof(Item));
    return item;
}

/* Detach all timers for this item before unlinking it.
   The root has no parent or siblings to update. */
void DisposeItem(ItemHandle item)
{
    ItemTimer *timer;
    ItemHandle sibling;
    short i;

    if (item) {
        if (timerCount) {
            for (i = 0; i < maxTimers; ++i) {
                timer = &timers[i];
                if (timer->item == item) {
                    timer->item = 0;
                    --timerCount;
                }
            }
        }
        if (item != displayRoot) {
            sibling = (**item).next;
            if (sibling)
                (**sibling).previous = (**item).previous;
            else {
                sibling = (**item).parent;
                if (sibling)
                    (**sibling).child = (**item).previous;
            }
            sibling = (**item).previous;
            if (sibling)
                (**sibling).next = (**item).next;
        }
        DisposHandle((Handle)item);
    }
}

/* Nested suspensions share a count. Only the first one notifies the item
   and marks its bounds for redrawing. */
void SuspendItem(ItemHandle item)
{
    ItemEvent event;
    Rect bounds;

    if (item) {
        if (!(**item).suspendCount) {
            event.kind = suspendEvent;
            event.detail.message = 0;
            (**item).handle(item, &event);
            bounds = (**item).bounds;
            InvalRect(&bounds);
        }
        ++(**item).suspendCount;
    }
}

/* Keep the item suspended until every suspension has been released. The
   final release notifies it and requests a redraw. */
void ResumeItem(ItemHandle item)
{
    ItemEvent event;
    Rect bounds;

    if (item && (**item).suspendCount) {
        --(**item).suspendCount;
        if (!(**item).suspendCount) {
            event.kind = resumeEvent;
            event.detail.message = 0;
            (**item).handle(item, &event);
            bounds = (**item).bounds;
            InvalRect(&bounds);
        }
    }
}

/* Requires a non-null parent. Both CD callers pass index zero to
   append. A positive index counts back from the last child before
   inserting. The child inherits its parent's suspension and attributes. */
ItemHandle AddChild(ItemHandle item, short index)
{
    ItemHandle child;

    if (item && (child = NewItem())) {
        (**child).parent = item;
        (**child).suspendCount = (**item).suspendCount;
        (**child).attributes = (**item).attributes;
        if ((**item).child) {
            if (index) {
                item = (**item).child;
                while (index-- && (**item).previous)
                    item = (**item).previous;
                if (!(**item).previous) {
                    (**item).previous = child;
                    (**child).next = item;
                } else {
                    (**child).previous = (**item).previous;
                    (**child).next = item;
                    (**item).previous = child;
                    (**(**child).previous).next = child;
                }
            } else {
                (**child).previous = (**item).child;
                (**(**item).child).next = child;
                (**item).child = child;
            }
        } else
            (**item).child = child;
    }
    return child;
}

/* Send the event to every immediate child in reverse dialog order,
   including suspended items. */
void BroadcastToChildren(ItemHandle item, ItemEvent *event)
{
    if (item) {
        item = (**item).child;
        while (item) {
            (**item).handle(item, event);
            item = (**item).previous;
        }
    }
}

/* Pack the first nonzero response in the high word and the one-based
   child index in the low word. The list starts at the last child. */
unsigned long DispatchToChildren(ItemHandle item, ItemEvent *event)
{
    short index = 0;
    ItemHandle sibling;
    unsigned long result;

    if (item) {
        item = (**item).child;
        sibling = item;
        while (sibling) {
            index++;
            sibling = (**sibling).previous;
        }
        while (item) {
            if (!(**item).suspendCount) {
                result = (**item).handle(item, event);
                if (result)
                    return (result << 16) + index;
            }
            index--;
            item = (**item).previous;
        }
    }
    return 0;
}

/* Only the first eligible child under the point gets the event,
   even if that child's handler returns zero. */
unsigned long DispatchAtPoint(ItemHandle item, ItemEvent *event)
{
    short index = 0;
    ItemHandle sibling;
    unsigned long result;

    if (item) {
        item = (**item).child;
        sibling = item;
        while (sibling) {
            index++;
            sibling = (**sibling).previous;
        }
        while (item) {
            if (!(**item).suspendCount && PtInRect(event->detail.where, &(**item).bounds)) {
                result = (**item).handle(item, event);
                if (result)
                    return (result << 16) + index;
                break;
            }
            index--;
            item = (**item).previous;
        }
    }
    return 0;
}

/* Count only kind-4 items in reverse sibling order, starting at one.
   If no item matches, return an empty rectangle. */
Rect GetItemBounds(ItemHandle item, unsigned short index)
{
    ItemHandle child;
    long n = 0;
    Rect bounds;

    bounds.top = 0;
    bounds.bottom = 0;
    bounds.left = 0;
    bounds.right = 0;

    child = (**item).child;
    while (child) {
        if ((**child).kind == 4) {
            ++n;
            if (n == index) {
                bounds = (**child).bounds;
                return bounds;
            }
            child = (**child).previous;
        } else {
            child = (**child).previous;
        }
    }
    return bounds;
}

/* A zero mode installs the same bindings at both levels. A mode of
   -1 opens a nested dialog. Other modes edit only the active set.
   A -1 argument in any individual field leaves that field alone. */
void SetDialogKeys(ItemHandle item, short button, short accept, short cancel,
                   short restrictEntry, short digits, short fields, short mode)
{
    if (mode == 0) {
        ClearDialogKeys();
        if (item != (ItemHandle)-1)
            activeDialog = item;
        if (button != -1)
            activeButton = button;
        if (accept != -1)
            activeAccept = accept;
        if (cancel != -1)
            activeCancel = cancel;
        if (restrictEntry != -1)
            activeRestrictEntry = restrictEntry;
        if (digits != -1)
            activeDigits = digits;
        if (fields != -1)
            activeFields = fields;
    }
    if (mode == 0 || mode == -1)
        SaveDialogKeys();
    if (item != (ItemHandle)-1)
        activeDialog = item;
    if (button != -1)
        activeButton = button;
    if (accept != -1)
        activeAccept = accept;
    if (cancel != -1)
        activeCancel = cancel;
    if (restrictEntry != -1)
        activeRestrictEntry = restrictEntry;
    if (digits != -1)
        activeDigits = digits;
    if (fields != -1)
        activeFields = fields;
}

/* Preserve the original repeated clear of savedDigits. The
   saved restriction flag is untouched by this particular reset. */
void ClearDialogKeys(void)
{
    activeAccept = savedAccept = 0;
    activeCancel = savedCancel = 0;
    activeFields = savedFields = 0;
    activeRestrictEntry = savedDigits = 0;
    activeDigits = savedDigits = 0;
    activeButton = savedButton = 0;
    activeDialog = savedDialog = 0;
}

/* Keep one copy of the current dialog's shortcuts and input limits, then
   clear them for the dialog opening on top. */
void SaveDialogKeys(void)
{
    savedDialog = activeDialog;
    savedButton = activeButton;
    savedAccept = activeAccept;
    savedCancel = activeCancel;
    savedFields = activeFields;
    savedRestrictEntry = activeRestrictEntry;
    savedDigits = activeDigits;
    activeAccept = 0;
    activeCancel = 0;
    activeFields = 0;
    activeRestrictEntry = 0;
    activeDigits = 0;
    activeButton = 0;
    activeDialog = 0;
}

/* Give the underlying dialog its original button shortcuts, field count
   and typing limits. */
void RestoreDialogKeys(void)
{
    activeDialog = savedDialog;
    activeButton = savedButton;
    activeAccept = savedAccept;
    activeCancel = savedCancel;
    activeFields = savedFields;
    activeRestrictEntry = savedRestrictEntry;
    activeDigits = savedDigits;
}

/* The default frame is drawn only for a live, unsuspended child
   of the display root. Confine its border to the dialog rectangle. */
void FrameDefault(void)
{
    ItemHandle item;
    short active;
    RgnHandle saved, clip;
    Rect bounds;
    PenState pen;

    if (activeDialog) {
        active = false;
        item = (**displayRoot).child;
        while (item) {
            if (item == activeDialog) {
                if (!(**item).suspendCount)
                    active = true;
                break;
            }
            item = (**item).previous;
        }
        if (active && activeButton) {
            saved = NewRgn();
            clip = NewRgn();
            GetClip(saved);
            RectRgn(clip, &(**activeDialog).bounds);
            SetClip(clip);
            bounds = GetItemBounds(activeDialog, activeButton);
            GetPenState(&pen);
            PenSize(3, 3);
            InsetRect(&bounds, -4, -4);
            FrameRoundRect(&bounds, 16, 16);
            SetPenState(&pen);
            SetClip(saved);
            DisposeRgn(saved);
            DisposeRgn(clip);
        }
    }
}

/* A keyboard shortcut clicks one pixel inside the selected button. */
void PressButton(ItemHandle dialog, unsigned short index)
{
    ItemHandle item;
    short active;
    ItemEvent event;
    Rect bounds;
    Point point;

    active = false;
    item = (**displayRoot).child;
    while (item) {
        if (item == dialog) {
            if (!(**item).suspendCount)
                active = true;
            break;
        }
        item = (**item).previous;
    }
    if (active) {
        event.kind = clickItem;
        bounds = GetItemBounds(dialog, index);
        point.h = bounds.left + 1;
        point.v = bounds.top + 1;
        event.detail.where = point;
        event.modifiers = 0;
        DispatchAtPoint((**dialog).parent, &event);
    }
}

/* Index zero addresses the child itself. */
void SuspendChildren(ItemHandle item)
{
    if (item) {
        item = (**item).child;
        while (item) {
            SuspendIndexedItem(item, 0);
            item = (**item).previous;
        }
    }
}

/* Suspend from last to first and resume in the opposite order.
   The forward walks here and in UpdateChildren require a child. */
void ResumeChildren(ItemHandle item)
{
    if (item) {
        item = (**item).child;
        while ((**item).previous)
            item = (**item).previous;
        while (item) {
            ResumeIndexedItem(item, 0);
            item = (**item).next;
        }
    }
}

/* Visit children in dialog order, skipping suspended items. A null
   update rectangle requests a redraw of every active child. */
void UpdateChildren(ItemHandle item, ItemEvent *event, const Rect *area)
{
    if (item) {
        item = (**item).child;
        while ((**item).previous)
            item = (**item).previous;
        while (item) {
            if (!(**item).suspendCount) {
                if (area) {
                    if (RectsOverlap(&(**item).bounds, area))
                        (**item).handle(item, event);
                } else
                    (**item).handle(item, event);
            }
            item = (**item).next;
        }
    }
}

/* Save the sibling link before calling the close handler and
   removing the current child from the list. */
void CloseChildren(ItemHandle item)
{
    ItemEvent event;
    ItemHandle previous;

    if (item) {
        event.kind = closeItem;
        item = (**item).child;
        while (item) {
            previous = (**item).previous;
            (**item).handle(item, &event);
            DisposeItem(item);
            item = previous;
        }
    }
}

/* Display requires overlap on both axes. Touching edges alone do not count. */
Boolean RectsOverlap(const Rect *a, const Rect *b)
{
    if (a->left < b->right && b->left < a->right &&
        a->top < b->bottom && b->top < a->bottom)
        return true;
    return false;
}

unsigned long WindowItem(ItemHandle item, ItemEvent *event)
{
    unsigned long handled;
    ItemHandle child;
    WindowPtr window;
    ItemEvent edit;
    Rect area;
    GrafPtr previous;

    handled = true;
    GetPort(&previous);
    if ((**item).data)
        SetPort((GrafPtr)(**item).data);
    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            (**item).handle = WindowItem;
            window = (WindowPtr)event->detail.message;
            SetPort(window);
            (**item).data = (Handle)window;
            (**item).bounds = window->portRect;
            (**item).kind = -1;
            EditField(0, event);
            frameImages = OpenImages(128, 10128, 0, 4, displayDepth);
            StartTimer(item, 7);
        } else {
            /* Only one panel per action may be open. Search the existing
               children before allocating another. */
            child = (**item).child;
            while (child) {
                if ((**child).action == (ItemAction)event->detail.message)
                    break;
                child = (**child).previous;
            }
            if (!child) {
                SetRect(&area, 0, 0, 0, 0);
                ClipRect(&area);
                child = AddChild(item, 0);
                PanelItem(child, event);
                ClipRect(&qd.thePort->portRect);
            }
        }
        break;
    case tickItem:
        EditField(0, event);
        break;
    case clickItem:
        /* Children expect window coordinates. Restore the caller's
           screen coordinates before returning. */
        GlobalToLocal(&event->detail.where);
        DispatchAtPoint(item, event);
        LocalToGlobal(&event->detail.where);
        break;
    case keyItem:
        handled = DispatchToChildren(item, event);
        break;
    case drawItem:
        if (event->detail.where.h) {
            area = (**item).bounds;
            InvalRect(&area);
            SetImageDepth(frameImages, event->detail.where.h);
        }
        BeginUpdate((WindowPtr)(**item).data);
        EraseRect(&qd.thePort->portRect);
        area = (**qd.thePort->visRgn).rgnBBox;
        /* Each edge is a separate frame image. Paint only the edges
           touched by the update region. */
        if (area.top < 7)
            DrawImageAt(frameImages, 0, 7, 0, 0);
        if (area.left < 7)
            DrawImageAt(frameImages, 1, 0, 0, 0);
        if (area.bottom > 315)
            DrawImageAt(frameImages, 2, 7, 315, 0);
        if (area.right > 505)
            DrawImageAt(frameImages, 3, 505, 0, 0);
        UpdateChildren(item, event, &area);
        EndUpdate((WindowPtr)(**item).data);
        break;
    case closeItem:
        CloseChildren(item);
        EditField(0, event);
        StopTimer(item);
        DisposeImages(frameImages);
        CloseWindow((WindowPtr)(**item).data);
        break;
    case activateItem:
        edit.kind = activateItem;
        EditField(0, &edit);
        BroadcastToChildren(item, event);
        break;
    case deactivateItem:
        edit.kind = deactivateItem;
        EditField(0, &edit);
        BroadcastToChildren(item, event);
        break;
    default:
        handled = false;
    }
    SetPort(previous);
    return handled;
}

/* The low byte of a panel type selects its rectangle. The high byte
   is its stacking level. Panels only suspend siblings that overlap. */
unsigned long PanelItem(ItemHandle item, ItemEvent *event)
{
    ItemHandle sibling;
    ItemEvent closing;
    Rect bounds;

    switch (event->kind) {
    case openItem: {
        short dialog;
        long result;
        short level, otherLevel;
        Boolean covered, redraw;
        (**item).handle = PanelItem;
        (**item).action = (ItemAction)event->detail.message;
        redraw = true;
        covered = false;
        result = (**item).action(item, event);
        dialog = (short)result;
        (**item).bounds = displayPanels[(result >> 16) & 255];
        (**item).kind = (result >> 16);
        (**item).suspendCount = (**(**item).parent).suspendCount;
        level = ((**item).kind >> 8) & 255;
        /* The original sets up a close event here. The actual close
           goes through CloseAction, which only takes the action. */
        closing.kind = closeItem;
        sibling = (**(**item).parent).child;
        while (sibling) {
            ItemHandle next;
            /* Closing a sibling can remove it from this list. */
            next = (**sibling).previous;
            if (sibling != item && RectsOverlap(&(**item).bounds, &(**sibling).bounds)) {
                if (((**sibling).kind & 255) == ((**item).kind & 255))
                    redraw = false;
                otherLevel = ((**sibling).kind >> 8) & 255;
                /* Replace a panel at the same level and suspend any lower
                   panel that overlaps. A higher panel covers the new one. */
                if (level == otherLevel)
                    CloseAction((**sibling).action);
                else if (level > otherLevel)
                    SuspendItem(sibling);
                else
                    covered = true;
            }
            sibling = next;
        }
        if (covered)
            ++(**item).suspendCount;
        /* Now build the controls and call the action again. Even a panel
           without a dialog gets a nonzero data field on this second call. */
        if (dialog)
            ReadDialog(item, dialog);
        if (!(**item).data)
            (**item).data = (Handle)-1;
        (**item).action(item, event);
        BroadcastToChildren(item, event);
        if (!covered) {
            FirstField(item);
            bounds = (**item).bounds;
            if (redraw)
                InsetRect(&bounds, -2, -2);
            InvalRect(&bounds);
        }
        break;
    }
    case 6:
        (**item).action(item, event);
        break;
    case 2: {
        long hit;
        /* After a hit, the action receives the item number in h and
           the control's result in v in place of the mouse coordinates. */
        hit = DispatchAtPoint(item, event);
        event->detail.where.h = (short)hit;
        event->detail.where.v = (hit >> 16);
        if (event->detail.where.h)
            (**item).action(item, event);
        break;
    }
    case 3:
        if ((event->detail.message & charCodeMask) == 9 && NextField(item))
            return true;
        return DispatchToChildren(item, event);
    case 4: {
        RGBColor oldColor;
        PenState pen;
        bounds = (**item).bounds;
        InsetRect(&bounds, -2, -2);
        GetPenState(&pen);
        PenNormal();
        if (colorDisplay) {
            GetForeColor(&oldColor);
            RGBForeColor(&panelOrange);
            FrameRect(&bounds);
            RGBForeColor(&oldColor);
        } else {
            PenPat(&qd.gray);
            FrameRect(&bounds);
        }
        InsetRect(&bounds, 1, 1);
        PenPat(&qd.black);
        FrameRect(&bounds);
        InsetRect(&bounds, 1, 1);
        EraseRect(&bounds);
        bounds = (**qd.thePort->visRgn).rgnBBox;
        UpdateChildren(item, event, &bounds);
        SetPenState(&pen);
        FrameDefault();
        break;
    }
    case 5: {
        ItemHandle under;
        (**item).action(item, event);
        CloseChildren(item);
        /* Undo this panel's suspensions. Another overlapping panel may
           still be keeping the same child inactive. */
        under = (**(**item).parent).child;
        while (under) {
            if (under != item && (**under).suspendCount &&
                (((**item).kind >> 8) & 255) > (((**under).kind >> 8) & 255) &&
                RectsOverlap(&(**item).bounds, &(**under).bounds)) {
                ResumeItem(under);
                if (((**under).kind & 255) != ((**item).kind & 255) && !(**under).suspendCount) {
                    bounds = (**under).bounds;
                    InsetRect(&bounds, -2, -2);
                    InvalRect(&bounds);
                }
            }
            under = (**under).previous;
        }
        break;
    }
    case 7:
        BroadcastToChildren(item, event);
        break;
    case 8:
        BroadcastToChildren(item, event);
        break;
    case 9:
        SuspendChildren(item);
        break;
    case 10:
        ResumeChildren(item);
        break;
    default:
        return false;
    }
    return true;
}

unsigned long ControlItem(ItemHandle item, ItemEvent *event)
{
    ControlHandle control;
    long result;
    ItemStyle saved;

    control = (ControlHandle)(**item).data;
    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            Rect bounds;

            UseItemStyle(item, &saved);
            HLock((Handle)item);
            if (((**item).kind & 3) == 3) {
                bounds = (**item).bounds;
                control = GetNewControl(event->detail.where.h, qd.thePort);
                MoveControl(control, bounds.left, bounds.top);
                SizeControl(control, bounds.right - bounds.left, bounds.bottom - bounds.top);
            } else
                control = NewControl(qd.thePort, &(**item).bounds,
                                     (StringPtr)event->detail.message, true,
                                     0, 0, 1, (**item).kind & 3, 0);
            (**item).data = (Handle)control;
            HUnlock((Handle)item);
            UseItemStyle(0, &saved);
        } else if ((**item).action)
            SetCtlAction(control, (ProcPtr)ControlAction);
        break;
    case clickItem:
        if ((**item).kind >= 0) {
            ControlHandle hit;

            trackedPart = FindControl(event->detail.where, qd.thePort, &hit);
            UseItemStyle(item, &saved);
            trackedItem = item;
            if (trackedPart == inThumb)
                result = TrackControl(control, event->detail.where, 0);
            else
                result = TrackControl(control, event->detail.where, (ProcPtr)-1);
            if (result && ((**item).kind & 3) == 1)
                SetCtlValue(control, GetCtlValue(control) ^ 1);
            UseItemStyle(0, &saved);
            return result;
        }
        return 0;
    case keyItem:
        return 0;
    case drawItem:
        UseItemStyle(item, &saved);
        if (!(**item).suspendCount)
            Draw1Control(control);
        UseItemStyle(0, &saved);
        break;
    case closeItem:
        if ((**item).suspendCount) {
            RgnHandle empty, old;
            WindowPeek window;

            /* Keep disposing a hidden control from invalidating
               the visible window. */
            window = (WindowPeek)qd.thePort;
            old = window->updateRgn;
            empty = NewRgn();
            window->updateRgn = empty;
            DisposeControl(control);
            window->updateRgn = old;
            DisposeRgn(empty);
        } else
            DisposeControl(control);
        (**item).data = 0;
        break;
    case tickItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* A scrollbar may repeat its action while the mouse is held. Pass
   the part first pressed and the current part to the item action. */
pascal void ControlAction(ControlHandle control, short part)
{
#pragma unused(control)
    ItemEvent event;

    CheckTimers();
    if ((**trackedItem).action) {
        event.kind = clickItem;
        event.detail.where.v = trackedPart;
        event.detail.where.h = part;
        (**trackedItem).action(trackedItem, &event);
    }
}

/* Mouse hits first activate the edit field. A field-specific action
   can veto a keystroke before it reaches TextEdit. A field without
   a live TextEdit session draws its own copy of the text. */
unsigned long EditItem(ItemHandle item, ItemEvent *event)
{
    PenState pen;
    ItemStyle saved;
    Handle text;
    ItemEvent edit;
    Rect bounds;

    text = (**item).data;
    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            HLock((Handle)item);
            /* Store just the characters. The handle size supplies the length
               when the inactive field is drawn with TextBox. */
            PtrToHand((Ptr)event->detail.message + 1, &text,
                      *(Ptr)event->detail.message & 255);
            (**item).data = text;
            HUnlock((Handle)item);
        }
        break;
    case clickItem:
        edit.kind = activateItem;
        EditField(item, &edit);
        EditField(item, event);
        break;
    case keyItem:
        if ((**item).action && !(**item).action(item, event))
            return 0;
        return EditField(item, event);
    case drawItem:
        bounds = (**item).bounds;
        InsetRect(&bounds, -4, -3);
        GetPenState(&pen);
        PenNormal();
        FrameRect(&bounds);
        InsetRect(&bounds, 4, 3);
        EraseRect(&bounds);
        edit.kind = drawItem;
        if (!EditField(item, &edit) && text) {
            HLock(text);
            TextBox(*text, GetHandleSize(text), &bounds, UseItemStyle(item, &saved));
            UseItemStyle(0, &saved);
            HUnlock(text);
        }
        SetPenState(&pen);
        break;
    case closeItem:
        edit.kind = deactivateItem;
        EditField(item, &edit);
        if (text)
            DisposeHandle(text);
        (**item).data = 0;
        break;
    case tickItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* Draw the outline with the supplied pen pattern and then restore
   the caller's pen. This item does not own the pattern. */
unsigned long PatternItem(ItemHandle item, ItemEvent *event)
{
    Rect bounds;
    PenState saved;

    switch (event->kind) {
    case openItem:
        if (!(**item).data)
            (**item).data = (Handle)event->detail.message;
        break;
    case clickItem:
        return PictureClick(item, 0);
    case keyItem:
        return 0;
    case drawItem:
        bounds = (**item).bounds;
        GetPenState(&saved);
        PenNormal();
        PenPat(&((Pattern *)(**item).data)[0]);
        FrameRect(&bounds);
        SetPenState(&saved);
        break;
    case closeItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* A monochrome ICON is 32 rows of four bytes. A color icon needs
   explicit disposal. The monochrome resource stays with the system. */
unsigned long IconItem(ItemHandle item, ItemEvent *event)
{
    Handle image;
    long size;
    Rect bounds;

    image = (**item).data;
    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            if (displayDepth > 1) {
                image = (Handle)GetCIcon(event->detail.where.h);
                if (!image)
                    image = GetIcon(event->detail.where.h);
            } else
                image = GetIcon(event->detail.where.h);
            (**item).data = image;
        }
        break;
    case clickItem:
        return PictureClick(item, 0);
    case keyItem:
        return 0;
    case drawItem:
        bounds = (**item).bounds;
        if (image) {
            size = GetHandleSize(image);
            if (size > 0) {
                /* A color display can still be showing the monochrome fallback.
                   Use the resource size to choose the matching drawing routine. */
                if (size == 128)
                    PlotIcon(&bounds, image);
                else
                    PlotCIcon(&bounds, (CIconHandle)image);
            }
        }
        break;
    case closeItem:
        if (image) {
            size = GetHandleSize(image);
            if (size != 128)
                DisposeCIcon((CIconHandle)image);
        }
        (**item).data = 0;
        break;
    case tickItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* Keep the first frame in memory while the item is active. Suspension
   lets the Memory Manager reclaim it until the item resumes. */
unsigned long DisplayPicture(ItemHandle item, ItemEvent *event)
{
    ImageListHandle images;
    ImageList *spec;

    images = (ImageListHandle)(**item).data;
    switch (event->kind) {
    case openItem:
        if (!images) {
            spec = (ImageList *)event->detail.message;
            if (spec) {
                images = OpenImages(spec->monoID, spec->colorID, spec->first, spec->count, spec->depth);
                (**item).data = (Handle)images;
                KeepImages(images, 0, 1);
            }
        }
        break;
    case clickItem:
        return PictureClick(item, 0);
    case drawItem:
        if (images) {
            if (event->detail.where.h)
                SetImageDepth(images, event->detail.where.h);
            DrawImageAt(images, 0, (**item).bounds.left, (**item).bounds.top, srcCopy);
        }
        break;
    case closeItem:
        if (images)
            DisposeImages(images);
        break;
    case suspendEvent:
        if (images)
            PurgeImages(images, 0, 1);
        break;
    case resumeEvent:
        if (images)
            KeepImages(images, 0, 1);
        break;
    default:
        return 0;
    }
    return 1;
}

/* A one-column list reserves a strip for the vertical scrollbar.
   Report a one-based row, positive on double click and negative
   on single click. */
unsigned long WagonList(ItemHandle item, ItemEvent *event)
{
    Cell clicked, first;
    Rect cells, view;
    Point size;
    FontInfo font;
    Rect bounds;
    ItemStyle saved;
    long result;
    ListHandle list;

    result = 1;
    UseItemStyle(item, &saved);
    list = (ListHandle)(**item).data;
    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            cells.left = cells.bottom = 0;
            cells.top = 0;
            cells.right = 1;
            GetFontInfo(&font);
            size.v = font.ascent + font.descent + font.leading;
            view = (**item).bounds;
            /* Fit whole rows between two one-pixel borders. Leave the
               rightmost strip for the vertical scrollbar. */
            view.bottom -= (view.bottom - view.top) % size.v - 2;
            (**item).bounds = view;
            view.right -= 15;
            InsetRect(&view, 1, 1);
            size.h = view.right - view.left;
            list = LNew(&view, &cells, size, event->detail.where.v, qd.thePort,
                        false, false, false, true);
            (**item).data = (Handle)list;
            (**list).selFlags = event->detail.where.h;
            first.h = first.v = 0;
            LSetSelect(true, first, list);
        } else
            LDoDraw(true, list);
        break;
    case clickItem:
        /* Send the one-based row number back to the panel. Its sign
           distinguishes a single click from a double click. */
        result = -1;
        if (list) {
            if (LClick(event->detail.where, event->modifiers, list))
                result = 1;
            clicked = LLastClick(list);
            result *= clicked.v + 1;
        }
        break;
    case keyItem:
        result = 0;
        break;
    case drawItem:
        bounds = (**item).bounds;
        FrameRect(&bounds);
        bounds.right -= 16;
        MoveTo(bounds.right, bounds.top);
        LineTo(bounds.right, bounds.bottom - 1);
        if (list)
            LUpdate(qd.thePort->visRgn, list);
        break;
    case closeItem:
        if (list)
            LDispose(list);
        break;
    case activateItem:
        if (list)
            LActivate(true, list);
        break;
    case deactivateItem:
        if (list)
            LActivate(false, list);
        bounds = (**item).bounds;
        bounds.left = bounds.right - 16;
        FrameRect(&bounds);
        break;
    default:
        result = 0;
    }
    UseItemStyle(0, &saved);
    return result;
}

/* A PICT handle can be purged between draws. Reload it before
   drawing into the item's rectangle. */
unsigned long PictureItem(ItemHandle item, ItemEvent *event)
{
    Rect bounds;
    PicHandle picture;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            picture = GetPicture(event->detail.where.h);
            (**item).data = (Handle)picture;
        }
        break;
    case clickItem:
        return PictureClick(item, 0);
    case keyItem:
        return 0;
    case drawItem:
        bounds = (**item).bounds;
        picture = (PicHandle)(**item).data;
        if (picture) {
            LoadResource((Handle)picture);
            DrawPicture(picture, &bounds);
        }
        break;
    case closeItem:
        (**item).data = 0;
        break;
    case tickItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* A group starts with its first button selected. Walk the children
   in dialog order so only the clicked button retains a check. */
unsigned long RadioUPanel(ItemHandle item, ItemEvent *event)
{
    ItemHandle button;
    long i;
    short selected;
    Rect area;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            if (event->detail.where.h)
                ReadDialog(item, event->detail.where.h);
        } else {
            BroadcastToChildren(item, event);
            button = FindItem(item, 1);
            SetCtlValue((ControlHandle)(**button).data, 1);
        }
        break;
    case clickItem:
        selected = DispatchAtPoint(item, event);
        if (selected) {
            /* The child link may point into the middle of the group.
               Start at the head so the count matches DispatchAtPoint. */
            button = (**item).child;
            while ((**button).previous)
                button = (**button).previous;
            i = 1;
            while (button) {
                if (i == selected)
                    SetCtlValue((ControlHandle)(**button).data, 1);
                else
                    SetCtlValue((ControlHandle)(**button).data, 0);
                button = (**button).next;
                i++;
            }
        }
        return selected;
    case keyItem:
        return 0;
    case drawItem:
        area = (**qd.thePort->visRgn).rgnBBox;
        UpdateChildren(item, event, &area);
        break;
    case closeItem:
        CloseChildren(item);
        break;
    case suspendEvent:
        SuspendChildren(item);
        break;
    case resumeEvent:
        ResumeChildren(item);
        break;
    default:
        return 0;
    }
    return 1;
}

/* Static text is copied out of the DITL and has its ^0 through ^3
   substitutions applied once when installed. */
unsigned long LabelItem(ItemHandle item, ItemEvent *event)
{
    Handle text;
    Rect bounds;
    ItemStyle saved;

    text = (**item).data;
    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            HLock((Handle)item);
            PtrToHand((Ptr)event->detail.message + 1, &text,
                      *(Ptr)event->detail.message & 255);
            ReplaceParameters(text);
            (**item).data = text;
            HUnlock((Handle)item);
        }
        break;
    case clickItem:
        return PictureClick(item, 0);
    case keyItem:
        return 0;
    case drawItem:
        bounds = (**item).bounds;
        if (text) {
            HLock(text);
            TextBox(*text, GetHandleSize(text), &bounds, UseItemStyle(item, &saved));
            UseItemStyle(0, &saved);
            HUnlock(text);
        }
        break;
    case closeItem:
        if (text)
            DisposeHandle(text);
        (**item).data = 0;
        break;
    case tickItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* Blank user items accept mouse hits but do not draw, allocate or
   dispose anything. */
unsigned long UserItem(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        break;
    case clickItem:
        return PictureClick(item, 0);
    case keyItem:
        return 0;
    case drawItem:
    case closeItem:
    case tickItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* DITL begins with the last zero-based item index. Each record has
   a handle slot, a rectangle, a type and an even-sized Pascal field.
   The high bit of the signed type disables the item. */
long ReadDialog(ItemHandle parent, short id)
{
    Handle list;
    ItemEvent event;
    Rect bounds;
    long error;
    short count, kind;
    unsigned char length;
    Ptr data;
    ItemHandle item;

    error = 0;
    list = GetResource('DITL', id);
    if (list) {
        HLock(list);
        data = *list;
        count = *(short *)data + 1;
        data += 2;
        while (count-- && !error) {
            item = AddChild(parent, 0);
            if (item) {
                /* Skip the reserved handle. Translate this item's rectangle
                   from dialog coordinates into the parent window. */
                data += sizeof(Handle);
                bounds = *(Rect *)data;
                OffsetRect(&bounds, (**parent).bounds.left, (**parent).bounds.top);
                (**item).bounds = bounds;
                data += sizeof(Rect);
                kind = *data;
                (**item).kind = kind;
                data += sizeof(char);
                length = *data;
                event.kind = openItem;
                /* Ignore the high bit when selecting a handler. Text items
                   receive the Pascal string, resource items the ID after its length. */
                switch (kind & 127) {
                case 0:
                    (**item).handle = UserItem;
                    UserItem(item, &event);
                    break;
                case 4:
                case 5:
                case 6:
                    (**item).handle = ControlItem;
                    event.detail.message = (unsigned long)data;
                    ControlItem(item, &event);
                    break;
                case 7:
                    (**item).handle = ControlItem;
                    event.detail.where.h = *(short *)(data + 1);
                    if (!CustomControl(item, &event))
                        ControlItem(item, &event);
                    break;
                case 8:
                    (**item).handle = LabelItem;
                    event.detail.message = (unsigned long)data;
                    LabelItem(item, &event);
                    break;
                case 16:
                    (**item).handle = EditItem;
                    event.detail.message = (unsigned long)data;
                    EditItem(item, &event);
                    break;
                case 32:
                    (**item).handle = IconItem;
                    event.detail.where.h = *(short *)(data + 1);
                    IconItem(item, &event);
                    break;
                case 64:
                    (**item).handle = PictureItem;
                    event.detail.where.h = *(short *)(data + 1);
                    PictureItem(item, &event);
                    break;
                default:
                    error = -1;
                }
                data += length + 1;
                if (length % 2)
                    ++data;
            } else {
                error = MemError();
                break;
            }
        }
        HUnlock(list);
        HPurge(list);
    } else
        error = ResError();
    return error;
}

/* Replace the handle contents. Only static text expands parameters.
   An edit field instead ends the current TextEdit session. */
void SetItemCharacters(ItemHandle item, short index, Ptr text, long length)
{
    ItemEvent event;
    Rect bounds;
    GrafPtr port;
    short kind;

    item = FindItem(item, index);
    if (item) {
        kind = (**item).kind & 127;
        if (kind == 8 || kind == 16) {
            GetPort(&port);
            if (kind == 16) {
                event.kind = deactivateItem;
                EditField(item, &event);
            }
            PtrToXHand(text, (**item).data, length);
            if (kind == 8)
                ReplaceParameters((**item).data);
            if (!(**item).suspendCount) {
                bounds = (**item).bounds;
                InvalRect(&bounds);
            }
            SetPort(port);
        }
    }
}

/* ToolEqu.a identifies DAStrings at 0x0aa0 as the four ParamText handles.
   Expand ^0 through ^3, passing Munger the text after the Pascal
   length byte. Repeat until a full pass makes no replacements. */
void ReplaceParameters(Handle text)
{
    Handle *parameter;
    char tag[2];
    Boolean changed;

    tag[0] = '^';
    do {
        changed = false;
        tag[1] = '0';
        parameter = (Handle *)0x0aa0;
        do {
            HLock(*parameter);
            if (Munger(text, 0, tag, 2, **parameter + 1, GetHandleSize(*parameter) - 1) >= 0)
                changed = true;
            HUnlock(*parameter);
            ++parameter;
            ++tag[1];
        } while (tag[1] != '4');
    } while (changed);
}

/* Index zero selects the supplied item. Positive indices require a child.
   Walk to the head of the sibling list before counting forward. */
ItemHandle FindItem(ItemHandle item, short index)
{
    if (item && index) {
        item = (**item).child;
        while ((**item).previous)
            item = (**item).previous;
        while (--index && item)
            item = (**item).next;
    }
    return item;
}

/* Notify the new handler immediately. The sentinel marks an item
   that has received its first event without allocating private data. */
void SetDPItem(ItemHandle item, short index, ItemAction handler, unsigned long message)
{
    ItemEvent event;
    GrafPtr port;

    item = FindItem(item, index);
    if (item && ((**item).kind & 127) == 0) {
        SetItemPort(item, &port);
        (**item).handle = handler;
        event.kind = openItem;
        event.detail.message = message;
        (**item).handle(item, &event);
        if (!(**item).data)
            (**item).data = (Handle)-1;
        SetItemPort(0, &port);
    }
}

void SuspendIndexedItem(ItemHandle item, short index)
{
    SuspendItem(FindItem(item, index));
}

void ResumeIndexedItem(ItemHandle item, short index)
{
    ResumeItem(FindItem(item, index));
}

/* Enabled items count the hit only if the mouse is still within
   their rectangle when the button is released. */
Boolean PictureClick(ItemHandle item, short index)
{
    Point mouse;
    /* The CD clears D7 at 3448 before FindItem, then returns both
       results directly. The intended use of this local is unknown. */
    Boolean hit = false;

    item = FindItem(item, index);
    if ((**item).kind >= 0) {
        while (StillDown())
            ;
        GetMouse(&mouse);
        return PtInRect(mouse, &(**item).bounds);
    }
    return false;
}

void SetItemAction(ItemHandle item, short index, ItemAction action)
{
    item = FindItem(item, index);
    if (item)
        (**item).action = action;
}

/* Replace the item's image list with a single frame. Active items can
   draw it immediately or wait for the next update. */
void SetItemPicture(ItemHandle item, short index, short monoID, short colorID,
                    short frame, short depth, Boolean now)
{
    ImageListHandle images;
    Rect area;

    item = FindItem(item, index);
    if (item) {
        if ((**item).data && (**item).data != (Handle)-1)
            DisposeImages((ImageListHandle)(**item).data);
        images = OpenImages(monoID, colorID, frame, 1, depth);
        (**item).data = (Handle)images;
        KeepImages(images, 0, 1);
        if (!(**item).suspendCount) {
            if (now)
                DrawImageAt(images, 0, (**item).bounds.left, (**item).bounds.top, srcCopy);
            else {
                area = (**item).bounds;
                InvalRect(&area);
            }
        }
    }
}

/* Copy at most 255 bytes from a static or editable text item.
   Other kinds leave the caller's Pascal string alone. */
void ItemText(ItemHandle item, short index, Str255 text)
{
    short kind;
    long size;

    item = FindItem(item, index);
    if (item) {
        kind = (**item).kind & 127;
        if (kind == statText || kind == editText) {
            size = GetHandleSize((**item).data);
            if (size > 255)
                size = 255;
            *text++ = size;
            BlockMove(*(**item).data, text, size);
        }
    }
}

void SetItemText(ItemHandle item, short index, Str255 text)
{
    SetItemCharacters(item, index, (Ptr)text + 1, text[0]);
}

/* Only editable text accepts a selection. Switch to the field's graphics
   port while changing the highlighted range. */
void SelectItemText(ItemHandle item, short index, short start, short end)
{
    GrafPtr port;
    short kind;

    item = FindItem(item, index);
    if (item) {
        kind = (**item).kind & 127;
        if (kind == 16) {
            SetItemPort(item, &port);
            SelectField(item, start, end);
            SetItemPort(0, &port);
        }
    }
}

/* Refresh editable text when its style changes. Mark the affected area
   for repainting only while the item is active. */
void ApplyItemStyle(ItemHandle item, short index, const ItemStyle *style)
{
    Rect bounds;

    item = FindItem(item, index);
    if (item) {
        (**item).attributes = *style;
        if (((**item).kind & 127) == editText)
            UpdateEditText(item);
        if (!(**item).suspendCount) {
            bounds = (**item).bounds;
            InvalRect(&bounds);
        }
    }
}

void SetItemFace(ItemHandle item, short index, short value)
{
    item = FindItem(item, index);
    if (item && (**item).attributes.face != value) {
        (**item).attributes.face = value;
        ApplyItemStyle(item, 0, &(**item).attributes);
    }
}

void SetItemSize(ItemHandle item, short index, short value)
{
    item = FindItem(item, index);
    if (item && (**item).attributes.size != value) {
        (**item).attributes.size = value;
        ApplyItemStyle(item, 0, &(**item).attributes);
    }
}

void SetItemAlignment(ItemHandle item, short index, short value)
{
    item = FindItem(item, index);
    if (item && (**item).attributes.alignment != value) {
        (**item).attributes.alignment = value;
        ApplyItemStyle(item, 0, &(**item).attributes);
    }
}

/* The list header already includes one frame slot. Allocate the
   remaining slots and limit the decoded images to eight bits per pixel. */
ImageListHandle OpenImages(short monoID, short colorID, short first, short count, short depth)
{
    ImageList *images;
    ImageListHandle list;

    list = (ImageListHandle)NewHandleClear(sizeof(ImageList) + (count - 1) * sizeof(Image));
    if (list) {
        images = *list;
        images->monoID = monoID;
        images->colorID = colorID;
        images->first = first;
        images->count = count;
        if (depth > 8)
            images->depth = 8;
        else
            images->depth = depth;
        PrepareImages(list);
    }
    return list;
}

/* A zero-sized destination requests the image's native size.
   Leave pixels that were already locked in their original state. */
void DrawImage(ImageListHandle list, short index, const Rect *area, short mode)
{
    Boolean locked = false;
    Handle data;
    Image *image;
    PixMapHandle map;
    Rect dest;
    RGBColor background, foreground;

    if ((**list).depth) {
        data = (**list).images[index].data;
        if (data && StripAddress(*data))
            locked = (HGetState(data) & (signed char)0x80) != 0;
        if (!locked)
            LockImages(list, index, 1, false);
        HLock((Handle)list);
        image = &(**list).images[index];
        dest = *area;
        if (dest.right <= dest.left)
            dest.right = dest.left + (image->bounds.right - image->bounds.left);
        if (dest.bottom <= dest.top)
            dest.bottom = dest.top + (image->bounds.bottom - image->bounds.top);
        if (image->rowBytes < 0) {
            GetBackColor(&background);
            GetForeColor(&foreground);
            BackColor(whiteColor);
            ForeColor(blackColor);
            map = image->map;
            HLock((Handle)map);
            CopyBits((BitMap *)&(**map).baseAddr, &qd.thePort->portBits, &(**map).bounds, &dest, mode, 0);
            HUnlock((Handle)map);
            RGBBackColor(&background);
            RGBForeColor(&foreground);
        } else
            CopyBits((BitMap *)&image->map, &qd.thePort->portBits, &image->bounds, &dest, mode, 0);
        HUnlock((Handle)list);
        if (!locked)
            UnlockImages(list, index, 1);
    }
}

void DrawImageAt(ImageListHandle list, short index, short left, short top, short mode)
{
    Rect area;

    area.left = left;
    area.top = top;
    area.right = area.bottom = 0;
    DrawImage(list, index, &area, mode);
}

/* Lock the pixel handles before copying the frame descriptors. The
   animator uses the original pixels through those descriptors. */
void LoadFrames(ImageListHandle list, SpriteFrame *frames, short start, short count, Boolean high)
{
    Image *image;

    if ((**list).depth) {
        LockImages(list, start, count, high);
        image = &(**list).images[start];
        while (count--) {
            *frames++ = *(SpriteFrame *)&image->map;
            ++image;
        }
    }
}

/* Depths above eight use the same eight-bit artwork. Rebuild the maps
   only when the effective depth changes. */
void SetImageDepth(ImageListHandle list, short requested)
{
    short depth;

    if (requested > 8)
        depth = 8;
    else
        depth = requested;
    if (depth != (**list).depth) {
        ReleaseImageMaps(list);
        (**list).depth = depth;
        PrepareImages(list);
    }
}

/* Release the maps before freeing the pixel handles. Lock the list so
   its entries stay in place while the handles are disposed. */
void DisposeImages(ImageListHandle list)
{
    Image *image;
    short count;

    ReleaseImageMaps(list);
    HLock((Handle)list);
    image = (**list).images;
    count = (**list).count;
    while (count--) {
        DisposeHandle(image->data);
        image++;
    }
    HUnlock((Handle)list);
    DisposeHandle((Handle)list);
}

/* Prepare frame zero first because every other color frame shares its
   palette. */
void PrepareImages(ImageListHandle list)
{
    short index, count;

    index = 0;
    count = (**list).count;
    while (count) {
        PrepareImage(list, index++);
        --count;
    }
}

/* Reverse each scan line. When a monochrome row ends partway through
   a byte, shift the reflected samples to the left edge of the row. */
void ReflectRows(unsigned char *pixels, long stride, long height, long depth, long width)
{
    long i, remainder, bytes, skip;
    unsigned char *scratch, *row;
    long j;
    unsigned char value, carry;
    long shift;
    unsigned char masks[8];

    /* Keep the leading bits that spill into the previous byte. */
    masks[7] = 0xfe;
    masks[6] = 0xfc;
    masks[5] = 0xf8;
    masks[4] = 0xf0;
    masks[3] = 0xe0;
    masks[2] = 0xc0;
    masks[1] = 0x80;
    masks[0] = 0;
    scratch = (unsigned char *)*imageBuffer;
    /* Build the monochrome lookup once, on the first reflected image. */
    if (depth == 1 && !(reverseBits[1] | reverseBits[2])) {
        for (i = 0; i < 256; ++i) {
            value = i;
            reverseBits[i] = ((value & 1) << 7) | ((value & 2) << 5) |
                             ((value & 4) << 3) | ((value & 8) << 1) |
                             ((value & 16) >> 1) | ((value & 32) >> 3) |
                             ((value & 64) >> 5) | ((value & 128) >> 7);
        }
    }

    if (depth == 1) {
        remainder = width % 8;
        if (remainder)
            shift = 8 - remainder;
        /* MPW C 3.2.4 keeps the stride in its argument slot when
           its address is taken. A plain assignment puts it in D6
           and spills the carry used to join adjacent bytes. */
        bytes = *(&stride);
        skip = 1;
        if ((width + 7) / 8 != stride) {
            /* The last byte is word-alignment padding. */
            --bytes;
            ++skip;
        }
    }
    for (i = 0; i < height; ++i) {
        row = pixels + i * stride;
        for (j = 0; j < stride; ++j)
            scratch[j] = row[j];
        if (depth == 1) {
            /* Reverse the bytes and then the bits within each byte. */
            for (j = 0; j < bytes; ++j)
                row[j] = reverseBits[scratch[stride - j - skip]];
            if (remainder) {
                carry = 0;
                for (j = bytes - 1; j >= 0; --j) {
                    value = row[j];
                    row[j] = (value << shift) | carry;
                    carry = (value & masks[shift]) >> (8 - shift);
                }
            }
        } else {
            for (j = 0; j < stride; ++j)
                row[j] = scratch[stride - j - 1];
        }
    }
}

/* Free image zero last so the shared color table stays available. */
void ReleaseImageMaps(ImageListHandle list)
{
    short index;

    index = (**list).count;
    while (index--)
        ReleaseImageMap(list, index);
}

/* A purged handle retains its master pointer. Rebuild its image,
   retaining the old purge flag and sharing image zero's palette. */
void PrepareImage(ImageListHandle list, short index)
{
    short count;
    Image *image;
    ImageList *images;
    Handle data;
    CTabHandle table;
    PixMapHandle map;
    Boolean purge = true;

    if ((**list).depth) {
        image = &(**list).images[index];
        data = image->data;
        if (data) {
            if (StripAddress(*data))
                return;
            ReleaseImageMap(list, index);
            purge = (HGetState(data) & 64) != 0;
            DisposeHandle(data);
        }
        /* Lock the list before decoding. Memory allocation may move
           handles, so fetch the image address again after locking. */
        MoveHHi((Handle)list);
        HLock((Handle)list);
        images = *list;
        image = &images->images[index];
        if (images->depth == 1) {
            ImagToBitMap(images->monoID, images->first + index, (SpriteFrame *)&image->map, images->depth, true);
            image->data = (Handle)image->map;
            image->map = 0;
        } else {
            ImagToBitMap(images->colorID, images->first + index, (SpriteFrame *)&image->map, images->depth, true);
            map = image->map;
            image->data = (Handle)(**map).baseAddr;
            (**map).baseAddr = 0;
            table = (**map).pmTable;
            if (index) {
                (**map).pmTable = (**images->images[0].map).pmTable;
                DisposeCTable(table);
            } else {
                /* Replacing image zero changes the shared palette. Repoint every
                   loaded color map before returning to the requested image. */
                count = images->count;
                image = &images->images[1];
                while (--count) {
                    if (image->map)
                        (**image->map).pmTable = table;
                    ++image;
                }
                image = &images->images[index];
            }
        }
        if (purge && image->data && *image->data)
            HPurge(image->data);
        HUnlock((Handle)list);
    }
}

/* Color maps share image zero's color table. Give each other map
   its own copy before DisposePixMap releases the table. */
void ReleaseImageMap(ImageListHandle list, short index)
{
    Image *image;
    PixMapHandle map;
    Handle data;
    CTabHandle table;

    if ((**list).depth) {
        image = &(**list).images[index];
        data = image->data;
        if (image->rowBytes < 0) {
            map = image->map;
            if (map) {
                image->map = 0;
                if (index) {
                    table = (**(**list).images[0].map).pmTable;
                    HandToHand((Handle *)&table);
                    (**map).pmTable = table;
                }
                DisposePixMap(map);
            }
        } else
            image->map = 0;
        EmptyHandle(data);
    }
}

/* MoveHHi may relocate the list. Reacquire its entry before locking
   the pixels and updating the QuickDraw base address. */
void LockImages(ImageListHandle list, short start, short count, Boolean high)
{
    Image *image;
    PixMapHandle map;

    if ((**list).depth)
        while (count--) {
            PrepareImage(list, start);
            image = &(**list).images[start];
            if (high) {
                MoveHHi(image->data);
                image = &(**list).images[start];
            }
            HLock(image->data);
            if (image->rowBytes < 0) {
                map = image->map;
                (**map).baseAddr = *image->data;
            } else
                image->map = (PixMapHandle)*image->data;
            start++;
        }
}

/* Allow the Memory Manager to move these image buffers again once
   drawing no longer needs their addresses. */
void UnlockImages(ImageListHandle list, short start, short count)
{
    Image *image;

    if ((**list).depth) {
        image = &(**list).images[start];
        while (count--) {
            HUnlock(image->data);
            image++;
        }
    }
}

void KeepImages(ImageListHandle list, short start, short count)
{
    if ((**list).depth)
        while (count--) {
            PrepareImage(list, start);
            HNoPurge((**list).images[start].data);
            start++;
        }
}

/* Mark the image buffers as expendable so the Memory Manager can reclaim
   them when space runs low. */
void PurgeImages(ImageListHandle list, short start, short count)
{
    Image *image;

    if ((**list).depth) {
        image = &(**list).images[start];
        while (count--) {
            HPurge(image->data);
            image++;
        }
    }
}

/* The error string at A5 minus 232e preserves this routine name. */
/* The four-bit resource family has its own tag. FindImageRecord
   locks the source while the bitmap and palette are read. */
void ImagToBitMap(short resource, short index, SpriteFrame *frame, short depth, Boolean useHandle)
{
    Handle image;
    ImageRecord *record;

    if (displayDepth == 4)
        image = GetResource('Ima4', resource);
    else
        image = GetResource('Imag', resource);
    if (image) {
        record = FindImageRecord(image, index);
        ReadBitMap(&record, frame, depth, useHandle);
        HUnlock(image);
    } else
        ReportError(resource, imageError);
}

/* The first word counts the images. Follow each record's byte length to
   the requested image, remembering the last color record that supplies a
   palette. */
ImageRecord *FindImageRecord(Handle resource, short index)
{
    Ptr record;
    short last;

    MoveHHi(resource);
    HLock(resource);
    record = *resource;
    last = *(short *)record - 1;
    if (index > last)
        index = last;
    paletteSource = 0;
    record += sizeof(short);
    if (((ImageRecord *)record)->map.rowBytes < 0 && !((ImageRecord *)record)->map.pmTable)
        paletteSource = (ImageRecord *)record;
    while (index--) {
        record += *(long *)record;
        if (((ImageRecord *)record)->map.rowBytes < 0 && !((ImageRecord *)record)->map.pmTable)
            paletteSource = (ImageRecord *)record;
    }
    return (ImageRecord *)record;
}

/* QuickDraw distinguishes PixMaps by a negative rowBytes value.
   Plain bitmaps expand one column at a time and the next record
   starts on a word boundary. */
void ReadBitMap(ImageRecord **record, SpriteFrame *frame, short depth, Boolean useHandle)
{
    signed char *data;
    Handle storage;
    Ptr pixels;
    short stride, height, i;
    long bytes;
    Ptr column;

    pixels = 0;
    data = (signed char *)*record + sizeof(long);
    if (((BitMap *)data)->rowBytes < 0) {
        frame->format = 0xc000;
        frame->pixels.map = ReadPixMap(record, depth, useHandle);
        frame->bounds = (**frame->pixels.map).bounds;
    } else {
        *frame = *(SpriteFrame *)data;
        data += sizeof(BitMap);
        stride = frame->format;
        height = frame->bounds.bottom - frame->bounds.top;
        bytes = stride * height;
        if (useHandle) {
            storage = NewHandle(bytes);
            if (storage)
                pixels = *storage;
        } else
            pixels = NewPtr(bytes);
        if (pixels) {
            for (i = 0; i < stride; i++) {
                column = pixels + i;
                UnpackColumn(&data, column, height, frame->format);
            }
            if (reflectImage) {
                i = frame->bounds.right - frame->bounds.left;
                ReflectRows((unsigned char *)pixels, stride, height, depth, i);
            }
            if ((long)data & 1)
                data++;
            *record = (ImageRecord *)data;
            if (useHandle)
                frame->pixels.data = (Ptr)storage;
            else
                frame->pixels.data = pixels;
        }
    }
}

/* Read the embedded PixMap, replacing its resource-relative
   palette with the system table. An absent table pointer marks
   a record that also carries the palette bytes before the image. */
PixMapHandle ReadPixMap(ImageRecord **record, short depth, Boolean useHandle)
{
    CTabHandle palette;
    Ptr data, pixels;
    Handle storage;
    PixMapHandle map;
    long bytes;
    short stride, height;

    storage = 0;
    pixels = 0;
    data = (Ptr)*record;
    data += sizeof(long);
    map = (PixMapHandle)NewHandle(sizeof(PixMap));
    if (map) {
        **map = *(PixMap *)data;
        data += sizeof(PixMap);
        bytes = ((CTabPtr)(paletteSource + 1))->ctSize * sizeof(ColorSpec) + sizeof(ColorTable);
        palette = GetCTable(1008);
        if (palette) {
            if (!(**map).pmTable)
                data += bytes;
            (**map).pmTable = palette;
            /* QuickDraw reserves the top two rowBytes bits for flags.
               Only the low fourteen bits count towards the pixel buffer. */
            stride = (**map).rowBytes & 0x3fff;
            height = (**map).bounds.bottom - (**map).bounds.top;
            bytes = stride * height;
            bytes += 10;
            if (useHandle) {
                storage = NewHandle(bytes);
                if (storage) {
                    HLock(storage);
                    pixels = *storage;
                }
            } else
                pixels = NewPtr(bytes);
            if (pixels) {
                if (imageBuffer && secondBuffer) {
                    *record = (ImageRecord *)UnpackImage(data, pixels);
                    if (reflectImage)
                        ReflectRows((unsigned char *)pixels, stride, height, depth, 0);
                }
                /* A movable pixel buffer travels with its handle in baseAddr.
                   PrepareImage separates it from the map before drawing. */
                if (useHandle) {
                    (**map).baseAddr = (Ptr)storage;
                    HUnlock(storage);
                } else
                    (**map).baseAddr = pixels;
                if (depth && depth != (**map).pixelSize)
                    PMap256To16(map, storage, 1004);
                return map;
            }
            DisposeHandle((Handle)palette);
        }
        DisposeHandle((Handle)map);
    }
    return 0;
}

/* The run header is signed. Nonnegative runs copy literal bytes.
   Runs from -1 through -64 repeat one byte, and lower values repeat pairs.
   Valid input supplies a whole number of pairs for every paired run. */
void UnpackColumn(signed char **input, char *dest, short length, short stride)
{
    signed char *p = *input;
    signed char count;
    char first, second;

    while (length) {
        count = *p++;
        if (count >= 0) {
            while (count-- && length) {
                length--;
                *dest = *p++;
                dest += stride;
            }
        } else if (count >= -64) {
            first = *p++;
            while (count++ && length) {
                length--;
                *dest = first;
                dest += stride;
            }
        } else {
            count += 64;
            first = *p++;
            second = *p++;
            while (count++ && length) {
                length -= 2;
                *dest = first;
                dest += stride;
                *dest = second;
                dest += stride;
            }
        }
    }
    *input = p;
}

/* Resize the original storage after in-place conversion and
   replace its color table with the four-bit one. */
void PMap256To16(PixMapHandle map, Handle pixels, short palette)
{
    short height, stride;
    CTabHandle table;

    height = (**map).bounds.bottom - (**map).bounds.top;
    if (pixels) {
        stride = ReducePixels((unsigned char *)*pixels, height, (**map).rowBytes & 0x3fff);
        SetHandleSize(pixels, height * stride);
    } else {
        stride = ReducePixels((unsigned char *)(**map).baseAddr, height, (**map).rowBytes & 0x3fff);
        SetPtrSize((**map).baseAddr, height * stride);
    }
    (**map).rowBytes = stride + 0x8000;
    (**map).cmpSize = 4;
    (**map).pixelSize = 4;
    DisposeCTable((**map).pmTable);
    table = GetCTable(palette);
    (**map).pmTable = table;
    if (!table)
        ReportError(ResError(), convertError);
}

/* Two adjacent palette indices occupy one output byte. The packed
   row is always byte-aligned, so the remainder is always zero. */
short ReducePixels(unsigned char *source, short height, short stride)
{
    short x, padding;
    unsigned char *destination;
    unsigned char *map = paletteToNibble;
    unsigned char *pixels = source;

    destination = pixels;
    stride /= 2;
    padding = stride % 1;
    while (height--) {
        for (x = 0; x < stride; x++) {
#ifdef applec
            /* MPW C 3.2.4 reads left to right here. The original
               advances the cursor once per fetch. ISO C leaves
               these two updates unsequenced. */
            *destination++ = (map[*pixels++] << 4) + map[*pixels++];
#else
            *destination++ = (map[pixels[0]] << 4) + map[pixels[1]];
            pixels += 2;
#endif
        }
        if (padding)
            *destination++ = 0;
    }
    if (padding)
        stride++;
    return stride;
}

#pragma segment Ending

/* When all travelers have died, show the final picture and
   start the timer. Both dismissal and cleanup end the session. */
unsigned long FinalAction(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        deathNotice = 0;
        if (!(**item).data) {
            StopEffect();
            StartEffect(9001);
            DisableItem(GetMHandle(1001), 6);
            DisableItem(GetMHandle(1001), 2);
        } else {
            SetDPItem(item, 4, PatternItem, (unsigned long)&qd.black);
            SetDPItem(item, 3, DisplayPicture, 0);
            SetItemPicture(item, 3, 9150, 19150, 0, displayDepth, false);
            StartTimer(item, 60);
        }
        return DIALOG_RESOURCE(foregroundStyle, 9150);
    case clickItem:
        CloseAction(FinalAction);
        StopEffect();
        EndSession();
        break;
    case closeItem:
        deathNotice = 0;
        EndSession();
        StopTimer(item);
        break;
    case tickItem:
        break;
    }
    return 1;
}

/* The arrival splash replaces the landing dialog. Continue clears
   the current model flags before posting the first score panel. */
unsigned long EndingAction(ItemHandle item, ItemEvent *event)
{
    MenuHandle menu;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            CloseAction(RaftLanding);
            SetDPItem(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 9090, 19090, 0, displayDepth, false);
            SetDialogKeys(item, 1, 1, 0, 0, 26, 0, 0);
            StopEffect();
            StartEffect(1017);
            AppendResourceText(3004, 27, modelText, true);
        } else {
            menu = GetMHandle(1001);
            DisableItem(menu, 6);
            DisableItem(menu, 2);
            EnableItem(menu, 4);
        }
        return DIALOG_RESOURCE(fullWindowStyle, 9090);
    case clickItem:
        if (event->detail.where.h == 2) {
            displayGame->flags = 0;
            QueueAction(IndividualScorePanel);
        }
        break;
    case closeItem:
        ClearDialogKeys();
        break;
    }
    return 1;
}

long TrainScore(void)
{
    long total = 0;
    short slot;

    for (slot = 0; slot < displayGame->slotCount; ++slot)
        total += WagonScore(slot);
    return total;
}

/* Vacated slots count as zero in the average for the whole train.
   The score uses pairs of oxen and counts each kind of food separately. */
long WagonScore(short slot)
{
    long total = 0;
    Record *party;

    if (displayGame->slots[slot] == 255)
        total = 0;
    else {
        party = &displayGame->records[displayGame->slots[slot]];
        total = party->living * (500 - party->groupHealth / 35 * 100);
        total += (party->supplies[oxen] + 1) / 2 * 4;
        total += party->supplies[clothing] * 2;
        total += party->supplies[bullets] / 50;
        total += party->supplies[wheels] * 2;
        total += party->supplies[axles] * 2;
        total += party->supplies[tongues] * 2;
        total += party->supplies[food] / 25;
        total += party->supplies[freshFood] / 25;
        total += party->cents / 500;
        total += 50;
        total = (total * occupationBonus[party->occupation] + 1) / 2;
    }
    return total;
}

void DrawRightAligned(ConstStr255Param text, short right, short baseline)
{
    right -= StringWidth(text);
    MoveTo(right, baseline);
    DrawString(text);
}

/* The display tallies the same points as WagonScore, one line at
   a time, with separate singular labels eight positions later. */
unsigned long DrawIndividualScore(ItemHandle item, ItemEvent *event)
{
    long total;
    Str255 health, caption, score, text, label;
    Record *party;
    short spacing, right;
    PenState pen;
    ItemStyle style;
    FontInfo font;
    short digit;
    long points;
    short left, y, parts, i;

    if (event->kind == drawItem) {
        party = &displayGame->records[savedGame->slots[localSlot]];
        GetPenState(&pen);
        UseItemStyle(item, &style);
        TextSize(12);
        GetFontInfo(&font);
        spacing = font.ascent + font.descent + font.leading;
        left = (**item).bounds.right - 60;
        right = (**item).bounds.right;
        y = (**item).bounds.top + font.leading + font.ascent;
        digit = CharWidth('0');

        /* Each step down the health scale costs 100 points per survivor.
           The same band selects the description printed to the left. */
        points = party->living * (500 - party->groupHealth / 35 * 100);
        total = points;
        FormatAmount(points, text);
        DrawRightAligned(text, right, y);
        FormatAmount(party->living, text);
        GetIndString(label, 3004, 11 + (party->living == 1 ? 8 : 0));
        AppendString(label, text);
        GetIndString(health, 3007, party->groupHealth / 35 + 1);
        for (i = 1; i <= health[0]; ++i)
            health[i] = (health[i] >= 'A' && health[i] <= 'Z')
                ? health[i] + ('a' - 'A') : health[i];
        ReplaceString(healthKey, text, health);
        FormatAmount(500 - party->groupHealth / 35 * 100, label);
        ReplaceString(survivorPointsKey, text, label);
        DrawRightAligned(text, left, y);
        y += spacing;

        points = 50;
        total += points;
        FormatAmount(points, text);
        DrawRightAligned(text, right, y);
        CopyString(oneWagon, text);
        GetIndString(label, 3004, 5);
        AppendString(label, text);
        FormatAmount(50, label);
        ReplaceString(wagonPointsKey, text, label);
        DrawRightAligned(text, left, y);
        y += spacing;

        /* Give four points per yoke, rounding an odd team up to a pair. */
        points = (party->supplies[oxen] + 1) / 2 * 4;
        total += points;
        FormatAmount(points, text);
        DrawRightAligned(text, right, y);
        FormatAmount((party->supplies[oxen] + 1) / 2, text);
        GetIndString(label, 3004, 12 + ((party->supplies[oxen] + 1) / 2 == 1 ? 8 : 0));
        AppendString(label, text);
        FormatAmount(4, label);
        ReplaceString(oxenPointsKey, text, label);
        DrawRightAligned(text, left, y);
        y += spacing;

        parts = party->supplies[wheels] + party->supplies[axles] + party->supplies[tongues];
        points = parts * 2;
        total += points;
        FormatAmount(points, text);
        DrawRightAligned(text, right, y);
        FormatAmount(parts, text);
        GetIndString(label, 3004, 13 + (parts == 1 ? 8 : 0));
        AppendString(label, text);
        FormatAmount(2, label);
        ReplaceString(partPointsKey, text, label);
        DrawRightAligned(text, left, y);
        y += spacing;

        points = party->supplies[clothing] * 2;
        total += points;
        FormatAmount(points, text);
        DrawRightAligned(text, right, y);
        FormatAmount(party->supplies[clothing], text);
        GetIndString(label, 3004, 14 + (party->supplies[clothing] == 1 ? 8 : 0));
        AppendString(label, text);
        FormatAmount(2, label);
        ReplaceString(clothingPointsKey, text, label);
        DrawRightAligned(text, left, y);
        y += spacing;

        /* Score complete lots only. Count stored and fresh food
           separately, dropping each remainder before adding the points. */
        points = party->supplies[bullets] / 50;
        total += points;
        FormatAmount(points, text);
        DrawRightAligned(text, right, y);
        FormatAmount(party->supplies[bullets], text);
        GetIndString(label, 3004, 15 + (party->supplies[bullets] == 1 ? 8 : 0));
        AppendString(label, text);
        FormatAmount(50, label);
        ReplaceString(bulletPointsKey, text, label);
        DrawRightAligned(text, left, y);
        y += spacing;

        points = party->supplies[food] / 25;
        total += points;
        FormatAmount(points, text);
        DrawRightAligned(text, right, y);
        FormatAmount(party->supplies[food], text);
        GetIndString(label, 3004, 16 + (party->supplies[food] == 1 ? 8 : 0));
        AppendString(label, text);
        FormatAmount(25, label);
        ReplaceString(foodPointsKey, text, label);
        DrawRightAligned(text, left, y);
        y += spacing;

        points = party->supplies[freshFood] / 25;
        total += points;
        FormatAmount(points, text);
        DrawRightAligned(text, right, y);
        FormatAmount(party->supplies[freshFood], text);
        GetIndString(label, 3004, 17 + (party->supplies[freshFood] == 1 ? 8 : 0));
        AppendString(label, text);
        FormatAmount(25, label);
        ReplaceString(freshPointsKey, text, label);
        DrawRightAligned(text, left, y);
        y += spacing;

        /* The singular check on CD tests cents, even though the row shows dollars. */
        points = party->cents / 500;
        total += points;
        FormatAmount(points, text);
        DrawRightAligned(text, right, y);
        FormatAmount(party->cents / 100, text);
        GetIndString(label, 3004, 18 + (party->cents == 1 ? 8 : 0));
        AppendString(label, text);
        FormatAmount(5, label);
        ReplaceString(moneyPointsKey, text, label);
        DrawRightAligned(text, left, y);

        PenSize(1, 1);
        MoveTo(left + digit, y);
        DrawChar('+');
        MoveTo(left + digit, y + font.descent);
        LineTo(right, y + font.descent);
        y += spacing + 2;
        FormatAmount(total, text);
        DrawRightAligned(text, right, y);
        y += spacing + 2;

        /* The last three occupations have a half-unit bonus. */
        FormatAmount(occupationBonus[party->occupation] / 2, text);
        if (party->occupation == occupationMerchant ||
            party->occupation == occupationSaddlemaker ||
            party->occupation == occupationTeacher)
            AppendString(halfBonus, text);
        DrawRightAligned(text, right, y);
        GetIndString(text, 3005, party->occupation + 1);
        GetIndString(label, 3004, 6);
        AppendString(label, text);
        DrawRightAligned(text, left, y);
        MoveTo(left + digit, y);
        DrawChar('x');
        MoveTo(left + digit, y + font.descent);
        LineTo(right, y + font.descent);

        /* Occupation factors are stored doubled. Adding one before
           dividing rounds a half point up in the final score. */
        total = (total * occupationBonus[party->occupation] + 1) / 2;
        y += spacing + 2;
        GetIndString(caption, 3004, 4);
        DrawRightAligned(caption, left, y);
        FormatAmount(total, score);
        DrawRightAligned(score, right, y);
        FormatAmount(party->living, text);
        GetIndString(label, 3004, 28 + (party->living == 1 ? 0 : 1));
        AppendString(label, text);
        ReplaceString(healthNoteKey, text, health);
        AppendJournal(modelText, text, true);
        AppendJournal(modelText, caption, false);
        AppendJournal(modelText, score, true);
        SetPenState(&pen);
        UseItemStyle(0, &style);
        return 1;
    }
    return 0;
}

/* With eight wagons or fewer there is room to show a row per leader.
   Separate the local wagon by drawing its name with the outline face. */
unsigned long DrawTrainScore(ItemHandle item, ItemEvent *event)
{
    long total;
    Str255 text, caption, suffix;
    short spacing, left, right;
    PenState pen;
    ItemStyle style;
    FontInfo font;
    short digit;
    long points;
    short height;
    short face;
    short y, slot;

    if (event->kind == drawItem) {
        UseItemStyle(item, &style);
        TextSize(12);
        GetFontInfo(&font);
        spacing = font.ascent + font.descent + font.leading;
        left = (**item).bounds.right - 60;
        right = (**item).bounds.right;
        height = (**item).bounds.bottom - (**item).bounds.top;
        y = (**item).bounds.top + font.leading + font.ascent
          + (height - (displayGame->count + 3) * spacing + 4) / 2;
        GetPenState(&pen);
        digit = CharWidth('0');
        GetIndString(suffix, 3004, 7);
        total = 0;
        /* A vacant slot has no leader or points, so it gets no row. */
        for (slot = 0; slot < displayGame->slotCount; ++slot) {
            if (displayGame->slots[slot] != 255) {
                if (slot == localSlot) {
                    face = qd.thePort->txFace;
                    TextFace(face | outline);
                }
                points = WagonScore(slot);
                total += points;
                FormatAmount(points, text);
                DrawRightAligned(text, right, y);
                LeaderName(text, slot);
                AppendString(suffix, text);
                DrawRightAligned(text, left, y);
                if (slot == localSlot)
                    TextFace(face);
                y += spacing;
            }
        }
        y -= spacing;
        PenSize(1, 1);
        MoveTo(left + digit, y);
        DrawChar('+');
        MoveTo(left + digit, y + font.descent);
        LineTo(right, y + font.descent);
        y += spacing + 2;
        FormatAmount(total, text);
        DrawRightAligned(text, right, y);
        y += spacing;
        /* The divisor still includes vacant slots. Use the same number
           in the displayed arithmetic and the journal average. */
        FormatAmount(displayGame->slotCount, text);
        DrawRightAligned(text, right, y);
        GetIndString(text, 3004, 8);
        DrawRightAligned(text, left, y);
        MoveTo(left + digit, y);
        DrawChar(divisionSign);
        MoveTo(left + digit, y + font.descent);
        LineTo(right, y + font.descent);
        y += spacing + 2;
        total /= displayGame->slotCount;
        GetIndString(caption, 3004, 9);
        DrawRightAligned(caption, left, y);
        FormatAmount(total, text);
        DrawRightAligned(text, right, y);
        AppendJournal(modelText, caption, false);
        AppendJournal(modelText, text, true);
        SetPenState(&pen);
        UseItemStyle(0, &style);
        return 1;
    }
    return 0;
}

/* Larger trains show only the sum, number of starting wagons and
   average. Empty slots remain in the divisor in both versions. */
unsigned long DrawTrainSummary(ItemHandle item, ItemEvent *event)
{
    long total;
    Str255 text, caption;
    PenState pen;
    ItemStyle style;
    FontInfo font;
    short height, digit;
    short spacing, right, left, y;

    if (event->kind == drawItem) {
        UseItemStyle(item, &style);
        TextSize(12);
        GetFontInfo(&font);
        spacing = font.ascent + font.descent + font.leading;
        left = (**item).bounds.right - 60;
        right = (**item).bounds.right;
        height = (**item).bounds.bottom - (**item).bounds.top;
        y = (**item).bounds.top + font.leading + font.ascent
          + (height - 3 * spacing + 2) / 2;
        GetPenState(&pen);
        digit = CharWidth('0');
        total = TrainScore();
        y += spacing + 2;
        FormatAmount(total, text);
        DrawRightAligned(text, right, y);
        GetIndString(text, 3004, 10);
        DrawRightAligned(text, left, y);
        y += spacing;
        FormatAmount(displayGame->slotCount, text);
        DrawRightAligned(text, right, y);
        GetIndString(text, 3004, 8);
        DrawRightAligned(text, left, y);
        /* Lay out the score as long division. The rule goes below
           the wagon count, with one digit of clearance for the sign. */
        MoveTo(left + digit, y);
        DrawChar(divisionSign);
        PenSize(1, 1);
        MoveTo(left + digit, y + font.descent);
        LineTo(right, y + font.descent);
        total /= displayGame->slotCount;
        y += spacing + 2;
        GetIndString(caption, 3004, 9);
        DrawRightAligned(caption, left, y);
        FormatAmount(total, text);
        DrawRightAligned(text, right, y);
        AppendJournal(modelText, caption, false);
        AppendJournal(modelText, text, true);
        SetPenState(&pen);
        UseItemStyle(0, &style);
        return 1;
    }
    return 0;
}

/* The captain enters the train name when the average qualifies.
   If the captain is gone, the first active slot takes that role.
   Other members get the read-only dialog with a zero score marker. */
unsigned long TrainScorePanel(ItemHandle panel, ItemEvent *event)
{
    Str255 suffix, name;
    /* Reuse the default name buffer when the user confirms the edit. */
    unsigned char *entry = name;
    ItemHandle item = panel;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            if (displayGame->count <= 8)
                SetDPItem(item, 2, DrawTrainScore, 0);
            else
                SetDPItem(item, 2, DrawTrainSummary, 0);
            if (endingScore == 0 || (endingScore > 0 && savedGame->captain != 255)) {
                if (savedGame->captain != 255)
                    LeaderName(name, savedGame->captain);
                else
                    LeaderName(name, firstLeader);
                if (endingScore == 0)
                    GetIndString(suffix, 3000, 21);
                else
                    GetIndString(suffix, 3000, 20);
                AppendString(suffix, name);
                SetItemText(item, 3, name);
            }
            SetDialogKeys(item, 1, 1, 0, 0, 26, 0, 1);
            limitEditWidth = 1;
            editWidth = 240;
        } else {
            (**item).attributes = welcomeStyle;
            ReadScores(1);
            endingScore = TrainScore() / displayGame->slotCount;
            if (QualifyingRank(endingScore) >= 0) {
                for (firstLeader = 0; firstLeader < displayGame->slotCount; ++firstLeader)
                    if (displayGame->slots[firstLeader] != 255)
                        break;
                if (displayGame->count == 1 || savedGame->captain == localSlot ||
                    (savedGame->captain == 255 && firstLeader == localSlot))
                    return DIALOG_RESOURCE(fullWindowStyle, 9120);
                endingScore = 0;
                return DIALOG_RESOURCE(fullWindowStyle, 9110);
            }
            endingScore = -1;
            return DIALOG_RESOURCE(fullWindowStyle, 9140);
        }
    case clickItem:
        switch (event->detail.where.h) {
        case 1:
            ClearDialogKeys();
            if (endingScore > 0) {
                ItemText(item, 3, entry);
                if (entry[0] == 0)
                    GetIndString(entry, 3000, 19);
                OpenScoreFile(1);
                InsertScore(endingScore, entry);
                SaveScores();
            }
            limitEditWidth = 0;
            EndSession();
            break;
        }
        break;
    }
    return 1;
}

/* Format the arrival date with the month resource, and offer to
   record the local wagon before proceeding to the train score. */
unsigned long IndividualScorePanel(ItemHandle item, ItemEvent *event)
{
    Str255 name, date, number;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDPItem(item, 2, DrawIndividualScore, 0);
            if (endingScore > 0)
                SetItemText(item, 3, savedGame->leaderNames[localSlot]);
            SetDialogKeys(item, 1, 1, 0, 0, 26, 0, 1);
            limitEditWidth = 1;
            editWidth = 240;
        } else {
            (**item).attributes = welcomeStyle;
            ReadScores(0);
            endingScore = WagonScore(localSlot);
            GetIndString(date, 3014, savedGame->month);
            date[++date[0]] = ' ';
            NumToString(savedGame->day, number);
            AppendString(number, date);
            date[++date[0]] = ',';
            date[++date[0]] = ' ';
            NumToString(savedGame->year, number);
            AppendString(number, date);
            ParamText(date, 0, 0, 0);
            /* Only the qualifying dialog has a name to save. Clear the score
               for the other dialog so its OK button skips the file update. */
            if (QualifyingRank(endingScore) >= 0)
                return DIALOG_RESOURCE(fullWindowStyle, 9100);
            endingScore = 0;
            return DIALOG_RESOURCE(fullWindowStyle, 9130);
        }
    case clickItem:
        switch (event->detail.where.h) {
        case 1:
            StopEffect();
            ClearDialogKeys();
            if (endingScore > 0) {
                ItemText(item, 3, name);
                if (name[0] == 0)
                    GetIndString(name, 3000, 18);
                OpenScoreFile(0);
                InsertScore(endingScore, name);
                SaveScores();
            }
            limitEditWidth = 0;
            if (displayGame->slotCount > 1)
                QueueAction(TrainScorePanel);
            else
                EndSession();
            break;
        }
        break;
    }
    return 1;
}

#pragma segment Export

void CloseFile(short *file)
{
    if (*file == -1)
        ReportError(-51, closeRoutine);
    FSClose(*file);
    FlushVol(0, exportVolume);
    *file = -1;
}

/* Create a private TextEdit buffer. Break lines only on carriage
   returns so that a line remains a complete entry when trimming. */
void InitJournal(void)
{
    Rect destination, view;

    if (modelText)
        TEDispose(modelText);
    destination.top = destination.left = 0;
    destination.bottom = destination.right = 100;
    view.top = 0;
    view.left = -100;
    view.bottom = 100;
    view.right = -1;
    modelText = TENew(&destination, &view);
    (**modelText).crOnly = -1;
}

/* Try up to ten times. An access error triggers a lock reset.
   An already open file gets a short delay before the retry. */
short OpenExport(StringPtr name, short *file)
{
    short error, attempts;
    long ticks;
    ParamBlockRec request;

    attempts = 10;
    while (attempts > 0) {
        request.ioParam.ioCompletion = 0;
        request.ioParam.ioNamePtr = name;
        request.ioParam.ioVRefNum = exportVolume;
        request.ioParam.ioVersNum = 0;
        request.ioParam.ioPermssn = fsRdWrPerm;
        request.ioParam.ioMisc = 0;
        error = PBOpen(&request, false);
        if (!error) {
            *file = request.ioParam.ioRefNum;
            attempts = 0;
        } else {
            attempts--;
            switch (error) {
            case -54:
                error = RstFLock(name, exportVolume);
                if (error)
                    attempts = 0;
                break;
            case -49:
                Delay(30 + GameRandom(30), &ticks);
                break;
            default:
                attempts = 0;
            }
        }
    }
    if (error)
        ReportFileError(error, false);
    return error;
}

/* Hidden messages advance the record pointer but contribute no text. */
void ExportMessages(TEHandle edit)
{
    unsigned char *entry;
    Message message;
    short i, line;

    entry = journalState.firstMessage;
    line = 0;
    for (i = 0; i < journalState.changes.messageCount; ++i) {
        if (!SkipMessage(entry)) {
            FormatMessage(0, entry, i, &line, &message);
            AppendJournal(edit, message.text, true);
        }
        entry = NextMsg(entry);
    }
}

void AppendResourceText(short list, short index, TEHandle edit, Boolean newLine)
{
    Str255 text;

    GetIndString(text, list, index);
    AppendJournal(edit, text, newLine);
}

/* The editor holds the journal. When its storage passes 32,000
   bytes discard the first eight lines before appending text. */
void AppendJournal(TEHandle edit, Str255 text, Boolean newLine)
{
    Handle data;

    if (edit) {
        if (newLine)
            AppendString(lineBreak, text);
        data = (**edit).hText;
        if (GetHandleSize(data) > 32000) {
            TESetSelect(0, (**edit).lineStarts[8], edit);
            TEDelete(edit);
        }
        TESetSelect(32767, 32767, edit);
        TEInsert(&text[1], text[0], edit);
    }
}

/* Start each write at byte zero. A write-protected disk (-44) gives the
   player a chance to unlock the disk and retry the same buffer. */
short WriteExport(short file, Ptr data, unsigned short length)
{
    short error;
    ParamBlockRec request;

    do {
        request.ioParam.ioCompletion = 0;
        request.ioParam.ioRefNum = file;
        request.ioParam.ioBuffer = data;
        request.ioParam.ioReqCount = length;
        request.ioParam.ioPosMode = fsFromStart;
        request.ioParam.ioPosOffset = 0;
        error = PBWrite(&request, false);
        if (error) {
            ExportError(error);
            if (error != -44)
                return error;
        }
    } while (error);
    return error;
}

/* On a locked volume the original requests ejection and displays
   the unlock notice. WriteExport then retries the same data. */
void ExportError(short error)
{
    ParamBlockRec request;
    Str255 text;

    if (error != -44)
        ReportFileError(error, false);
    else {
        GetIndString(text, 3000, 17);
        request.ioParam.ioCompletion = 0;
        request.ioParam.ioNamePtr = 0;
        request.ioParam.ioVRefNum = exportVolume;
        PBEject(&request);
        ShowWarning(text);
    }
}

#pragma segment Game

/* Menu 1003 numbers its commands from one. The first opens the
   introduction and the second toggles sound effects. */
void GameMenu(short choice)
{
    switch (choice) {
    case 1:
        Introduction();
        break;
    case 2:
        ToggleSound();
        break;
    }
}

/* Keep the first and last pages within the three Introduction
   pictures. Next is the default until Done takes its place. */
void PageButtons(DialogPtr dialog, short page)
{
    if (page == 1) {
        SetDialogControls(dialog, 255, 0);
        SetDefaultButton(dialog, 1, 4);
    } else if (page == 3) {
        SetDialogControls(dialog, 0, 255);
        SetDefaultButton(dialog, 2, 4);
    } else {
        SetDialogControls(dialog, 0, 0);
        SetDefaultButton(dialog, 1, 4);
    }
}

/* Dialog 2050 uses three buttons, a default frame and a user item
   that draws one of PICT 2050 through 2052. */
void Introduction(void)
{
    short result;
    Handle control;
    Rect bounds;
    GrafPtr saved;
    DialogPtr dialog;
    short page, done;

    page = 1;
    done = false;
    dialog = OpenDialog(2050);
    PageButtons(dialog, page);
    GetDItem(dialog, 5, &result, &control, &bounds);
    SetDItem(dialog, 5, result, (Handle)PictProc, &bounds);
    SetWRefCon(dialog, page);
    do {
        ModalDialog(0, &result);
        switch (result) {
        case 1:
            page++;
            break;
        case 2:
            done = true;
            break;
        case 3:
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
    DisposeDialog(dialog);
}

/* The reference value holds the page number. Leave the buttons
   below the picture intact when erasing the previous page. */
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
    picture = GetPicture(page + 2049);
    if (!picture)
        ReportError(ResError(), pictureRoutine);
    HNoPurge((Handle)picture);
    bounds = (**picture).picFrame;
    OffsetRect(&bounds, 10, 6);
    DrawPicture(picture, &bounds);
    HPurge((Handle)picture);
}

/* Item 3 goes back and item 1 advances. A highlight value of 255
   disables the button that would go past either end of the introduction. */
void SetDialogControls(DialogPtr dialog, short third, short first)
{
    short kind;
    Handle control;
    Rect bounds;

    GetDItem(dialog, 1, &kind, &control, &bounds);
    HiliteControl((ControlHandle)control, first);
    GetDItem(dialog, 3, &kind, &control, &bounds);
    HiliteControl((ControlHandle)control, third);
}

/* Match the Sound On mark in MENU 1003. Turning it off also
   stops the effect already in progress. */
void ToggleSound(void)
{
    char mark;

    effectsEnabled = !effectsEnabled;
    if (!effectsEnabled) {
        StopEffect();
        mark = 0;
    } else
        mark = 18;
    SetItemMark(GetMenu(1003), 2, mark);
}

#pragma segment Hunt

/* Add the species to the weighted draw for this part of the trail.
   MPW C keeps the additions at the sites in the seasonal tests. */
#define ADD_SPECIES(index, chance) \
    do { animalChance[index] = chance; huntChanceTotal += chance; ++kinds; } while (0)
#define DROP_SPECIES(index) \
    do { huntChanceTotal -= animalChance[index]; animalChance[index] = 0; --kinds; } while (0)

void BeginHunt(void)
{
    MenuHandle menu;
    short landmark, month, weather;
    short firstMonth, lastMonth;
    short i, kinds, largeKinds;
    unsigned char skyIndex, groundIndex;

    menu = GetMHandle(1001);
    DisableItem(menu, 7);
    DisableItem(menu, 6);
    DisableItem(menu, 2);
    DisableItem(menu, 4);
    landmark = displayGame->landmark;
    month = displayGame->month;
    weather = displayGame->weather;
    huntSnow = displayGame->totalSnow;
    huntSky = huntBlue;
    skyIndex = 182;
    if (systemInfo.processor > 0 && systemInfo.processor < 5)
        singleHuntScale = true;
    else
        singleHuntScale = false;
    /* Both comparisons survive in the CD. Only the eight-bit path
       computes separate seasonal color indices. */
    if (displayDepth < 8 || displayDepth > 8) {
        huntGround = huntGreen;
        groundIndex = 166;
    } else {
        if (weather > 1) {
            huntSky = huntGray;
            skyIndex = 196;
        }
        huntGround = huntYellow;
        groundIndex = 86;

        /* Choose the months with green ground for this stretch of trail.
           The inverted interval at landmark 4 rules out every month. */
        if (landmark == 4) {
            firstMonth = 99;
            lastMonth = -1;
        } else if (landmark < 5) {
            firstMonth = 4;
            lastMonth = 9;
        } else if (landmark < 13) {
            firstMonth = 4;
            lastMonth = 5;
        } else if (landmark == 13) {
            firstMonth = 4;
            lastMonth = 10;
        } else {
            firstMonth = 3;
            lastMonth = 10;
        }
        if (month >= firstMonth && month <= lastMonth) {
            huntGround = huntGreen;
            groundIndex = 166;
        }
        if (huntSnow) {
            huntGround = huntWhite;
            groundIndex = 0;
        }
    }
    huntWinter = false;
    huntGrass = true;
    huntWeatherFlag = true;
    huntWater = false;
    if (landmark == 4)
        huntGrass = false;
    if (landmark > 4) {
        huntWest = true;
        if (landmark == 5 || (landmark > 6 && landmark < 11) || landmark > 13)
            huntWater = true;
    } else {
        huntWest = false;
        if (landmark < 2)
            huntWater = true;
        if (month < 4 || month > 9)
            huntWinter = true;
    }

    /* Use the same background family when returning at the same
       mileage. Restore a tick-based seed for the animal selection. */
    qd.randSeed = (unsigned short)displayGame->totalMiles;
    if (landmark < 3) {
        if (displayGame->totalRain > 40) {
            if (GameRandom(2))
                huntScene = 0;
            else
                huntScene = 3;
        } else {
            huntScene = 1;
            if (GameRandom(2))
                huntScene = 1;
            else
                huntScene = 9;
        }
    } else if (landmark < 5)
        huntScene = 7;
    else if (landmark < 6) {
        if (GameRandom(2))
            huntScene = 7;
        else
            huntScene = 2;
    } else if (landmark < 10) {
        if (GameRandom(2))
            huntScene = 4;
        else if (GameRandom(2))
            huntScene = 6;
        else
            huntScene = 2;
    } else if (landmark < 13) {
        if (GameRandom(2))
            huntScene = 4;
        else
            huntScene = 5;
    } else if (landmark < 14)
        huntScene = 6;
    else {
        /* Keep all four cases in the release switch table, even though
           the random limit normally allows only the first three. */
        switch (GameRandom(3)) {
        case 0: huntScene = 4; break;
        case 1: huntScene = 5; break;
        case 2: huntScene = 8; break;
        case 3: huntScene = 7; break;
        }
    }
    qd.randSeed = TickCount();

    /* Start with equal weights for rabbit and squirrel. Repeat visits
       double both before adding the other species for this season. */
    for (i = 0; i < animalTypes; ++i)
        animalChance[i] = 0;
    huntChanceTotal = 40;
    animalChance[rabbit] = 20;
    animalChance[squirrel] = 20;
    if (lastHuntMile == displayGame->totalMiles) {
        huntChanceTotal *= 2;
        animalChance[rabbit] *= 2;
        animalChance[squirrel] *= 2;
    }
    kinds = 2;
    if (huntScene != 2 && huntScene != 6)
        ADD_SPECIES(deer, 25);
    if (huntScene != 2 && huntScene != 6 && landmark <= 13)
        ADD_SPECIES(buffalo, 15);
    if ((landmark >= 4 && landmark <= 6) ||
        (landmark >= 7 && landmark <= 10) ||
        (landmark >= 12 && landmark <= 14))
        ADD_SPECIES(pronghorn, 20);
    if (landmark >= 7)
        ADD_SPECIES(elk, 15);
    if (month < 11 && month > 3 && landmark > 10)
        ADD_SPECIES(bear, 10);

    /* Chicken is available on the first six legs. The Windows hunt
       skips this frequency column when choosing an animal. */
    if (landmark < 5) {
        if (month < 11 && month > 3)
            ADD_SPECIES(chicken, 15);
        else
            ADD_SPECIES(chicken, 8);
    } else if (landmark < 6)
        ADD_SPECIES(chicken, 8);
    if (landmark < 3) {
        if (month > 9 || month < 4)
            ADD_SPECIES(goose, 15);
    } else if (landmark < 5) {
        if (month > 11 || month < 4)
            ADD_SPECIES(goose, 15);
    } else if (landmark < 7)
        ADD_SPECIES(goose, 15);
    else if (month > 10)
        ADD_SPECIES(goose, 15);
    else if (month < 5)
        ADD_SPECIES(goose, 8);

    if (landmark < 2) {
        if (month > 10 || month < 4)
            ADD_SPECIES(mallard, 15);
        else
            ADD_SPECIES(mallard, 8);
    } else if (landmark < 3)
        ADD_SPECIES(mallard, 8);
    else if (landmark < 5) {
        if (month == 2 || month == 3 || (month > 8 && month < 12))
            ADD_SPECIES(mallard, 15);
        else if ((month > 3 && month < 9) || month == 12 || month == 1)
            ADD_SPECIES(mallard, 8);
    } else if (landmark < 6)
        ADD_SPECIES(mallard, 8);
    else if (landmark < 7) {
        if (month < 12 && month > 2)
            ADD_SPECIES(mallard, 15);
    } else if (landmark < 10) {
        if (month < 12 && month > 2)
            ADD_SPECIES(mallard, 8);
    } else if (month > 10 || month < 3)
        ADD_SPECIES(mallard, 15);
    else if (month == 3 || month == 4 || month == 9 || month == 10)
        ADD_SPECIES(mallard, 8);

    if (lastHuntMile != displayGame->totalMiles) {
        i = GameRandom(2) + rabbit;
        huntChanceTotal -= animalChance[i];
        animalChance[i] = 0;
        --kinds;
    }
    /* Prune to three choices. The count stops before pronghorn, but
       the reduction loop below treats it like the large animals. */
    largeKinds = 0;
    if (kinds > 3) {
        for (i = 0; i < pronghorn; ++i)
            if (i != rabbit && i != squirrel && animalChance[i])
                ++largeKinds;
    }
    while (kinds > 3) {
        i = GameRandom(animalTypes);
        if (i == rabbit || i == squirrel || i > pronghorn) {
            if (animalChance[i])
                DROP_SPECIES(i);
        } else if (largeKinds > 1 || lastHuntMile == displayGame->totalMiles) {
            if (animalChance[i]) {
                DROP_SPECIES(i);
                --largeKinds;
            }
        }
    }

    huntRegion = 1;
    if (landmark < 5)
        huntRegion = 0;
    swapColors = false;
    replaceTwo = groundIndex;
    replaceOne = skyIndex;
    huntCarryLimit = 125;
    /* The carrying limit indexes the records directly here. The
       results routine instead uses the active slot map. */
    if (displayGame->records[localSlot].living > 1)
        huntCarryLimit *= 2;
    if (hunting) {
        ++activityDepth;
        QueueAction(HuntIntro);
    } else {
        EnableItem(menu, 6);
        EnableItem(menu, 7);
        EnableItem(menu, 2);
        EnableItem(menu, 4);
    }

    /* Each scenery family reserves ten image IDs. Keep the base for
       the TERR rectangles before selecting the snowy images, which
       start three places after the ordinary views. */
    huntScene *= 10;
    huntPicture = huntScene + 19200;
    if (huntSnow)
        huntScene += 3;
    huntVariant = 0;
}

#undef ADD_SPECIES
#undef DROP_SPECIES

/* Pause travel before opening the minigame. Set up the next panel on
   the first timer event, after the opening notice has been drawn. */
unsigned long HuntIntro(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            SendModelCommand(16, 0, 0, 0);
            (**item).attributes = welcomeStyle;
            (**item).attributes.alignment = 1;
        } else {
            StartTimer(item, 30);
            PrepareHuntEffects();
        }
        return DIALOG_RESOURCE(foregroundStyle, 9161);
    case tickItem:
        StopTimer(item);
        QueueAction(HuntDialog);
        break;
    }
    return 1;
}

/* Fit the returned meat into the wagon's remaining fresh food allowance.
   Charge for every shot and report the amount kept to the journal and
   results panel. */
void RecordHunt(unsigned char pounds, short used)
{
    Record *party;
    struct {
        unsigned short year;
        unsigned char month, day, event, slot, food;
    } message;
    MenuHandle menu;

    if (pounds)
        lastHuntMile = displayGame->totalMiles;
    party = &displayGame->records[displayGame->slots[localSlot]];
    if (party->supplies[freshFood] + pounds > supplyLimits.count[freshFood])
        pounds = supplyLimits.count[freshFood] - party->supplies[freshFood];
    SendModelCommand(6, pounds, used, 0);
    message.year = displayGame->year;
    message.month = displayGame->month;
    message.day = displayGame->day;
    message.event = 105;
    message.slot = localSlot;
    message.food = pounds;
    SendMessage(0, broadcast, 0, &message, sizeof(message), true);
    foodBroughtBack = pounds;
    bulletsUsed = used;
    swapColors = false;
    menu = GetMHandle(1001);
    EnableItem(menu, 6);
    EnableItem(menu, 7);
    EnableItem(menu, 2);
    EnableItem(menu, 4);
    QueueAction(HuntResults);
}

/* Keep the shot, hit and empty gun sounds locked in memory during the
   hunt, then play the opening sound. */
void PrepareHuntEffects(void)
{
    short id;
    Handle effect;

    for (id = 9002; id <= 9004; id++) {
        effect = GetResource('snd ', id);
        if (effect) {
            MoveHHi(effect);
            HLock(effect);
        }
    }
    PlayEffect(9007);
}

/* End the hunt interaction before allowing the Memory Manager to move
   the three shooting sounds again. */
void CloseHunt(void)
{
    short id;
    Handle effect;

    EndDialogInteraction();
    for (id = 9002; id <= 9004; id++) {
        effect = GetResource('snd ', id);
        if (effect)
            HUnlock(effect);
    }
}

/* The buttons signal the hunt loop to change scenery or run out the
   clock. The loop handles the results when the hunt ends. */
unsigned long HuntDialog(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data)
            SetDPItem(item, 3, HuntPanel, 0);
        return DIALOG_RESOURCE(foregroundStyle, 9160);
    case clickItem:
        switch (event->detail.where.h) {
        case 1:
            changeHuntScene = true;
            break;
        case 2:
            huntDuration = 0;
            break;
        }
        break;
    case closeItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* MPW expands both directions of each operation in place. The second
   and third scales are omitted on the slower processor path. */
#define OPEN_SHEETS(side) \
    mono = i + 9161; \
    color = i + 19161; \
    animalSheets[i].side[0] = OpenImages(mono, color, 0, animalFrameCount[i] + 1, displayDepth); \
    if (!singleHuntScale) { \
        mono += 200; \
        color += 200; \
        animalSheets[i].side[1] = OpenImages(mono, color, 0, animalFrameCount[i] + 1, displayDepth); \
        mono += 100; \
        color += 100; \
        animalSheets[i].side[2] = OpenImages(mono, color, 0, animalFrameCount[i] + 1, displayDepth); \
    }
#define ALLOCATE_FRAMES(array, side) \
    array[i].side[0] = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * (animalFrameCount[i] + 1)); \
    if (!singleHuntScale) { \
        array[i].side[1] = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * (animalFrameCount[i] + 1)); \
        array[i].side[2] = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * (animalFrameCount[i] + 1)); \
    }
#define READ_FRAMES(side) \
    LoadFrames(animalSheets[i].side[0], animalImages[i].side[0], 0, animalFrameCount[i] + 1, true); \
    if (!singleHuntScale) { \
        LoadFrames(animalSheets[i].side[1], animalImages[i].side[1], 0, animalFrameCount[i] + 1, true); \
        LoadFrames(animalSheets[i].side[2], animalImages[i].side[2], 0, animalFrameCount[i] + 1, true); \
    }
#define MAKE_MASKS(side) \
    MakeMask(&animalImages[i].side[0][j], &animalMasks[i].side[0][j]); \
    if (!singleHuntScale) { \
        MakeMask(&animalImages[i].side[1][j], &animalMasks[i].side[1][j]); \
        MakeMask(&animalImages[i].side[2][j], &animalMasks[i].side[2][j]); \
    }

unsigned long HuntPanel(ItemHandle item, ItemEvent *event)
{
    short i, j, k, color, mono, scales, drawRate;
    ItemEvent reset;
    short attempts, pounds, remaining;
    Point mouse;
    Rect bounds;

    switch (event->kind) {
    case openItem:
        StopEffect();
        if (!(**item).data)
            break;
        StartTimer(item, 0);
        /* Row zero tracks scenery. Species i uses row i + 1. The close
           handler consults these flags even after a display reset. */
        for (i = 0; i <= 11; ++i) {
            huntLoaded[i] = false;
            for (j = 0; j < 20; ++j)
                huntMasked[i][j] = false;
        }
        huntLoaded[0] = true;
        /* TERR supplies the entry positions and obstacles for this view.
           OpenImages takes the monochrome and color resource IDs in turn. */
        huntLimits = (HuntScene **)GetResource('TERR', huntPicture);
        if (huntBackground) {
            DisposeImages(huntBackground);
            huntBackground = 0;
        }
        huntBackground = OpenImages(huntScene + 9200 + huntVariant,
                                    huntScene + 19200 + huntVariant, 0, 1, displayDepth);
        huntScenery = OpenImages(9160, 19160, 0, 20, displayDepth);
        for (i = 0; i < animalTypes; ++i) {
            if (animalChance[i]) {
                huntLoaded[i + 1] = true;
                reflectImage = false;
                OPEN_SHEETS(right)
                reflectImage = true;
                OPEN_SHEETS(left)
                reflectImage = false;
            }
        }

        huntFrames = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * 20);
        for (i = 0; i < animalTypes; ++i) {
            if (animalChance[i]) {
                ALLOCATE_FRAMES(animalImages, right)
                ALLOCATE_FRAMES(animalImages, left)
            }
        }
        if (displayDepth < 8) {
            sceneryMasks = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * 20);
            for (i = 0; i < animalTypes; ++i) {
                if (animalChance[i]) {
                    ALLOCATE_FRAMES(animalMasks, right)
                    ALLOCATE_FRAMES(animalMasks, left)
                }
            }
        }

        /* Load both directions for each selected animal. Reflect the
           same sheet to produce the left-facing frames. */
        LoadFrames(huntScenery, huntFrames, 0, 20, true);
        for (i = 0; i < animalTypes; ++i) {
            if (animalChance[i]) {
                reflectImage = false;
                READ_FRAMES(right)
                reflectImage = true;
                READ_FRAMES(left)
                reflectImage = false;
            }
        }
        if (displayDepth < 8) {
            for (i = 0; i < animalTypes; ++i) {
                if (animalChance[i]) {
                    for (j = 0; j < animalFrameCount[i] + 1; ++j) {
                        MAKE_MASKS(right)
                        MAKE_MASKS(left)
                        huntMasked[i + 1][j] = true;
                    }
                }
            }

            /* Only visible scenery needs a mask. The snowy versions are
               eight frames farther along this sheet. */
            j = 0;
            if (huntSnow)
                j = 8;
            if (huntGrass) {
                if (!huntWest) {
                    if (!huntSnow && huntWinter)
                        j = 8;
                    MakeMask(&huntFrames[j + 7], &sceneryMasks[j + 7]);
                    huntMasked[0][j + 7] = true;
                } else {
                    MakeMask(&huntFrames[j + 9], &sceneryMasks[j + 9]);
                    MakeMask(&huntFrames[j + 10], &sceneryMasks[j + 10]);
                    MakeMask(&huntFrames[j + 11], &sceneryMasks[j + 11]);
                    huntMasked[0][j + 9] = true;
                    huntMasked[0][j + 10] = true;
                    huntMasked[0][j + 11] = true;
                }
            }
            j = 0;
            if (huntSnow)
                j = 8;
            if (!huntWater) {
                for (i = j + 4; i <= j + 5; ++i) {
                    MakeMask(&huntFrames[i], &sceneryMasks[i]);
                    huntMasked[0][i] = true;
                }
            }
        }
        bounds = (**item).bounds;
        bounds.bottom = 268;
        InitAnimator(&huntAnimator, &bounds, 0, displayDepth, displayDevice);
        huntAnimator.background = DrawHuntScene;
        /* The options dialog stores a menu index. Convert the chosen
           number of seconds to Macintosh ticks for the deadline. */
        huntDuration = huntSeconds[displayGame->huntTimeIndex - 1] * 60;
        huntEnd = TickCount() + huntDuration;
        markerActive = false;
        huntPounds = 0;
        huntAttempts = 0;
        huntCursor = GetCursor(128);
        ResetHunt();
        break;

    case clickItem:
        StartHuntMarker(event->detail.where);
        animalsAlerted = true;
        alertEnd = TickCount() + 300;
        break;

    case tickItem:
        GetMouse(&mouse);
        if (FrontWindow() == qd.thePort) {
            if (PtInRect(mouse, &(**item).bounds) && huntAttempts < huntAttemptLimit)
                SetCursor(*huntCursor);
            else
                SetCursor(&qd.arrow);
        }
        if (TickCount() < huntNext)
            break;
        /* huntDuration is a duration or zero, not a running clock.
           The fixed deadline determines when the timer expires. */
        if (huntDuration) {
            huntNext = TickCount() + 3;
            if (animalsAlerted == true && huntNext >= alertEnd)
                animalsAlerted = false;
            if (huntNext - 3 > huntEnd && !markerActive)
                huntDuration = 0;
            drawRate = 50;
            /* On a repeat visit to this mile, only one draw in 150 can
               add an animal, compared with one in 50 at a new location. */
            if (lastHuntMile == displayGame->totalMiles)
                drawRate *= 3;
            /* Recover the current tick from the next update, then
               leave three seconds before the end for a new sprite. */
            if (GameRandom(drawRate) == 7 && huntNext - 3 + 180 < huntEnd)
                AddAnimal();
            StepAnimator(&huntAnimator, 0, true, !(**item).suspendCount);
            if (changeHuntScene) {
                /* Cycle through the three views. Each view has its own TERR
                   rectangles, shared between ordinary and snowy artwork. */
                ++huntVariant;
                if (huntVariant == 3)
                    huntVariant = 0;
                else if (huntVariant == 6)
                    huntVariant = 3;
                i = huntVariant;
                if (huntVariant > 2)
                    i -= 3;
                huntLimits = (HuntScene **)GetResource('TERR', huntPicture + i);
                DisposeImages(huntBackground);
                huntBackground = 0;
                huntBackground = OpenImages(huntScene + 9200 + huntVariant,
                                            huntScene + 19200 + huntVariant, 0, 1, displayDepth);
                bounds = (**item).bounds;
                bounds.bottom = 268;
                ResetHunt();
                StepAnimator(&huntAnimator, &bounds, true, !(**item).suspendCount);
            }
        } else {
            OpenTrail();
            /* Keep the total for the result screen, but credit the wagon
               only with what the party can carry. */
            foodShot = huntPounds;
            if (huntPounds > huntCarryLimit)
                huntPounds = huntCarryLimit;
            StopEffect();
            RecordHunt(huntPounds, huntAttempts);
            CloseAction(HuntDialog);
            --activityDepth;
        }
        break;

    case drawItem:
        /* Rebuild the display after a reset and restore the counters.
           The initialization path computes a fresh deadline. */
        repaintHunt = true;
        if ((remaining = event->detail.where.h) != 0) {
            reset.kind = closeItem;
            HuntPanel(item, &reset);
            attempts = huntAttempts;
            pounds = huntPounds;
            remaining = huntDuration;
            reset.kind = openItem;
            HuntPanel(item, &reset);
            huntAttempts = attempts;
            huntPounds = pounds;
            huntDuration = remaining;
        }
        bounds = (**qd.thePort->visRgn).rgnBBox;
        StepAnimator(&huntAnimator, &bounds, false, true);
        break;

    case closeItem:
        StopTimer(item);
        SetCursor(&qd.arrow);
        CloseAnimator(&huntAnimator);
        DisposeImages(huntBackground);
        huntBackground = 0;
        if (huntLoaded[0]) {
            DisposeImages(huntScenery);
            DisposePtr((Ptr)huntFrames);
        }
        for (i = 0; i < animalTypes; ++i) {
            if (huntLoaded[i + 1]) {
                scales = 3;
                if (singleHuntScale)
                    scales = 1;
                for (k = 0; k < scales; ++k) {
                    DisposeImages(animalSheets[i].right[k]);
                    DisposeImages(animalSheets[i].left[k]);
                }
            }
        }
        for (i = 0; i < animalTypes; ++i) {
            if (huntLoaded[i + 1]) {
                scales = 3;
                if (singleHuntScale)
                    scales = 1;
                for (k = 0; k < scales; ++k) {
                    DisposePtr((Ptr)animalImages[i].right[k]);
                    DisposePtr((Ptr)animalImages[i].left[k]);
                }
            }
        }
        /* Release only the masks made for this display depth, then
           free the arrays that held them. */
        if (displayDepth < 8) {
            for (j = 0; j < 20; ++j)
                if (huntMasked[0][j])
                    ReleaseFrames(&sceneryMasks[j], 1);
            for (i = 0; i < animalTypes; ++i) {
                for (j = 0; j < 20; ++j) {
                    if (huntMasked[i + 1][j]) {
                        scales = 3;
                        if (singleHuntScale)
                            scales = 1;
                        for (k = 0; k < scales; ++k) {
                            ReleaseFrames(&animalMasks[i].right[k][j], 1);
                            ReleaseFrames(&animalMasks[i].left[k][j], 1);
                        }
                    }
                }
            }
            if (huntLoaded[0])
                DisposePtr((Ptr)sceneryMasks);
            for (i = 0; i < animalTypes; ++i) {
                if (huntLoaded[i + 1]) {
                    scales = 3;
                    if (singleHuntScale)
                        scales = 1;
                    for (k = 0; k < scales; ++k) {
                        DisposePtr((Ptr)animalMasks[i].right[k]);
                        DisposePtr((Ptr)animalMasks[i].left[k]);
                    }
                }
            }
        }
        break;
    default:
        return 0;
    }
    return 1;
}

#undef OPEN_SHEETS
#undef ALLOCATE_FRAMES
#undef READ_FRAMES
#undef MAKE_MASKS

/* Clip the background and its bottom border to the part of the hunting
   field that needs repainting. */
void DrawHuntScene(Rect *area)
{
    RgnHandle saved;

    saved = NewRgn();
    GetClip(saved);
    ClipRect(area);
    DrawImageAt(huntBackground, 0, 9, 9, 0);
    MoveTo(9, 267);
    LineTo(503, 267);
    SetClip(saved);
    DisposeRgn(saved);
}

void AddAnimal(void)
{
    SpriteState *sprite;
    short pick, species, chance, fromLeft, scale, y;
    short first, last, x;

    if (animalCount >= 5 || huntHits >= 4)
        return;
    ++animalCount;
    pick = animalTypes;
    species = -1;
    /* Draw a number below the sum of all weights. Walking the table
       backwards gives each species a range as wide as its weight. */
    chance = GameRandom(huntChanceTotal);
    while (species == -1) {
        --pick;
        if (pick < 0) {
            --animalCount;
            return;
        }
        if (chance < animalChance[pick])
            species = pick;
        else
            chance -= animalChance[pick];
    }

    first = 0;
    last = animalFrameCount[species] - animalEndFrames[species] - animalStartFrames[species];
    fromLeft = GameRandom(2);
    if (fromLeft && !(**huntLimits).enterLeft)
        fromLeft = 0;
    if (!fromLeft && !(**huntLimits).enterRight)
        fromLeft = 1;
    if (fromLeft) {
        sprite = CreateSprite(&huntAnimator, 0, 0, animalImages[species].right[0],
                              animalMasks[species].right[0], animalFrameCount[species] + 1, -1);
        x = 9 - (sprite->current.destination.right - sprite->current.destination.left);
        sprite->dx = animalStep[species];
    } else {
        sprite = CreateSprite(&huntAnimator, 0, 0, animalImages[species].left[0],
                              animalMasks[species].left[0], animalFrameCount[species] + 1, -1);
        x = 503;
        sprite->dx = -animalStep[species];
    }

    y = GameRandom(111 - (sprite->current.destination.bottom - sprite->current.destination.top)) + 114;
    /* The CD tests the initial state here and discards the result. */
    (void)!sprite->animalState;
    /* Geese, chickens and mallards use an upper strip of the screen.
       Higher birds appear larger, unlike the ground animals. */
    if (species > pronghorn && species != tumbleweed) {
        sprite->dy = 0;
        y = GameRandom(101) + 14;
        if (y < 41)
            scale = 0;
        else if (y < 77)
            scale = 1;
        else
            scale = 2;
    } else if (y < 130)
        scale = 2;
    else if (y < 165)
        scale = 1;
    else
        scale = 0;
    if (singleHuntScale) {
        scale = 0;
        sprite->animalScale = 0;
    } else
        sprite->animalScale = scale;

    if (fromLeft) {
        sprite->current.image = *animalImages[species].right[scale];
        sprite->current.mask = *animalMasks[species].right[scale];
        sprite->images = animalImages[species].right[scale];
        sprite->masks = animalMasks[species].right[scale];
    } else {
        sprite->current.image = *animalImages[species].left[scale];
        sprite->current.mask = *animalMasks[species].left[scale];
        sprite->images = animalImages[species].left[scale];
        sprite->masks = animalMasks[species].left[scale];
    }

    /* Both calls occur on the disc, one on each side of the kind change. */
    SetFrameRange(sprite, first, first, last, MoveAnimal);
    sprite->kind = species + firstAnimalKind;
    SetFrameRange(sprite, first, first, last, MoveAnimal);
    sprite->moveDelay = 1;
    sprite->frameDelay = animalDelay[species];
    ShiftSprite(sprite, 0, x - sprite->current.position.h, y - sprite->current.position.v);
    OrderHuntSprite(&huntAnimator, sprite);
    ShowSprite(sprite);
}

/* Walking, pausing and grazing share a single set of animation
   deadlines. A random pause and a pause at a boundary update them in
   the same way. The second path turns the animal on leaving. */
#define ANIMAL_PAUSE(atBoundary) \
    if (sprite->animalState == 0) { \
        first = animalFrameCount[species] - 2; \
        last = animalFrameCount[species] - 1; \
        SetFrameRange(sprite, first, first, last, MoveAnimal); \
        sprite->stepOrFloor = sprite->dx; \
        sprite->dx = 0; \
        sprite->frameDelay = GameRandom(40) + 10; \
        sprite->animalState = 2; \
        grazeStart = TickCount() + 100; \
    } else if (sprite->animalState == 2) { \
        animalTick = TickCount(); \
        if (animalTick >= grazeStart) { \
            first = animalFrameCount[species]; \
            last = animalFrameCount[species]; \
            SetFrameRange(sprite, first, first, last, MoveAnimal); \
            sprite->dx = 0; \
            sprite->animalState = 1; \
            grazeEnd = TickCount() + 100 + GameRandom(300); \
        } \
    } else { \
        animalTick = TickCount(); \
        if (animalTick >= grazeEnd) { \
            first = 0; \
            last = animalFrameCount[species] - animalEndFrames[species] - animalStartFrames[species]; \
            SetFrameRange(sprite, first, first, last, MoveAnimal); \
            sprite->frameDelay = animalDelay[species]; \
            sprite->dx = sprite->stepOrFloor; \
            sprite->animalState = 0; \
            if (atBoundary) turn = true; \
        } \
    }

void MoveAnimal(SpriteState *sprite)
{
    short species, obstacle, first, last;
    short count;
    Boolean turn, blocked;
    Rect bounds, feet;

    if (sprite->remove || changeHuntScene) {
        sprite->remove = 1;
        HideSprite(sprite);
        --animalCount;
        return;
    }

    /* The short at offset 166 stores either the saved horizontal
       step while grazing or a landing coordinate for a falling bird. */
    if (sprite->kind >= 3) {
        if (sprite->animalState != -1 || (sprite->kind - 3 > 6 && sprite->dx)) {
            sprite->animalState = -1;
            species = sprite->kind - 3;
            sprite->frameDelay = animalDelay[species];
            last = animalFrameCount[species] - animalStartFrames[species];
            first = last - animalEndFrames[species] + 1;
            SetFrameRange(sprite, first, first, last, MoveAnimal);
            if (species > pronghorn && sprite->current.position.v < sprite->stepOrFloor) {
                if (sprite->dy < 10)
                    ++sprite->dy;
                sprite->moveDelay = 1;
            } else {
                sprite->dx = sprite->dy = 0;
                sprite->moveDelay = 0;
            }
            /* This decrement also runs on a falling bird while the
               horizontal step remains nonzero. */
            --animalCount;
            return;
        } else if (sprite->currentFrame == sprite->lastFrame)
            sprite->frameDelay = 0;
        return;
    }

    if (sprite->dx < 0) {
        if (sprite->current.position.h <= 9 - (sprite->current.destination.right - sprite->current.destination.left)) {
            sprite->remove = 1;
            --animalCount;
        }
    } else if (sprite->current.position.h >= 503) {
        sprite->remove = 1;
        --animalCount;
    }

    /* Alerted grazers resume their saved horizontal step. Otherwise
       a moving animal may stop on its own. */
    if (animalsAlerted) {
        species = sprite->kind - firstAnimalKind;
        if (species != bear && species != rabbit && species != squirrel && species < goose) {
            if (sprite->animalState == 1 || sprite->animalState == 2) {
                first = 0;
                last = animalFrameCount[species] - animalEndFrames[species] - animalStartFrames[species];
                SetFrameRange(sprite, first, first, last, MoveAnimal);
                sprite->dx = sprite->stepOrFloor;
                sprite->frameDelay = animalDelay[species];
                sprite->animalState = 0;
            }
        }
    } else if (GameRandom(100) < 1) {
        species = sprite->kind - firstAnimalKind;
        if (species != rabbit && species != squirrel && species != bear && species < goose) {
            ANIMAL_PAUSE(false)
        }
    }

    /* Intersect a two-pixel strip along the sprite's lower edge
       with each obstacle after the proposed horizontal step. */
    turn = GameRandom(100) < 2;
    blocked = false;
    bounds.top = 0;
    bounds.bottom = 512;
    bounds.right = 120;
    bounds.left = 0;
    species = sprite->kind - firstAnimalKind;
    count = (**huntLimits).count;
    feet = sprite->current.destination;
    feet.top = feet.bottom - 2;
    feet.left += sprite->dx;
    feet.right += sprite->dx;
    /* The TERR rectangles constrain land animals only. Birds pass
       over the same parts of the scene without turning. */
    if (count && species < goose) {
        for (obstacle = 0; obstacle < count; ++obstacle) {
            bounds = (**huntLimits).obstacle[obstacle];
            if (SectRect(&bounds, &feet, &bounds)) {
                turn = true;
                blocked = true;
                obstacle = count;
            }
        }
    }

    if (blocked && !GameRandom(3)) {
        turn = false;
        species = sprite->kind - firstAnimalKind;
        if (species != rabbit && species != squirrel && species != bear && species < goose) {
            ANIMAL_PAUSE(true)
        }
    }
    /* Reverse direction only when the entire animal is inside the
       play area. Switch the images and their masks together. */
    if (turn && !sprite->animalState && sprite->current.destination.left >= 9 &&
            sprite->current.destination.right <= 503) {
        species = sprite->kind - firstAnimalKind;
        if (species <= pronghorn) {
            first = 0;
            last = animalFrameCount[species] - animalEndFrames[species] - animalStartFrames[species];
            sprite->dx = -sprite->dx;
            if (sprite->dx > 0) {
                sprite->current.image = *animalImages[species].right[sprite->animalScale];
                sprite->current.mask = *animalMasks[species].right[sprite->animalScale];
                sprite->images = animalImages[species].right[sprite->animalScale];
                sprite->masks = animalMasks[species].right[sprite->animalScale];
            } else {
                sprite->current.image = *animalImages[species].left[sprite->animalScale];
                sprite->current.mask = *animalMasks[species].left[sprite->animalScale];
                sprite->images = animalImages[species].left[sprite->animalScale];
                sprite->masks = animalMasks[species].left[sprite->animalScale];
            }
            SetFrameRange(sprite, first, first, last, MoveAnimal);
        }
    }
}

#undef ANIMAL_PAUSE

/* Animate a click from the center of the lower border to the point
   selected in the panel. The marker occupies the first drawing slot. */
void StartHuntMarker(Point where)
{
    SpriteState *marker;
    short width, height;

    if (markerActive)
        return;
    if (huntAttempts < huntAttemptLimit) {
        StopEffect();
        PlayEffect(9002);
        ++huntAttempts;
        marker = CreateSprite(&huntAnimator, 0, 0, huntFrames, 0, 20, 1);
        marker->kind = 0;
        UnlinkSprite(&huntAnimator, marker);
        InsertSprite(&huntAnimator, marker, 1);
        SetFrameRange(marker, 3, 3, 3, MoveHuntMarker);
        width = 256 - where.h;
        height = 228 - where.v;
        if (width < 0)
            width = -width;
        if (height < 0)
            height = -height;
        markerTicks = (width > height ? width : height) / 20;
        ShiftSprite(marker, 0, 256 - marker->current.position.h, 228 - marker->current.position.v);
        ShiftSprite(marker, markerTicks, where.h - marker->current.position.h,
                    where.v - marker->current.position.v);
        ShowSprite(marker);
        markerActive = true;
    } else {
        StopEffect();
        PlayEffect(9004);
    }
}

/* Once the marker arrives, visit sprites in drawing order. Kind 2
   blocks a point without changing the total. Animals change to their
   final animation by moving up 14 in the sprite kind table. */
void MoveHuntMarker(SpriteState *marker)
{
    SpriteState *sprite;
    short species, reduction;

    if (!markerActive)
        return;
    if (changeHuntScene) {
        HideSprite(marker);
        marker->remove = 1;
        markerActive = false;
        return;
    }
    if (markerTicks) {
        MoveSprite(marker);
        --markerTicks;
        return;
    }
    HideSprite(marker);
    marker->remove = 1;
    markerActive = false;
    sprite = huntAnimator.first;
    species = -1;
    while (sprite) {
        if (sprite != marker) {
            species = sprite->kind - firstAnimalKind;
            if (species != tumbleweed && (sprite->kind < 0 || sprite->kind == 2) &&
                    PtInRect(marker->current.position, &sprite->current.destination)) {
                if (sprite->kind < 0) {
                    /* Rabbit and squirrel keep their chance of reappearing.
                       For other species reduce both the weight in the draw and
                       the total used for the next random choice. */
                    if (species != rabbit && species != squirrel) {
                        reduction = animalChance[species] / 2;
                        animalChance[species] -= reduction;
                        if (lastHuntMile != displayGame->totalMiles && animalChance[species] == 1) {
                            ++reduction;
                            --animalChance[species];
                        }
                        huntChanceTotal -= reduction;
                    }
                    huntPounds += minimumWeight[species] + GameRandom(weightVariation[species]);
                    sprite->stepOrFloor = 229 - marker->current.position.v;
                    if (sprite->stepOrFloor < marker->current.position.v)
                        sprite->stepOrFloor = marker->current.position.v;
                    sprite->kind += 14;
                    ++huntHits;
                    StopEffect();
                    PlayEffect(9003);
                }
                return;
            }
        }
        sprite = sprite->next;
    }
}

void ResetHunt(void)
{
    short delay;

    /* The release never reads this delay. These lines are a best guess. */
    if (colorDisplay)
        delay = 2;
    else
        delay = 4;
    changeHuntScene = false;
    huntHits = 0;
    animalCount = 0;
    huntAttemptLimit = displayGame->records[displayGame->slots[localSlot]].supplies[bullets];
    if (huntAttemptLimit > 20)
        huntAttemptLimit = 20;
    AddHuntScenery(4, 2, 2, -1);
    animalCount = 0;
}

/* Choose a single scenery frame and start it offscreen. The groups
   starting at frames 4 and 12 also save a random point in the field. */
void AddHuntScenery(short first, short choices, short kind, short mode)
{
    SpriteState *sprite;
    short frame, x, y;

    frame = GameRandom(choices) + first;
    sprite = CreateSprite(&huntAnimator, 0, 0, huntFrames, 0, 20, mode);
    SetFrameRange(sprite, frame, frame, frame, UpdateHuntScenery);
    sprite->kind = kind;
    x = GameRandom(494 - (sprite->current.destination.right - sprite->current.destination.left)) + 9;
    y = GameRandom(111 - (sprite->current.destination.bottom - sprite->current.destination.top)) + 114;
    if (first == 4 || first == 12) {
        sceneryX = x;
        sceneryY = y;
    }
    ShiftSprite(sprite, 0, -30 - sprite->current.position.h, -30 - sprite->current.position.v);
}

void UpdateHuntScenery(SpriteState *sprite)
{
    if (!sprite->current.visible)
        ShowSprite(sprite);
    if (changeHuntScene) {
        HideSprite(sprite);
        sprite->remove = 1;
    }
}

/* The bottom of the sprite determines drawing order. Kind 2 uses
   a point five pixels above its bottom. Skip kind zero when comparing
   depths, but include it in the list position passed to InsertSprite. */
void OrderHuntSprite(Animator *animator, SpriteState *sprite)
{
    short index = 0;
    short bottom;
    SpriteState *other;

    bottom = sprite->current.destination.bottom;
    if (sprite->kind == 2)
        bottom -= 5;
    UnlinkSprite(animator, sprite);
    other = animator->first;
    while (other) {
        if (other->kind && bottom > other->current.destination.bottom) {
            InsertSprite(animator, sprite, index);
            return;
        }
        other = other->next;
        ++index;
    }
    AppendSprite(animator, sprite);
}

#pragma segment Message

void LoadMessageSegment(void)
{
}

/* Attach the journal and its scroll bar to the dialog. When the thumb
   moves, use the old and new top lines to determine what to redraw. */
unsigned long MessageAction(ItemHandle item, ItemEvent *event)
{
    short old;
    ItemHandle bar;

    switch (event->kind) {
    case openItem:
        if (!(**item).data)
            return DIALOG_RESOURCE(journalStyle, 5500);
        SetItemSize(item, 1, 12);
        SetDPItem(item, 1, JournalPanel, 0);
        bar = FindItem(item, 2);
        if (!(**item).suspendCount)
            ResumeIndexedItem(item, 2);
        (**bar).action = ScrollAction;
        break;
    case clickItem:
        if (event->detail.where.h == 2 && event->detail.where.v == 129) {
            old = journalPage.firstLine;
            journalPage.firstLine = GetCtlValue(journalBar);
            ScrollJournal(FindItem(item, 1), old, journalPage.firstLine);
        }
        break;
    case closeItem:
        break;
    default:
        return 0;
    }
    return 1;
}

/* Journal events use kind zero. A new party posts its opening
   inventory on the first timer tick. On closing export the text
   after processing the last arrivals. */
unsigned long JournalPanel(ItemHandle item, ItemEvent *event)
{
    DatedEvent resumed;
    DatedSupplies opening;
    Record *party;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            journalPanel = item;
            if (journalState.firstMessage == journalState.endMessages) {
                InitJournalPanel(item);
                openedJournal = 1;
            } else
                RebuildJournal();

            /* Install the journal receiver before announcing a resumed trip
               so the notice can be added to the restored history. */
            PktAddFilter(0, ReceiveJournal);
            if (resumedJournal) {
                resumedJournal = 0;
                resumed.year = game->year;
                resumed.month = game->month;
                resumed.day = game->day;
                resumed.detail = game->captain;
                resumed.event = 60;
                SendMessage(0, broadcast, 0, &resumed, sizeof(resumed), true);
            }
            StartTimer(item, 15);
        } else
            openedJournal = 0;
        break;
    case tickItem:
        UpdateJournal(item);
        /* Only a new journal needs a starting inventory. Send it once
           on the first timer update, then keep appending changes. */
        if (openedJournal) {
            party = &displayGame->records[displayGame->slots[localSlot]];
            opening.year = displayGame->year;
            opening.month = displayGame->month;
            opening.day = displayGame->day;
            opening.supplies.kind = 68;
            opening.supplies.slot = localSlot;
            opening.supplies.oxen = party->supplies[0];
            opening.supplies.clothes = party->supplies[1];
            opening.supplies.stock = party->supplies[2];
            opening.supplies.wheels = party->supplies[3];
            opening.supplies.axles = party->supplies[4];
            opening.supplies.tongues = party->supplies[5];
            opening.supplies.food = party->supplies[6];
            opening.supplies.fresh = party->supplies[7];
            opening.supplies.cents = party->cents;
            SendMessage(0, broadcast, 0, &opening, sizeof(opening), true);
            openedJournal = 0;
        }
        break;
    case clickItem:
        return 0;
    case keyItem:
        return 0;
    case drawItem:
        if (journalPage.lastPage != GetCtlMax(journalBar))
            SetCtlMax(journalBar, journalPage.lastPage);
        if (journalPage.firstLine != GetCtlValue(journalBar))
            SetCtlValue(journalBar, journalPage.firstLine);
        DrawJournal(item, journalPage.firstLine, journalPage.firstLine + pageLines);
        break;
    case closeItem:
        RemoveHandler(0);
        StopTimer(item);
        UpdateJournal(0);
        /* If the local slot is already empty, recover its saved wagon
           record before formatting the final export. */
        if (displayGame->slots[localSlot] == 255) {
            displayGame->slots[localSlot] = savedGame->slots[localSlot];
            displayGame->records[displayGame->slots[localSlot]] =
                savedGame->records[savedGame->slots[localSlot]];
        }
        if (modelText)
            ExportMessages(modelText);
        ClearJournal();
        journalPanel = 0;
        break;
    default:
        return 0;
    }
    return 1;
}

/* A page button advances seven lines, leaving one line in common. */
unsigned long ScrollAction(ItemHandle item, ItemEvent *event)
{
    short next;
    ControlHandle control;

    if (event->kind == clickItem && event->detail.where.v == event->detail.where.h) {
        /* The CD fetches the control here but uses only the part code. */
        control = (ControlHandle)(**item).data;
        switch (event->detail.where.h) {
        case inUpButton:
            next = journalPage.firstLine - 1;
            break;
        case inDownButton:
            next = journalPage.firstLine + 1;
            break;
        case inPageUp:
            next = journalPage.firstLine - 7;
            break;
        case inPageDown:
            next = journalPage.firstLine + 7;
            break;
        }
        if (next > journalPage.lastPage)
            next = journalPage.lastPage;
        if (next < 0)
            next = 0;
        ScrollJournal(journalItem, journalPage.firstLine, next);
        return true;
    }
    return false;
}

/* Journal events arrive with a 16-byte fragment header. Round the
   payload up to an even length and retain the length before the data. */
void ReceiveJournal(Ptr bytes)
{
    short length;
    Fragment *header;
    Ptr payload;

    if (displayGame->flags != 0) {
        header = (Fragment *)bytes;
        payload = (Ptr)((Fragment *)bytes + 1);
        if (!AcceptSender(header->source, header->sourceRoute))
            return;
        length = header->length - sizeof(Fragment);
        if ((length & 1) != 0)
            ++length;
        if (activeJournal->next + length + 1 >= activeJournal->limit) {
            ++activeJournal->dropped;
            return;
        }
        *(short *)activeJournal->next = length;
        activeJournal->next += 2;
        if (length == 2)
            *(short *)activeJournal->next = *(short *)payload;
        else if (length == 4)
            *(long *)activeJournal->next = *(long *)payload;
        else
            BlockMove(payload, (Ptr)activeJournal->next, length);
        activeJournal->next += length;
    }
}

/* Discard the old index and any waiting packets on leaving the panel. */
void ClearJournal(void)
{
    journalState.endMessages = journalState.firstMessage;
    journalState.changes.indexCount = journalState.changes.discardedBytes = 0;
    journalState.changes.discardedEntries = journalState.changes.discardedLines = 0;
    journalState.changes.previousLine = journalState.changes.messageCount = 0;
    journalState.totalLines = 0;
    journalState.lastDate = 0;
    firstQueue.next = firstQueue.start;
    secondQueue.next = secondQueue.start;
}

/* Drain the queued events in order, inserting a heading when the date
   advances. Reset the write position so the buffer can be reused. */
void ProcessJournal(JournalQueue *queue)
{
    long date;
    unsigned char *packet;

    if (queue->dropped > 0)
        queue->dropped = 0;
    packet = queue->start;
    while (packet < queue->next) {
        date = *(long *)(packet + 2);
        if (date > journalState.lastDate)
            AddHeading(date);
        packet = SaveEntry(packet);
    }
    queue->next = queue->start;
}

/* Free about a quarter of the buffer at an eight-record boundary.
   Shift all byte offsets, line numbers and cached records together. */
void TrimJournal(void)
{
    short blocks, i, lines, bytes, records;
    long size;
    unsigned char *start;
    short *offset, *line;
    Message *message;

    blocks = journalState.changes.indexCount / 4;
    if (1 > blocks)
        blocks = 1;
    bytes = journalState.entryOffsets[blocks];
    lines = journalState.entryLines[blocks];
    records = blocks * 8;
    start = journalState.firstMessage + bytes;
    size = journalState.endMessages - start;
    BlockMove((Ptr)start, (Ptr)journalState.firstMessage, size);
    size = (Ptr)&journalState.entryLines[journalState.changes.indexCount] - (Ptr)&journalState.entryLines[blocks];
    BlockMove((Ptr)&journalState.entryLines[blocks], (Ptr)journalState.entryLines, size);
    BlockMove((Ptr)&journalState.entryOffsets[blocks], (Ptr)journalState.entryOffsets, size);
    /* Offsets and line numbers in the copied index still refer to
       the old start of the journal. Make the first survivor line zero. */
    offset = journalState.entryOffsets;
    line = journalState.entryLines;
    i = journalState.changes.indexCount - blocks;
    while (i) {
        *line -= lines;
        ++line;
        *offset -= bytes;
        ++offset;
        --i;
    }
    for (i = 0; i < visibleCount; ++i) {
        message = &visibleEntries[i];
        message->entryIndex -= records;
        message->firstLine -= lines;
        message->data -= bytes;
    }
    /* A negative line now identifies a cached message that was discarded. */
    i = 0;
    while (visibleEntries[i].firstLine < 0 && i < visibleCount)
        ++i;
    if (i) {
        size = (visibleCount - i) * sizeof(Message);
        BlockMove((Ptr)&visibleEntries[i], (Ptr)visibleEntries, size);
        visibleCount -= i;
    }
    journalState.endMessages -= bytes;
    journalState.changes.messageCount -= records;
    journalState.totalLines -= lines;
    journalState.changes.indexCount -= blocks;
    journalState.changes.discardedBytes += bytes;
    journalState.changes.discardedEntries += records;
    journalState.changes.discardedLines += lines;
    if (!journalState.changes.previousLine)
        journalState.changes.previousLine = journalPage.firstLine - lines;
    else
        journalState.changes.previousLine -= lines;
    journalPage.firstLine -= lines;
    journalPage.lastPage -= lines;
    if (!(**journalItem).suspendCount) {
        SetCtlMax(journalBar, journalPage.lastPage);
        SetCtlValue(journalBar, journalPage.firstLine);
    }
    /* The heading may still be waiting for its first message.
       Move its text pointer only if the heading survived. */
    if (pendingHeading) {
        pendingIndex -= lines;
        if (pendingIndex < 0)
            pendingHeading = 0;
        else
            pendingHeading -= bytes;
    }
}

/* The CD starts at length + 1, including the byte after the text.
   Supply a full Str255 with this byte initialized. Length 255 wraps the
   byte counter to zero and skips the loop. */
void Lowercase(Str255 text)
{
    unsigned char i;
    unsigned char *p;

    i = text[0] + 1;
    p = &text[i];

    while (i) {
        *p = (*p >= 'A' && *p <= 'Z') ? *p + ('a' - 'A') : *p;
        --i;
        --p;
    }
}

/* Save arrivals while the other queue is being read. Include any
   records received during that pass before updating the display. */
void UpdateJournal(ItemHandle item)
{
    short oldCount;
    unsigned char *oldEnd;

    if (firstQueue.start != firstQueue.next) {
        oldCount = journalState.changes.messageCount;
        oldEnd = journalState.endMessages;
        activeJournal = &secondQueue;
        ProcessJournal(&firstQueue);
        activeJournal = &firstQueue;
        if (secondQueue.start != secondQueue.next)
            ProcessJournal(&secondQueue);
        if (item)
            AppendEntries(item, journalState.changes.messageCount - (oldCount - journalState.changes.discardedEntries),
                          oldEnd - journalState.changes.discardedBytes);
    }
}

/* A queued packet carries a length and a four-byte date before the
   event. The saved journal keeps only the event, padded to a word. */
unsigned char *SaveEntry(unsigned char *packet)
{
    long length;
    short payload;

    payload = *(short *)packet - 4;
    packet += 6;
    length = NextMsg(packet) - packet;
    if (journalState.endMessages + length >= journalState.firstMessage + journalBytes)
        TrimJournal();
    if (length == 2)
        *(short *)journalState.endMessages = *(short *)packet;
    else if (length == 4)
        *(long *)journalState.endMessages = *(long *)packet;
    else
        BlockMove((Ptr)packet, (Ptr)journalState.endMessages, length);
    if ((journalState.changes.messageCount & 7) == 0) {
        journalState.entryOffsets[journalState.changes.indexCount] = journalState.endMessages - journalState.firstMessage;
        ++journalState.changes.indexCount;
    }
    journalState.endMessages += length;
    ++journalState.changes.messageCount;
    return packet + payload;
}

/* Store the date twice because SaveEntry strips the packet date. The
   second copy survives in the journal as part of heading 120. */
void AddHeading(long date)
{
    JournalHeading heading;

    heading.date = date;
    heading.length = 10;
    heading.kind = 120;
    heading.detail = 0;
    heading.headingDate = date;
    SaveEntry((unsigned char *)&heading);
    journalState.lastDate = date;
}

/* Recreate the index after restoring a journal. Retain the old end
   offset when moving the pointers to the live buffers. */
void RebuildJournal(void)
{
    short bottom;
    unsigned char *entry;
    Message message;
    Rect bounds;
    GrafPtr saved;

    if (journalPanel) {
        InitJournalPanel(journalPanel);
        journalState.endMessages = journalData + (journalState.endMessages - journalState.firstMessage);
        journalState.firstMessage = journalData;
        journalState.entryOffsets = recordOffsets;
        journalState.entryLines = lineOffsets;
        entry = journalState.firstMessage;
        journalState.totalLines = 0;
        journalState.changes.indexCount = 0;
        journalState.changes.messageCount = 0;
        while (entry < journalState.endMessages) {
            if ((journalState.changes.messageCount & 7) == 0) {
                journalState.entryOffsets[journalState.changes.indexCount] = entry - journalState.firstMessage;
                journalState.entryLines[journalState.changes.indexCount] = journalState.totalLines;
                ++journalState.changes.indexCount;
            }
            ReadEntry(journalPanel, false, &entry, &journalState.changes.messageCount, &journalState.totalLines, &message);
        }
        /* The CD copies the bounds at 0a1a before switching ports. */
        bounds = (**journalItem).bounds;
        GetPort(&saved);
        SetPort(trailPort);
        bottom = journalState.totalLines - pageLines < 0 ? 0 : journalState.totalLines - pageLines;
        if (!(**journalItem).suspendCount)
            SetCtlMax(journalBar, bottom);
        journalPage.lastPage = bottom;
        ScrollJournal(journalItem, -1, bottom);
        SetPort(saved);
    }
}

/* Apply the journal style only long enough to measure line height.
   The scrollbar is the second child of the same parent. */
void InitJournalPanel(ItemHandle item)
{
    ItemStyle saved;
    ItemHandle bar;

    visibleCount = 0;
    pendingHeading = 0;
    UseItemStyle(item, &saved);
    GetFontInfo(&journalFont);
    UseItemStyle(0, &saved);
    lineHeight = journalFont.ascent + journalFont.descent + journalFont.leading;
    journalItem = item;
    bar = FindItem((**item).parent, 2);
    journalBar = (ControlHandle)(**bar).data;
    journalPage.firstLine = journalPage.lastPage = 0;
    firstQueue.next = firstQueue.start;
    secondQueue.next = secondQueue.start;
}

/* Draw only the exposed interval. Wrapped lines use a 12-pixel
   hanging indent and the positions computed by WrapMessage. */
void DrawJournal(ItemHandle item, short start, short stop)
{
    short part, line;
    Point pen;
    short i;
    ItemStyle saved;
    Message *message;

    if (!(**item).suspendCount) {
        UseItemStyle(item, &saved);
        pen.v = (**item).bounds.top + journalFont.leading + journalFont.ascent + 3;
        pen.h = (**item).bounds.left + 3;
        for (i = 0; i < visibleCount; ++i) {
            message = &visibleEntries[i];
            for (part = 0; part < message->lineCount; ++part) {
                line = message->firstLine + part;
                if (line < journalPage.firstLine)
                    continue;
                if (line < start) {
                    pen.v += lineHeight;
                    continue;
                }
                if (line >= stop) {
                    UseItemStyle(0, &saved);
                    return;
                }
                MoveTo(pen.h + (part == 0 ? 0 : 12), pen.v);
                TextFace(message->face);
                DrawText(message->text, message->lineStart[part],
                         message->lineStart[part + 1] - message->lineStart[part]);
                pen.v += lineHeight;
            }
        }
        UseItemStyle(0, &saved);
    }
}

/* A day heading with no visible events can be deferred. If a
   visible entry arrives for that day, return the heading first
   and leave the entry for the caller's next pass. */
Boolean ReadEntry(ItemHandle item, Boolean indexed, unsigned char **entry,
                  short *index, short *line, Message *message)
{
    Boolean visible;

    visible = !SkipMessage(*entry);
    if (!indexed) {
        if (**entry == 120 || (pendingHeading && pendingIndex >= *index))
            pendingHeading = 0;
        else if (visible && pendingHeading) {
            FormatMessage(item, pendingHeading, pendingIndex, line, message);
            pendingHeading = 0;
            return true;
        }
    }
    if (visible) {
        if (item)
            FormatMessage(item, *entry, *index, line, message);
    } else if (**entry == 120 && !indexed) {
        pendingHeading = *entry;
        pendingIndex = *index;
    }
    ++*index;
    *entry = NextMsg(*entry);
    return visible;
}

/* Seek to the closest index at or before the requested line. */
void ReadRange(ItemHandle item, short first, short stop, Message *destination, short *count)
{
    short block;
    unsigned char *entry;
    short index, line;

    stop = stop < journalState.totalLines ? stop : journalState.totalLines;
    *count = 0;
    block = journalState.changes.indexCount - 1;
    while (block >= 0) {
        if (first >= journalState.entryLines[block])
            break;
        --block;
    }
    entry = journalState.firstMessage + journalState.entryOffsets[block];
    index = block * 8;
    line = journalState.entryLines[block];
    while (stop > line) {
        if (ReadEntry(item, true, &entry, &index, &line, destination)) {
            ++*count;
            ++destination;
        }
    }
}

/* Fill the newly exposed lines below the last cached message. Only
   entries that ReadEntry makes visible take up a cache slot. */
void ReadFollowing(ItemHandle item, short stop, Message *last, Message *destination, short *count)
{
    unsigned char *entry;
    short index, line;

    *count = 0;
    entry = NextMsg(last->data);
    index = last->entryIndex + 1;
    line = last->firstLine + last->lineCount;
    while (stop > line && entry < journalState.endMessages) {
        if (ReadEntry(item, false, &entry, &index, &line, destination)) {
            ++destination;
            ++*count;
        }
    }
}

/* Collect newly visible entries. Follow the bottom if it was already
   on screen, otherwise allow 900 ticks for reading older messages. */
void AppendEntries(ItemHandle item, short added, unsigned char *entry)
{
    long size;
    short count, keep, excess, oldBottom;
    Message *incoming;
    Message *source, *target;
    short index;

    incoming = (Message *)NewPtr((cacheEntries + 1) * sizeof(Message) + 64);
    count = 0;
    index = journalState.changes.messageCount - added;
    while (entry < journalState.endMessages) {
        /* Read into one extra slot. A hidden record can then be skipped
           without displacing the oldest visible entry. */
        if (count == cacheEntries + 1) {
            BlockMove((Ptr)&incoming[1], (Ptr)incoming, cacheEntries * sizeof(Message));
            --count;
        }
        /* The index counts every eighth record, even if ReadEntry
           produces no visible text for it. */
        if ((index & 7) == 0)
            journalState.entryLines[index / 8] = journalState.totalLines;
        if (ReadEntry(item, false, &entry, &index, &journalState.totalLines, &incoming[count]))
            ++count;
    }
    oldBottom = journalPage.lastPage;
    journalPage.lastPage = journalState.totalLines - pageLines > 0 ? journalState.totalLines - pageLines : 0;
    if (!(**item).suspendCount)
        SetCtlMax(journalBar, journalPage.lastPage);
    if (count > 0 && oldBottom == journalPage.firstLine) {
        keep = count > cacheEntries ? cacheEntries : count;
        excess = visibleCount + keep - cacheEntries;
        if (excess > 0) {
            source = &visibleEntries[excess];
            target = visibleEntries;
            size = (visibleCount - excess) * sizeof(Message);
            BlockMove((Ptr)source, (Ptr)target, size);
            visibleCount -= excess;
        }
        target = &visibleEntries[visibleCount];
        source = count <= cacheEntries ? incoming : &incoming[1];
        size = keep * sizeof(Message);
        BlockMove((Ptr)source, (Ptr)target, size);
        visibleCount += keep;
        FollowJournal(item);
    } else if (journalState.changes.discardedLines && journalState.changes.discardedLines > journalState.changes.previousLine) {
        ScrollJournal(item, journalState.changes.previousLine, journalPage.lastPage);
    } else if (count > 0) {
        /* Stay on an older page for 15 seconds after the last scroll. */
        if (scrollTick + 900 < TickCount())
            ScrollJournal(item, journalPage.firstLine, journalPage.lastPage);
    }
    journalState.changes.discardedBytes = journalState.changes.discardedEntries = 0;
    journalState.changes.discardedLines = journalState.changes.previousLine = 0;
    DisposePtr((Ptr)incoming);
}

/* Reuse the overlapping part of the 18-record cache. A long jump
   seeks through the index. For a short jump read only the missing
   records above or below the cache. A negative old line requests
   a full redraw. */
void ScrollJournal(ItemHandle item, short old, short next)
{
    short first, stop, shift, kept;
    Message incoming[cacheEntries];
    short count;
    Message *last;
    Rect bounds;
    RgnHandle exposed;

    scrollTick = TickCount();
    if (old == next)
        return;
    if (visibleCount) {
        first = visibleEntries[0].firstLine;
        last = &visibleEntries[visibleCount - 1];
        stop = last->firstLine + last->lineCount;
    }
    if (!visibleCount || next + pageLines <= first || next + (pageLines - cacheEntries) >= stop) {
        visibleCount = 0;
        ReadRange(item, next, next + pageLines, visibleEntries, &visibleCount);
    } else if (next < first || next > stop - pageLines) {
        /* Scrolling back inserts records at the front. Scrolling forward
           appends them and may push the oldest records out of the cache. */
        if (next < first) {
            count = 0;
            ReadRange(item, next, first, incoming, &count);
            kept = cacheEntries <= count + visibleCount ? cacheEntries : count + visibleCount;
            BlockMove((Ptr)visibleEntries, (Ptr)&visibleEntries[count],
                      (kept - count) * sizeof(Message));
            BlockMove((Ptr)incoming, (Ptr)visibleEntries, count * sizeof(Message));
            visibleCount = kept;
        } else {
            ReadFollowing(item, next + pageLines, &visibleEntries[visibleCount - 1],
                          incoming, &count);
            if (cacheEntries < visibleCount + count) {
                kept = visibleCount + count - cacheEntries;
                visibleCount -= kept;
                BlockMove((Ptr)&visibleEntries[kept], (Ptr)visibleEntries,
                          visibleCount * sizeof(Message));
            }
            BlockMove((Ptr)incoming, (Ptr)&visibleEntries[visibleCount],
                      count * sizeof(Message));
            visibleCount += count;
        }
    }
    journalPage.firstLine = next;
    if ((**item).suspendCount)
        return;
    if (next != GetCtlValue(journalBar))
        SetCtlValue(journalBar, next);
    bounds = (**item).bounds;
    if (old < 0) {
        EraseRect(&bounds);
        DrawJournal(item, next, next + pageLines);
        return;
    }
    /* ScrollRect moves pixels. Leave the three-pixel margins in place
       and draw only the journal lines newly exposed by the move. */
    shift = (old - next) * lineHeight;
    bounds.top += 3;
    bounds.bottom = (**item).bounds.bottom - 3;
    exposed = NewRgn();
    ScrollRect(&bounds, 0, shift, exposed);
    DisposeRgn(exposed);
    if (next > old)
        DrawJournal(item, old + pageLines > next ? old + pageLines : next, next + pageLines);
    else
        DrawJournal(item, next, old < next + pageLines ? old : next + pageLines);
}

/* Follow newly appended rows. Scroll the retained text and paint
   only the uncovered lines unless this is the first full page. */
void FollowJournal(ItemHandle item)
{
    short next, old, shift;
    Rect bounds;
    RgnHandle exposed;

    old = journalPage.firstLine;
    next = journalPage.lastPage;
    journalPage.firstLine = next;
    if ((**item).suspendCount)
        return;
    if (next != GetCtlValue(journalBar))
        SetCtlValue(journalBar, next);
    shift = (old - next) * lineHeight;
    if (!shift) {
        DrawJournal(item, next, next + pageLines);
        return;
    }
    bounds = (**item).bounds;
    bounds.top += 3;
    bounds.bottom = (**item).bounds.bottom - 3;
    exposed = NewRgn();
    ScrollRect(&bounds, 0, shift, exposed);
    DisposeRgn(exposed);
    if (!old)
        DrawJournal(item, next, next + pageLines);
    else
        DrawJournal(item, old + pageLines > next ? old + pageLines : next, next + pageLines);
}

/* Format an entry for either the journal panel or export. The panel
   also needs the first line, line breaks and emphasis for each row. */
void FormatMessage(ItemHandle item, unsigned char *entry, short index,
                   short *line, Message *message)
{
    enum { firstStory = 0 };
    unsigned char *text;

    ResetMessage(message);
    text = message->text;
    if (*entry == 120)
        JournalDate(text, entry);
    /* Convert the zero-based story code to a one-based STR# index. */
    else if (*entry >= firstStory && *entry <= 19)
        GetIndString(text, 1501, (unsigned char)(*entry - (firstStory - 1)));
    else if (*entry >= 20 && *entry <= 62) {
        JournalEvent(text, entry);
        if ((entry[1] & 31) == localSlot) {
            switch (*entry) {
            case 23: case 24: case 26: case 27: case 29:
            case 34: case 35: case 37: case 38: case 39:
            case 40: case 41: case 42: case 53: case 54:
            case 55: case 56: case 57: case 58: case 59:
                game->flags &= ~trainMoving;
                message->face = bold;
                break;
            }
        }
    } else if (*entry >= 63 && *entry <= 69) {
        JournalSupplies(text, entry);
        if ((entry[1] & 31) == localSlot) {
            switch (*entry) {
            case 64: case 65: case 66:
                game->flags &= ~trainMoving;
                message->face = bold;
                break;
            }
        }
    } else if (*entry >= 70 && *entry <= 84) {
        JournalTrade(text, entry);
        if (*entry == 71)
            message->face = bold;
    } else if (*entry >= 85 && *entry <= 95) {
        JournalProposal(text, entry);
        if (*entry == 88)
            message->face = bold;
    } else if (*entry >= 105 && *entry <= 111)
        JournalDecision(text, entry);
    else if (*entry >= 118 && *entry <= 119) {
        JournalNote(text, (WagonNote *)entry);
        if ((entry[1] & 31) != localSlot)
            message->face = bold;
    } else
        text[0] = 0;
    /* The original punctuation test includes the characters between
       Z and a and stops before lowercase z. */
    if (text[text[0]] >= 'A' && text[text[0]] < 'z')
        AppendChar(text, '.');
    message->entryIndex = index;
    message->firstLine = *line;
    message->data = entry;
    if (item)
        WrapMessage(item, message);
    *line += message->lineCount;
}

/* These MPW headers do not define offsetof. The text starts immediately
   after the kind and sender bytes. */
#define noteTextOffset ((long)&((WagonNote *)0)->text)

/* Keep a date heading only when the day has a visible event.
   For a private note the sender and each listed recipient see
   the entry. Other wagons skip it. */
Boolean SkipMessage(unsigned char *entry)
{
    WagonPair *pair;
    short remaining;

    if (*entry == 120) {
        entry = NextMsg(entry);
        while (entry < journalState.endMessages) {
            if (*entry == 120)
                break;
            if (!SkipMessage(entry))
                return false;
            entry = NextMsg(entry);
        }
        return true;
    }
    if ((*entry >= 63 && *entry <= 69 && *entry != 65) ||
        *entry == 25 || *entry == 20 || *entry == 36 ||
        *entry == 43 || *entry == 105) {
        return !((entry[1] & 31) == localSlot);
    }
    if (*entry >= 106 && *entry <= 109 && entry[1] == 130) {
        return (entry[2] & 31) != localSlot;
    }
    /* Events 71 and 72 are public. Event 80 is shown to the
       other wagons. The rest are visible to the pair involved. */
    if (*entry >= 70 && *entry <= 84) {
        pair = (WagonPair *)entry;
        if (*entry == 71 || *entry == 72 ||
            (*entry == 80 && pair->first != localSlot && pair->second != localSlot) ||
            (*entry != 80 && (pair->first == localSlot || pair->second == localSlot)))
            return false;
        return true;
    }
    if (*entry == 118) {
        if ((entry[1] & 31) == localSlot)
            return false;
        entry += noteTextOffset;
        entry += *entry + 1;
        remaining = *entry;
        ++entry;
        while (remaining) {
            if (*entry == localSlot)
                return false;
            ++entry;
            --remaining;
        }
        return true;
    }
    return false;
}

/* Step over one journal entry. Message 119 carries text and 118
   also carries a Pascal-style list of recipients. Records start on
   word boundaries, including after a variable-length payload.
   The CD tests both ends of the first two ranges separately. */
unsigned char *NextMsg(unsigned char *message)
{
    unsigned char *next = message;

    if (*message == 120)
        next += 6;
    else if (*message >= 0 && *message <= 19)
        next += 2;
    else if (*message >= 20 && *message <= 62)
        next += 2;
    else if (*message >= 63 && *message <= 69)
        next += 18;
    else if (*message >= 70 && *message <= 84)
        next += 12;
    else if (*message >= 85 && *message <= 95)
        next += 4;
    else if (*message >= 105 && *message <= 111)
        next += 4;
    else if (*message == 119) {
        next += noteTextOffset;
        next += *next + 1;
    } else if (*message == 118) {
        next += noteTextOffset;
        next += *next + 1;
        next += *next + 1;
    } else {
        ReportError(1, nextRoutine);
        next += 2;
    }
    if (((next - message) & 1) != 0)
        ++next;
    return next;
}

/* A Pascal string stores its length in byte zero. Leave a full 255-byte
   string unchanged so the length cannot wrap. */
void AppendChar(Str255 text, unsigned char c)
{
    unsigned char length = text[0];

    if (length != 255) {
        ++length;
        text[length] = c;
        text[0] = length;
    }
}

/* Add a single quantity to a list. The singular units start eight
   positions after their plural forms. Cash already includes cents. */
void AppendSupply(Str255 text, short item, long amount)
{
    Str255 label;

    if (amount) {
        label[0] = 0;
        if (text[0] != 0) {
            GetIndString(label, 1500, 8);
            AppendString(label, text);
        }
        /* The CD uses index 15 for the special item, even though
           the resource also has a separate entry at 17. */
        if (item == noItem) {
            GetIndString(label, 3011, 15);
            AppendString(label, text);
        } else if (item == cash) {
            AppendChar(text, '$');
            FormatMoney(amount, label);
            AppendString(label, text);
        } else if (amount == 1) {
            FormatAmount(amount, label);
            AppendChar(label, ' ');
            AppendString(label, text);
            GetIndString(label, 3011, item + 9);
            AppendString(label, text);
        } else {
            FormatAmount(amount, label);
            AppendString(label, text);
            GetIndString(label, 1500, 7);
            AppendString(label, text);
            GetIndString(label, 3011, item + 1);
            AppendString(label, text);
        }
    }
}

/* Scan a nonempty Pascal string backward for the last comma followed by
   a space. Return its one-based position, or zero if no such pair occurs. */
short LastComma(ConstStr255Param text)
{
    short i;

    i = text[0] - 1;
    text = &text[text[0]] - 1;
    for (; i > 0; --i, --text)
        if (*text == ',' && text[1] == ' ')
            break;
    return i;
}

/* Most event records pack the wagon into the low five bits of
   detail and a member, item or count into the high three. Journey
   milestones instead use the whole byte for a slot or landmark. */
void JournalEvent(Str255 text, unsigned char *entry)
{
    short number;
    Str255 value;

    text[0] = 0;
    /* Event 20 maps to the first entry in the message lists.
       Choose wording for the local wagon or another leader below. */
    if (*entry == 25 || *entry == 20)
        GetIndString(text, 1502, *entry - 19);
    else if ((*entry >= 21 && *entry <= 24) || *entry == 35) {
        if ((entry[1] & 31) == localSlot)
            GetIndString(text, 1502, *entry - 19);
        else {
            GetIndString(text, 1522, *entry - 19);
            InsertLeader(text, entry[1], true);
        }
    } else if ((*entry >= 26 && *entry <= 29) ||
               (*entry >= 36 && *entry <= 42) ||
               (*entry >= 52 && *entry <= 59)) {
        GetIndString(text, 1502, *entry - 19);
        if (*entry == 53) {
            /* Drowning reports count people instead of naming one. */
            number = (entry[1] >> 5) & 7;
            NumToString(number, value);
            ReplaceString(lossCountKey, text, value);
            if (number > 1)
                CopyString(membersEnding, value);
            else
                CopyString(oneEnding, value);
            ReplaceString(pluralKey, text, value);
            if ((entry[1] & 31) == localSlot)
                CopyString(yourWagon, value);
            else {
                number = entry[1] & 31;
                LeaderName(value, number);
                AppendString(possessiveEnding, value);
            }
            ReplaceString(ownerKey, text, value);
        } else
            InsertMember(text, entry[1]);
    } else if (*entry >= 30 && *entry <= 34) {
        if ((entry[1] & 31) == localSlot)
            GetIndString(text, 1502, *entry - 19);
        else {
            GetIndString(text, 1522, *entry - 19);
            InsertLeader(text, entry[1], true);
        }
        /* The upper three bits name the part. Skip the eight plural
           entries to get its singular name. */
        GetIndString(value, 3011, ((entry[1] >> 5) & 7) + 9);
        ReplaceString(partKey, text, value);
    } else if (*entry == 43) {
        GetIndString(text, 1502, *entry - 19);
        GetIndString(value, 3010, ((entry[1] >> 5) & 7) + 1);
        Lowercase(value);
        ReplaceString(rationKey, text, value);
    } else if (*entry == partyGone) {
        /* For a departing party the local wagon uses list 1522
           and the other wagons use 1502, reversing the usual order. */
        if ((entry[1] & 31) == localSlot)
            GetIndString(text, 1522, *entry - 19);
        else {
            GetIndString(text, 1502, *entry - 19);
            InsertLeader(text, entry[1], true);
        }
    } else if (*entry == 45) {
        if (displayGame->count == 1)
            GetIndString(text, 1502, 27);
        else
            GetIndString(text, 1502, *entry - 19);
        GetIndString(value, 3002, entry[1] + 1);
        ReplaceString(stopKey, text, value);
    } else if (*entry == 50) {
        if (entry[1] == 255)
            GetIndString(text, 1522, *entry - 19);
        else {
            GetIndString(text, 1502, *entry - 19);
            ReplaceString(resumeKey, text, displayGame->leaderNames[entry[1]]);
        }
        NumToString(displayGame->count, value);
        ReplaceString(resumedCountKey, text, value);
    } else if (*entry == 60) {
        GetIndString(text, 1522, *entry - 19);
    } else if (*entry == 61 || *entry == 62) {
        GetIndString(text, 1502, *entry - 19);
    } else if (*entry == 48) {
        if (displayGame->slotCount == 1)
            GetIndString(text, 1500, 11);
        else if (entry[1] == 255)
            GetIndString(text, 1522, *entry - 19);
        else {
            GetIndString(text, 1502, *entry - 19);
            ReplaceString(startKey, text, displayGame->leaderNames[entry[1]]);
        }
        NumToString(displayGame->slotCount, value);
        ReplaceString(startingCountKey, text, value);
    } else if (*entry == 49) {
        GetIndString(text, 1502, *entry - 19);
        InsertLeader(text, entry[1], true);
    } else if (*entry == 51) {
        GetIndString(text, 1502, *entry - 19);
        ReplaceString(vanishedKey, text, displayGame->leaderNames[entry[1]]);
    }
}

/* Event 120 separates days in the journal. Mac Roman 0245 is a bullet. */
void JournalDate(Str255 text, unsigned char *entry)
{
    DateHeading *date;
    Str255 number, month;

    date = (DateHeading *)entry;
    CopyString(dateBullet, text);
    GetIndString(month, 3014, date->month);
    AppendString(month, text);
    AppendChar(text, ' ');
    NumToString(date->day, number);
    AppendString(number, text);
    AppendString(dateComma, text);
    NumToString(date->year, number);
    AppendString(number, text);
    AppendString(dateEnd, text);
}

/* Expand a wagon's proposal. Rest has distinct templates for an
   unspecified length, one day and multiple days. */
void JournalProposal(Str255 text, unsigned char *entry)
{
    Str255 choice;
    Proposal *proposal;

    GetIndString(text, 1506, *entry - 84);
    proposal = (Proposal *)entry;
    InsertLeader(text, entry[1], true);
    if (*entry == 88) {
        if (proposal->choice == 0) {
            GetIndString(text, 1526, 5);
            InsertLeader(text, entry[1], true);
        } else if (proposal->choice != 1) {
            NumToString(proposal->choice, choice);
            ReplaceString(daysKey, text, choice);
        } else {
            GetIndString(text, 1526, *entry - 84);
            InsertLeader(text, entry[1], true);
        }
    } else if (*entry == 89) {
        GetIndString(choice, 3009, proposal->choice + 1);
        Lowercase(choice);
        ReplaceString(paceKey, text, choice);
    } else if (*entry == 92) {
        GetIndString(choice, 1500, 3);
        ReplaceString(groupKey, text, choice);
        LeaderName(choice, proposal->choice);
        ReplaceString(leaveKey, text, choice);
    } else if (*entry == 93) {
        if (!proposal->choice)
            GetIndString(choice, 1500, 9);
        else
            GetIndString(choice, 1500, 10);
        ReplaceString(ruleKey, text, choice);
    }
}

/* The journal counts teams of oxen, rounding up. Insert the
   conjunction before the last item in a multi-item list. */
void JournalSupplies(Str255 text, unsigned char *entry)
{
    short comma;
    SupplyNotice *notice;
    Str255 items, conjunction;

    notice = (SupplyNotice *)entry;
    items[0] = 0;
    if (notice->oxen > 0)
        AppendSupply(items, 0, (notice->oxen + 1) / 2);
    if (notice->clothes > 0)
        AppendSupply(items, 1, notice->clothes);
    if (notice->stock > 0)
        AppendSupply(items, 2, notice->stock);
    if (notice->wheels > 0)
        AppendSupply(items, 3, notice->wheels);
    if (notice->axles > 0)
        AppendSupply(items, 4, notice->axles);
    if (notice->tongues > 0)
        AppendSupply(items, 5, notice->tongues);
    if (notice->food > 0)
        AppendSupply(items, 6, notice->food);
    if (notice->fresh > 0)
        AppendSupply(items, 7, notice->fresh);
    if (notice->cents > 0)
        AppendSupply(items, cash, notice->cents);
    comma = LastComma(items);
    if (comma > 0) {
        GetIndString(conjunction, 1500, 5);
        InsertString(conjunction, items, comma);
    }
    if ((entry[1] & 31) != localSlot ||
        (items[0] == 0 && (*entry == 63 || *entry == 66))) {
        GetIndString(text, 1523, *entry - 62);
        InsertLeader(text, entry[1], true);
    } else {
        GetIndString(text, 1503, *entry - 62);
        ReplaceString(itemsKey, text, items);
    }
}

/* A local note names its sole recipient or gives the recipient
   count. The public form has no recipient list. */
void JournalNote(Str255 text, WagonNote *note)
{
    short list;
    unsigned char *recipients;
    Str255 name;

    list = 1504;
    if ((note->slot & 31) != localSlot)
        list += 20;
    if (note->kind == 118) {
        recipients = (unsigned char *)note + noteTextOffset;
        recipients += recipients[0] + 1;
        if (recipients[0] == 1) {
            GetIndString(text, list, 3);
            if ((note->slot & 31) == localSlot) {
                LeaderName(name, recipients[1]);
                ReplaceString(recipientKey, text, name);
            }
        } else {
            GetIndString(text, list, 1);
            NumToString(recipients[0], name);
            ReplaceString(numberKey, text, name);
        }
    } else
        GetIndString(text, list, 2);
    if (list != 1504)
        InsertLeader(text, note->slot, true);
    ReplaceString(noteKey, text, note->text);
}

#undef noteTextOffset

/* Select the wording for the two sides of a trade. A third wagon
   can see the parties to a completed trade without the amounts. */
void JournalTrade(Str255 text, unsigned char *entry)
{
    TradeNotice *trade;
    Str255 label;

    label[0] = emptyTradeLabel[0];
    trade = (TradeNotice *)entry;
    if (trade->second == localSlot) {
        GetIndString(text, 1505, *entry - 69);
        if (*entry >= 72)
            InsertLeader(text, trade->first, true);
    } else if (trade->first == localSlot) {
        GetIndString(text, 1525, *entry - 69);
        if (*entry >= 71)
            InsertLeader(text, trade->second, true);
    } else if (trade->kind == 72) {
        GetIndString(text, 1505, 11);
        LeaderName(label, trade->first);
        ReplaceString(firstKey, text, label);
        LeaderName(label, trade->second);
        ReplaceString(secondKey, text, label);
        return;
    } else {
        GetIndString(text, 1525, *entry - 69);
        if (*entry >= 71)
            InsertLeader(text, trade->second, true);
    }
    AppendSupply(label, trade->items & 15, trade->requested);
    ReplaceString(requestedKey, text, label);
    if (*entry >= 72) {
        label[0] = 0;
        AppendSupply(label, (trade->items >> 4) & 15, trade->payment);
        ReplaceString(paymentKey, text, label);
    }
}

/* The first byte selects the result or the vote's opening phrase.
   For votes the next two bytes describe the decision and its value. */
void JournalDecision(Str255 text, unsigned char *entry)
{
    Decision *decision;
    Str255 value;

    decision = (Decision *)entry;
    /* Record types start at 105, while string list entries start at 1. */
    GetIndString(text, 1507, *entry - 104);
    if (*entry == 105) {
        NumToString(decision->choice, value);
        ReplaceString(weightKey, text, value);
    } else if (*entry == 110) {
        if (displayGame->count == 1)
            GetIndString(value, 1500, 2);
        else
            GetIndString(value, 1500, 12);
        ReplaceString(trainKey, text, value);
        /* For a blocked wagon this byte holds its slot. */
        InsertLeader(text, decision->action, false);
        if ((entry[1] & 31) == localSlot)
            GetIndString(value, 3020, decision->choice);
        else
            GetIndString(value, 3019, decision->choice);
        AppendString(value, text);
    } else if (*entry == 111) {
        GetIndString(text, 1507, 24);
    } else {
        switch (decision->action) {
        case 1:
            GetIndString(value, 1507, 7);
            AppendString(value, text);
            break;
        case 2:
            GetIndString(value, 1507, 8);
            AppendString(value, text);
            break;

        /* The destination choice is a zero-based landmark index. */
        case 66:
            if (decision->choice < 17) {
                GetIndString(value, 1507, 9);
                AppendString(value, text);
            }
            GetIndString(value, 3002, decision->choice + 1);
            AppendString(value, text);
            break;

        /* The crossing choice occupies the high three bits. */
        case 130:
            GetIndString(text, 1507, 10);
            GetIndString(value, 1507, ((decision->choice >> 5) & 7) + 11);
            ReplaceString(crossingKey, text, value);
            break;
        case 3:
            GetIndString(value, 1507, 15);
            AppendString(value, text);
            break;
        case 4:
            if (decision->choice == 1) {
                GetIndString(value, 1507, 16);
                AppendString(value, text);
            } else {
                GetIndString(value, 1507, 17);
                AppendString(value, text);
                NumToString(decision->choice, value);
                ReplaceString(durationKey, text, value);
            }
            break;
        case 5:
            GetIndString(value, 1507, 18);
            AppendString(value, text);
            GetIndString(value, 3009, decision->choice + 1);
            Lowercase(value);
            ReplaceString(speedKey, text, value);
            break;
        case 6:
            GetIndString(value, 1507, 20);
            AppendString(value, text);
            break;
        case 10:
            GetIndString(value, 1507, 19);
            AppendString(value, text);
            break;
        case 7:
            GetIndString(value, 1507, 21);
            AppendString(value, text);
            ReplaceString(captainKey, text, displayGame->leaderNames[decision->choice]);
            break;
        case 8:
            GetIndString(value, 1507, 22);
            AppendString(value, text);
            if (decision->choice == 255)
                GetIndString(value, 1500, 9);
            else
                GetIndString(value, 1500, 10);
            ReplaceString(governmentKey, text, value);
            break;
        case 9:
            GetIndString(value, 1507, 23);
            AppendString(value, text);
            InsertLeader(text, decision->choice, false);
            break;
        case 17:
            GetIndString(value, 1507, 26);
            AppendString(value, text);
            break;
        }
    }
}

/* Mark this cache slot unused with negative entry and line numbers, then
   clear the old text, style and line breaks. */
void ResetMessage(Message *message)
{
    short i;

    message->entryIndex = -1;
    message->firstLine = -1;
    message->data = 0;
    message->text[0] = 0;
    message->face = normal;
    message->lineCount = 0;
    for (i = 4; i >= 0; --i)
        message->lineStart[i] = 0;
}

/* The low five bits select a wagon and the high three select a traveler.
   Name local travelers individually and identify other wagons by their
   leader. */
void InsertMember(Str255 text, unsigned char detail)
{
    unsigned char slot, member;
    Str255 person, leader;

    slot = detail & 31;
    member = (detail >> 5) & 7;
    if (slot == localSlot) {
        if (member == 0) {
            LeaderName(person, localSlot);
            ReplaceString(leaderKey, text, person);
        } else
            ReplaceString(companionKey, text,
                    displayGame->records[displayGame->slots[localSlot]].names[member - 1]);
    } else {
        GetIndString(person, 1500, 1);
        LeaderName(leader, slot);
        ReplaceString(wagonKey, person, leader);
        ReplaceString(personKey, text, person);
    }
}

/* Use "You" for the local player, lowercasing it inside a sentence. */
void InsertLeader(Str255 text, unsigned char detail, Boolean initial)
{
    Str255 name;

    if ((detail & 31) == localSlot) {
        GetIndString(name, 1500, 2);
        if (!initial)
            name[1] = (name[1] >= 'A' && name[1] <= 'Z') ? name[1] + ('a' - 'A') : name[1];
        ReplaceString(localKey, text, name);
    } else {
        LeaderName(name, detail & 31);
        ReplaceString(otherKey, text, name);
    }
}

/* Save each line's first Pascal-string index. Use cumulative glyph
   positions for wrapping and end the fourth line with an ellipsis
   if there is no room for the rest. */
void WrapMessage(ItemHandle item, Message *message)
{
    unsigned char pos;
    short limit, width;
    short offsets[256];
    ItemStyle saved;

    if (message->text[0] == 0) {
        message->lineCount = 0;
        return;
    }
    UseItemStyle(item, &saved);
    TextFace(message->face);
    width = message->text[0];
    MeasureText(width, &message->text[1], offsets);
    UseItemStyle(0, &saved);
    width = (**item).bounds.right - (**item).bounds.left - 6;
    limit = width;
    message->lineCount = 0;
    message->lineStart[0] = 1;
    pos = 1;
    while (pos <= message->text[0] && message->lineCount < 4) {
        while (limit > offsets[pos] && pos <= message->text[0] && message->text[pos] != '\n')
            ++pos;
        if (pos <= message->text[0]) {
            if (message->text[pos] != '\n') {
                do {
                    --pos;
                } while (message->text[pos] != ' ');
            }
            ++pos;
        }
        if (message->lineCount >= 3 && limit <= offsets[message->text[0]]) {
            pos = message->text[0];
            while (limit < offsets[pos])
                --pos;
            pos -= 3;
            message->text[0] = pos;
            AppendChar(message->text, 0xc9);
        }
        ++message->lineCount;
        message->lineStart[message->lineCount] = pos;
        limit = offsets[pos] + width - 15;
    }
}

#pragma segment Management

void IncorrectPassword(void)
{
    Str255 text;

    GetIndString(text, 3003, 1);
    ShowNote(text);
}

/* Verify the old password and reject a blank replacement. Lock the
   configuration while saving the hint and up to ten password characters. */
void ChangePassword(void)
{
    DialogPtr dialog;
    short item;
    Str255 text;
    short savedState, i;

    dialog = OpenDialog(2044);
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
        for (i = 1; i <= 11 && i <= text[0]; i++)
            settings.password[i] = text[i];
        settings.password[0] = text[0] > 10 ? 10 : text[0];
        GetIText(DialogItem(dialog, 8), settings.passwordHint);
        WriteConfiguration();
        UnlockScores();
        configMode = savedState;
    }
    DisposeDialog(dialog);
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
        key = charCodeMask & event->message;
        if (key == returnKey || key == enterKey) {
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

void MissingPassword(void)
{
    Str255 text;

    GetIndString(text, 3003, 2);
    ShowWarning(text);
}

/* Disable the four settings commands and restore the menu item that lets
   the user enable management again. */
void DisableManagement(void)
{
    MenuHandle menu;
    Str255 label;
    short item;

    menu = GetMenu(1004);
    item = 4;
    for (; item <= 7; item++)
        DisableItem(menu, item);
    GetIndString(label, 1004, 1);
    SetItem(menu, 2, label);
    managementEnabled = false;
}

void EnableManagement(void)
{
    DialogPtr dialog;
    short item, error;
    Str255 text, company, second, third;
    MenuHandle menu;
    Handle resource;

    if (demonstration) {
        /* The demo shows the publisher notice in place of the password
           dialog. Both paths leave two menu commands disabled for clients. */
        GetIndString(text, 2102, 1);
        resource = GetResource('MECC', 0);
        if (!resource) {
            ReportError(ResError(), editGetError);
            return;
        }
        CopyString((unsigned char *)&(*resource)[16], company);
        ReleaseResource(resource);
        error = ResError();
        if (error)
            ReportError(error, editReleaseError);
        DisposHandle(resource);
        GetIndString(second, 2102, 2);
        GetIndString(third, 2102, 3);
        ParamText(text, company, second, third);
        dialog = OpenDialog(2106);
        SetDefaultButton(dialog, 2, 3);
        ModalDialog(0, &item);
        DisposeDialog(dialog);
        menu = GetMenu(1004);
        if (configMode != networkUser) {
            EnableItem(menu, 4);
            EnableItem(menu, 5);
        }
        EnableItem(menu, 6);
        EnableItem(menu, 7);
        GetIndString(text, 1004, 2);
        SetItem(menu, 2, text);
        managementEnabled = true;
    } else {
        dialog = OpenDialog(2041);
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
                    menu = GetMenu(1004);
                    if (configMode != networkUser) {
                        EnableItem(menu, 4);
                        EnableItem(menu, 5);
                    }
                    EnableItem(menu, 6);
                    EnableItem(menu, 7);
                    GetIndString(text, 1004, 2);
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
        DisposeDialog(dialog);
        if (item == 1)
            WarnNetworkUser();
    }
}

/* The CONF resource holds two score tables after the game options.
   Removing entries changes the on-screen list first. Done commits
   those removals, while Original restores the CD's default scores. */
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
    dialog = OpenDialog(2042);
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
                LGetCell(&row, &length, cell, list);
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
            alert = GetResource('ALRT', 2045);
            if (!alert)
                ReportError(ResError(), highScoreOpenError);
            HLock(alert);
            bounds = (Rect *)*alert;
            CenterDialogBounds(bounds);
            HUnlock(alert);
            answer = StopAlert(2045, 0);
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
    DisposeDialog(dialog);
    InvalRect(&trailPort->portRect);
}

/* Rebuild the list with drawing suspended. Each cell stores a four-byte
   score followed by the name bytes without the Pascal length byte. */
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
        LSetCell(&row, name[0] + sizeof(long), cell, list);
    }
    LDoDraw(true, list);
}

/* Reserve room on the right for the score. Shorten the name to fit the
   remaining width and invert the whole row when selected. */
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
        BlockMove(row, &score, sizeof(long));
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

/* The dialog stores its list handle in the window reference field. Draw
   the frame and update the visible rows in the dialog's graphics port. */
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

/* Attach a one-column list to a dialog item. When a custom row drawer is
   supplied, put its address in list definition resource 1. */
ListHandle InstallLegendList(DialogPtr dialog, short item, Boolean scroll,
                             char flags, long draw)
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
    if (draw) {
        definition = GetResource('LDEF', 1);
        if (!definition)
            ReportError(ResError(), listInstallError);
        activeListDefinition = definition;
        ((ListDefinition *)*definition)->draw = (ProcPtr)draw;
    }
    list = LNew(&view, &cells, size, !draw ? 0 : 1, dialog, true, false, false, scroll);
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

/* Detach the dialog's drawing callback before disposing of the list.
   Clear the custom drawing address before releasing the shared list
   definition. */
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
        ((ListDefinition *)*activeListDefinition)->draw = 0;
        ReleaseResource(activeListDefinition);
        activeListDefinition = 0;
    }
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

/* Single users and leaders can adjust scores and timing.
   A network user takes those settings from the leader. */
void NetworkOptions(void)
{
    DialogPtr dialog;
    MenuHandle menu;
    short previous, choice, i;
    short item;
    Str255 text;

    dialog = OpenDialog(2043);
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
    DisposeDialog(dialog);
    menu = GetMenu(1004);
    if (configMode != networkUser) {
        EnableItem(menu, 4);
        EnableItem(menu, 5);
    } else {
        DisableItem(menu, 4);
        DisableItem(menu, 5);
    }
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

/* Show the warning before switching to network user mode. Only the first
   alert button authorizes the change. */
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

void WarnNetworkUser(void)
{
    Str255 text;

    if (configMode == networkUser) {
        GetIndString(text, 3000, 1);
        ShowNote(text);
    }
}

/* Report a click in the drawn hunt duration menu as item 998. Return or
   Enter accepts the dialog and Command-period cancels it. */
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

/* Save the bounds of the hunt duration menu for hit testing. A change in
   duration can redraw just that part of the dialog. */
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
    GetIndString(text, 2048, 1);
    DrawString(text);
    bounds.left += StringWidth(text) + 10;
    EraseRect(&bounds);
    h = bounds.left + 15;
    MoveTo(h, v);
    GetIndString(text, 2048, huntTimeChoice + 1);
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
    Boolean done;
    signed char changed;
    long choice;
    short i, savedState, selected;

    dialog = GetNewDialog(2047, 0, (WindowPtr)-1);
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
                GetIndString(text, 2048, 1);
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
                    GetIndString(text, 2048, huntTimeChoice + 1);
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
    DisposeDialog(dialog);
}

#pragma segment Model

/* Active slots contain a valid record index or the empty marker 255. */
Boolean HasOccupation(const Model *model, short occupation)
{
    short i = 0;
    short slot;
    Boolean found = false;
    const Record *record;

    while (i < model->slotCount) {
        slot = model->slots[i];
        if (slot != 255) {
            record = &model->records[slot];
            if (record->occupation == occupation) {
                found = true;
                break;
            }
        }
        ++i;
    }
    return found;
}

/* Clamp all three source counts in place before copying. Even a model
   with no stored records includes space for the first record in the copy. */
void CopyModel(Model *model, Model *copy)
{
    long size;

    if (model->count > maxRecords)
        model->count = maxRecords;
    if (model->slotCount > maxRecords)
        model->slotCount = maxRecords;
    if (model->recordCount > maxRecords)
        model->recordCount = maxRecords;
    if (model->recordCount > 0)
        size = sizeof(Model) - (maxRecords - model->recordCount) * sizeof(Record);
    else
        size = sizeof(Model) - (maxRecords - 1) * sizeof(Record);
    BlockMove(model, copy, size);
}

/* The Pascal strings passed to ReportError preserve this function's
   name. Eight pending slots hold either session commands or events. */
void ModelIdle(void)
{
    short i, error;
    MenuHandle menu;
    Boolean snowy, wet, raining;
    short foodIndex = 0, snowFoodIndex = 0;
    Str255 first, company, last;
    short button;
    Handle resource;
    DialogPtr dialog;

    /* Past the third stop, show the demonstration notice and end
       the session. The three text parameters come from STR# and MECC. */
    if (demonstration && sessionState > 1 && displayGame->landmark > 2) {
        GetIndString(first, 2102, 1);
        resource = GetResource('MECC', 0);
        if (!resource) {
            ReportError(ResError(), readRoutine);
            return;
        }
        CopyString((unsigned char *)&(*resource)[16], company);
        ReleaseResource(resource);
        if ((error = ResError()) != 0)
            ReportError(error, releaseRoutine);
        DisposHandle(resource);
        GetIndString(last, 2102, 2);
        ParamText(first, company, last, emptyParameter);
        dialog = OpenDialog(2106);
        SetDefaultButton(dialog, 2, 3);
        ModalDialog(0, &button);
        DisposDialog(dialog);
        EndSession();
    }

    /* Consume each nonempty slot once, including unrecognized kinds. */
    if (pendingCount > 0) {
        for (i = 0; i < 8; ++i) {
            if (pendingEvents[i].kind != 0) {
                switch (pendingEvents[i].kind) {
                case 1:
                    BeginHunt();
                    break;
                case 3:
                    /* Set the departure date in both copies of the game. */
                    game->month = pendingEvents[i].detail;
                    if (game->month == 3)
                        game->totalSnow = GameRandom(1200);
                    game->totalRain = (8 - game->month) * 100 + GameRandom(100);
                    game->weather = 0;
                    game->temperature = RollTemperature();
                    displayGame->startMonth = displayGame->month = game->startMonth = game->month;
                    game->day = pendingEvents[i].first;
                    displayGame->startDay = displayGame->day = game->startDay = game->day;
                    sessionState = 2;
                    menu = GetMHandle(1001);
                    EnableItem(menu, 4);
                    EnableItem(menu, 2);
                    EnableItem(menu, 6);
                    EnableItem(menu, 7);
                    if (displayGame->host == sender && displayGame->hostRoute == senderRoute) {
                        /* Both paths continue to the trail. */
                    }
                    /* Fall through. */
                case 4:
                    OpenTrail();
                    break;
                case 6:
                    sessionState = 0;
                    CloseAction(MessageAction);
                    QueueAction(EndingAction);
                    break;
                case 7:
                    if (pendingEvents[i].first == sender && pendingEvents[i].second == senderRoute)
                        SaveJourney();
                    EndSession();
                    break;
                case 8:
                    if (pendingEvents[i].first == sender && pendingEvents[i].second == senderRoute)
                        SaveJourney();
                    QuitApplication();
                    break;
                case 9:
                    sessionState = 0;
                    displayGame->flags = 0;
                    savedGame->flags = 0;
                    CopyModel(savedGame, displayGame);
                    CloseAction(MessageAction);
                    QueueAction(FinalAction);
                    SetSessionValue(0);
                    break;
                case 10:
                    BeginRafting();
                    break;
                case 13:
                    picturesActive = false;
                    deathNotice = 1;
                    game->flags &= ~trainMoving;
                    if (!crossingActive) {
                        QueueAction(DeathAction);
                        QueueAction(NoticeAction);
                    }
                    break;
                case partyNotice:
                    /* The first two tests can be true together. Snowy uses
                       accumulated snow, while wet tests today's weather. */
                    snowy = displayGame->totalSnow > 0;
                    wet = displayGame->weather > 1;
                    raining = displayGame->weather == rainWeather
                           || displayGame->weather == downpour;
                    currentEvent.flag = false;
                    currentEvent.selection = 255;
                    currentEvent.priority = false;
                    currentEvent.regional = currentEvent.alternateSound = false;
                    currentEvent.second = 0;
                    currentEvent.event = pendingEvents[i].detail;
                    switch (currentEvent.event) {
                    case brokenArm:
                        switch (pendingEvents[i].first) {
                        case 0:
                            currentEvent.selection = 18;
                            break;
                        case 1:
                            if (wet)
                                currentEvent.selection = 61;
                            else if (snowy)
                                currentEvent.selection = 52;
                            else
                                currentEvent.selection = 17;
                            break;
                        }
                        currentEvent.sound = 4001;
                        break;
                    case brokenPart:
                        switch (pendingEvents[i].first) {
                        case 3:
                            if (snowy)
                                currentEvent.selection = 56;
                            else
                                currentEvent.selection = 21;
                            break;
                        case 4:
                            if (snowy)
                                currentEvent.selection = 59;
                            else
                                currentEvent.selection = 19;
                            break;
                        case 5:
                            if (snowy)
                                currentEvent.selection = 58;
                            else
                                currentEvent.selection = 20;
                            currentEvent.second = 68;
                            break;
                        }
                        currentEvent.sound = 4012;
                        break;
                    case 37:
                        currentEvent.selection = 60;
                        switch (pendingEvents[i].first) {
                        case 3: currentEvent.second = 19; break;
                        case 4: currentEvent.second = 66; break;
                        case 5: currentEvent.second = 16; break;
                        case 6: currentEvent.second = 45; break;
                        case 7: currentEvent.second = 21; break;
                        }
                        currentEvent.sound = 4001;
                        break;
                    case heavyFog:
                        currentEvent.selection = 0;
                        currentEvent.sound = 4005;
                        currentEvent.alternateSound = true;
                        break;
                    case hailStorm:
                        currentEvent.selection = 8;
                        currentEvent.sound = 4003;
                        currentEvent.alternateSound = true;
                        break;
                    case findFood:
                        /* Cycle within this batch of pending events. */
                        if (snowy) {
                            snowFoodIndex++;
                            if (snowFoodIndex > 2)
                                snowFoodIndex = 1;
                            switch (snowFoodIndex) {
                            case 1: currentEvent.selection = 32; break;
                            case 2: currentEvent.selection = 34; break;
                            }
                        } else {
                            foodIndex++;
                            if (foodIndex > 6)
                                foodIndex = 1;
                            switch (foodIndex) {
                            case 1: currentEvent.selection = 28; break;
                            case 2: currentEvent.selection = 29; break;
                            case 3: currentEvent.selection = 30; break;
                            case 4: currentEvent.selection = 31; break;
                            case 5: currentEvent.selection = 33; break;
                            case 6: currentEvent.selection = 35; break;
                            }
                        }
                        currentEvent.sound = 4000;
                        break;
                    case oxWanders:
                        if (snowy)
                            currentEvent.selection = 39;
                        else
                            currentEvent.selection = 10;
                        currentEvent.sound = 4001;
                        break;
                    case lostTrail:
                        if (snowy)
                            currentEvent.selection = 55;
                        else
                            currentEvent.selection = 54;
                        currentEvent.sound = 4001;
                        break;
                    case lostMember:
                        if (wet)
                            currentEvent.selection = 42;
                        else if (snowy)
                            currentEvent.selection = 40;
                        else
                            currentEvent.selection = 41;
                        currentEvent.sound = 4001;
                        break;
                    case wrongTrail:
                        if (snowy)
                            currentEvent.selection = 53;
                        else
                            currentEvent.selection = 47;
                        currentEvent.sound = 4001;
                        break;
                    case roughTrail:
                        if (snowy)
                            currentEvent.selection = 57;
                        else
                            currentEvent.selection = 46;
                        currentEvent.sound = 4001;
                        break;
                    case impassableTrail:
                        if (snowy)
                            currentEvent.selection = 27;
                        else
                            currentEvent.selection = 7;
                        currentEvent.sound = 4001;
                        currentEvent.flag = true;
                        break;
                    case sickOx:
                        if (snowy)
                            currentEvent.selection = 45;
                        else
                            currentEvent.selection = 6;
                        currentEvent.sound = 4001;
                        break;
                    case deadOx:
                        if (raining)
                            currentEvent.selection = 22;
                        else if (wet)
                            currentEvent.selection = 24;
                        else if (snowy)
                            currentEvent.selection = 23;
                        else
                            currentEvent.selection = 25;
                        currentEvent.sound = 4001;
                        break;
                    case snakeBite:
                        currentEvent.selection = 2;
                        currentEvent.second = 61;
                        currentEvent.sound = 4007;
                        currentEvent.alternateSound = true;
                        break;
                    case snowboundWagon:
                        /* Unlike snowboundTrain, leave the sound unchanged. */
                        currentEvent.selection = 44;
                        break;
                    case snowboundTrain:
                        currentEvent.selection = 44;
                        currentEvent.sound = 4001;
                        break;
                    case blizzard:
                        currentEvent.selection = 14;
                        currentEvent.second = 20;
                        currentEvent.sound = 4002;
                        currentEvent.alternateSound = true;
                        break;
                    case severeStorm:
                        currentEvent.selection = 50;
                        currentEvent.sound = 4004;
                        currentEvent.alternateSound = true;
                        currentEvent.flag = true;
                        break;
                    /* Each regional notice remembers its own last stop. */
                    case noWater:
                        if (game->landmark != waterLandmark) {
                            waterLandmark = game->landmark;
                            if (wet && snowy)
                                currentEvent.selection = 37;
                            else if (snowy)
                                currentEvent.selection = 36;
                            else
                                currentEvent.selection = 38;
                            currentEvent.sound = 4001;
                            currentEvent.regional = true;
                        }
                        break;
                    case noGrass:
                        if (game->landmark != grassLandmark) {
                            grassLandmark = game->landmark;
                            if (snowy)
                                currentEvent.selection = 13;
                            else
                                currentEvent.selection = 11;
                            currentEvent.sound = 4001;
                            currentEvent.regional = true;
                        }
                        break;
                    case badWater:
                        if (game->landmark != badWaterLandmark) {
                            badWaterLandmark = game->landmark;
                            if (wet)
                                currentEvent.selection = 12;
                            else if (snowy)
                                currentEvent.selection = 15;
                            else
                                currentEvent.selection = 4;
                            currentEvent.sound = 4001;
                            currentEvent.regional = true;
                        }
                        break;
                    case wildFruit:
                        if (game->landmark != fruitLandmark) {
                            fruitLandmark = game->landmark;
                            currentEvent.selection = 26;
                            currentEvent.sound = 4000;
                            currentEvent.regional = true;
                        }
                        break;
                    case dustStorm:
                        currentEvent.selection = 3;
                        currentEvent.sound = 4001;
                        break;
                    case foundWagon:
                        if (snowy)
                            currentEvent.selection = 51;
                        else
                            currentEvent.selection = 49;
                        currentEvent.sound = 4000;
                        break;
                    case theft:
                        if (snowy)
                            currentEvent.selection = 43;
                        else
                            currentEvent.selection = 5;
                        currentEvent.sound = 4001;
                        currentEvent.flag = true;
                        break;
                    case wagonFire:
                        if (snowy)
                            currentEvent.selection = 48;
                        else
                            currentEvent.selection = 1;
                        currentEvent.sound = 4001;
                        currentEvent.flag = true;
                        break;
                    case spoiledFood:
                        currentEvent.selection = 62;
                        currentEvent.sound = 4001;
                        break;
                    case 70:
                        /* End of day. Use the picture selected so far. */
                        if (picturesActive && chosenEvent.selection != 255)
                            ShowEventPicture(10200, 20200, &chosenEvent);
                        break;
                    }
                    /* A priority choice wins over an ordinary notice.
                       A regional choice replaces only another regional
                       picture or an empty selection. */
                    if (currentEvent.selection != 255) {
                        switch (currentEvent.event) {
                        case sickOx: case deadOx: case brokenArm: case brokenLeg: case snakeBite:
                        case wagonDisabled: case noOxen: case 37: case 38: case 39:
                        case 40: case 41: case 42: case 53: case illnessDeath:
                        case snakeDeath: case 56: case 57: case 58: case 59:
                            chosenEvent = currentEvent;
                            chosenEvent.priority = true;
                            break;
                        default:
                            if (currentEvent.regional) {
                                if (chosenEvent.selection == 255 || chosenEvent.regional)
                                    chosenEvent = currentEvent;
                            } else if (!chosenEvent.priority)
                                chosenEvent = currentEvent;
                            break;
                        }
                    }
                    break;
                }
                pendingEvents[i].kind = 0;
                --pendingCount;
            }
        }
    }
}

void LoadModelSegment(void)
{
}

/* Copy the departure settings into the model. Initialize all
   32 records, including unused ones. Month and day come from setup. */
void InitTravel(void)
{
    short member, slot;
    Record *party;

    game->ticksPerDay = settings.ticksPerDay;
    game->option580 = settings.option580;
    game->option581 = settings.option581;
    game->option582 = settings.option582;
    game->huntTimeIndex = settings.huntTimeIndex;
    game->allowWagonTalk = settings.allowWagonTalk;
    game->host = sender;
    game->hostRoute = senderRoute;
    game->pauseSlot = 255;
    game->year = 1848;
    game->startMonth = game->month;
    game->startDay = game->day;
    game->pace = 0;
    game->restDays = 0;
    game->delay = 0;
    game->recordCount = game->slotCount = game->count;
    game->captain = 255;
    game->widthTensOfFeet = 0;
    game->depthHalfFeet = 0;
    game->weatherZone = 0;
    game->weather = GameRandom(3);
    game->temperature = RollTemperature();
    /* The CD clears totalSnow twice, on either side of totalRain. */
    game->totalSnow = 0;
    game->totalRain = 0;
    game->totalSnow = 0;
    game->snow = 0;
    game->rain = 0;
    game->landmark = -1;
    game->milesLeft = 0;
    game->legLength = 0;
    game->milesToday = 0;
    game->totalMiles = 0;
    game->routeChoice = 0;
    party = game->records;
    for (slot = 0; slot < maxRecords; ++slot, ++party) {
        game->slots[slot] = slot;
        party->wagonFlags = party->extraFlags = 0;
        party->rations = 0;
        party->members = party->living;
        party->groupHealth = party->shortageCarryover = 0;
        party->dailyHealthRisk = 0;
        for (member = 0; member < 5; ++member) {
            party->healthCondition[member] = healthyMember;
            party->recoveryDays[member] = 0;
        }
        party->requestedItem = 255;
    }
}

/* Remove the handlers for model snapshots, commands and party
   events. Remove the retrace task before freeing the clock. */
void CloseModel(void)
{
    RemoveHandler(1);
    RemoveHandler(2);
    RemoveHandler(7);
    if (modelClock) {
        VRemove((QElemPtr)&modelClock->task);
        DisposPtr((Ptr)modelClock);
    }
    if (incomingGame)
        DisposPtr((Ptr)incomingGame);
    if (pendingEvents)
        DisposPtr((Ptr)pendingEvents);
    if (modelText) {
        TEDispose(modelText);
        modelText = 0;
    }
}

/* One wagon can stop the train. Check for missing oxen or spare parts,
   shopping, hunting or a wagon marked as blocked. */
Boolean CheckPartySupplies(void)
{
    short slot;
    short index;
    Record *party;

    for (slot = 0; slot < displayGame->slotCount; ++slot) {
        index = displayGame->slots[slot];
        if (index != 255) {
            party = &displayGame->records[index];
            if (!party->supplies[oxen])
                return true;
            if (party->wagonFlags != 0) {
                if ((party->wagonFlags & wagonShopping)
                    || (party->wagonFlags & wagonBlocked)
                    || (party->wagonFlags & wagonHunting)
                    || ((party->wagonFlags & needOx) && !party->supplies[oxen])
                    || ((party->wagonFlags & needWheel) && !party->supplies[wheels])
                    || ((party->wagonFlags & needAxle) && !party->supplies[axles])
                    || ((party->wagonFlags & needTongue) && !party->supplies[tongues]))
                    return true;
            }
        }
    }
    return false;
}

/* Queue a six-byte event in the first empty slot. A full queue
   discards the event without changing the pending count. */
void ReceiveEvent(Ptr bytes)
{
    PartyEvent *event;
    short i;
    Fragment *message;

    if (displayGame->flags != 0) {
        message = (Fragment *)bytes;
        if (!AcceptSender(message->source, message->sourceRoute))
            return;
        event = (PartyEvent *)(bytes + sizeof(Fragment));
        for (i = 0; i < 8; ++i) {
            if (pendingEvents[i].kind == 0) {
                pendingEvents[i] = *event;
                ++pendingCount;
                break;
            }
        }
    }
}

/* Message type 7 carries two bytes for the event and its detail,
   followed by two signed words. The recipient and route select who
   receives it. */
void SendPartyEvent(unsigned char recipient, short route, unsigned char kind,
                    unsigned char detail, short first, short second)
{
    PartyEvent message;

    message.kind = kind;
    message.detail = detail;
    message.first = first;
    message.second = second;
    SendMessage(7, recipient, route, &message, sizeof(message), true);
}

/* Assemble up to eight fragments in part order. Apply the model
   only when every part has arrived and the serials never decrease.
   The game assumes valid part numbers and payload lengths. */
void ReceiveModel(Ptr bytes)
{
    Fragment *message;
    unsigned char part, ready;
    unsigned char count, host;
    short hostRoute;

    if (displayGame->flags != 0) {
        message = (Fragment *)bytes;
        part = message->part - 1;
        receivedParts[part] = true;
        fragmentSerial[part] = message->serial;
        BlockMove(bytes + sizeof(Fragment), (Ptr)incomingGame + part * maxPayload,
                  message->length - sizeof(Fragment));

        for (part = 0; part < message->fragments; ++part) {
            ready = receivedParts[part];
            if (!ready)
                break;
        }
        if (!ready)
            return;
        for (part = 1; part < message->fragments; ++part) {
            if (fragmentSerial[part] < fragmentSerial[part - 1])
                return;
        }

        /* The original reads these three fields before copying the model. */
        count = displayGame->count;
        host = displayGame->host;
        hostRoute = displayGame->hostRoute;
        if (incomingGame->flags == trainFinished) {
            if (AcceptSender(message->source, message->sourceRoute)) {
                incomingGame->flags = 0;
                for (part = 0; part < 8; ++part)
                    receivedParts[part] = false;
                CopyModel(incomingGame, displayGame);
            }
        } else {
            CopyModel(incomingGame, displayGame);
            ++modelUpdates;
            for (part = 0; part < 8; ++part)
                receivedParts[part] = false;
        }
    }
}

/* Send a request from the local wagon to the current host. */
void SendModelCommand(unsigned char command, unsigned char detail, long value, short extra)
{
    ModelCommand request;

    request.command = command;
    request.slot = localSlot;
    request.detail = detail;
    request.value = value;
    request.extra = extra;
    SendMessage(2, displayGame->host, displayGame->hostRoute, &request, sizeof(request), true);
}

/* A type 2 packet carries a model command from a wagon. The command
   byte determines which payload layout follows the common header.
   This code assumes the original game's valid slots and item indices. */
void ReceiveCommand(Ptr bytes)
{
    Fragment *header;
    ModelCommand *request;
    Record *party, *other;
    PartyEvent event;
    unsigned char number;
    short i, index, drowned;
    Boolean lost;
    short result;

    if (game->flags == 0)
        return;
    header = (Fragment *)bytes;
    if (!AcceptSender(header->source, header->sourceRoute))
        return;
    request = (ModelCommand *)(bytes + sizeof(Fragment));

    /* A trade first selects the other party by slot. */
    if (request->command == 40)
        number = game->slots[request->detail];
    else
        number = game->slots[request->slot];
    party = &game->records[number];

    switch (request->command) {
    case 0:
        party->rations = request->detail;
        break;
    case 1:
        party->requestedItem = request->detail;
        party->quantity = request->value;
        party->tradeDays = 21;
        break;
    case 2:
        game->pace = request->detail;
        break;
    case 3:
        game->restDays = request->detail;
        game->flags |= trainResting;
        break;
    case 20: {  /* Apply the signed changes from a purchase. */
        short category;
        Purchase *purchase;

        purchase = (Purchase *)request;
        for (category = 0; category < 8; ++category) {
            party->supplies[category] += purchase->items[category];
        }
        party->cents += purchase->cents;
        if (party->cents < 0)
            party->cents = 0;
        CheckEmptyWagons();
        break;
    }
    case 4:
        game->flags &= ~trainMoving;
        break;
    case 5:
        /* The two alternate routes each bypass a stop. The route bits
           only apply on arrival at the start of that leg. */
        if (!CheckWagonRepairs()) {
            game->routeChoice = request->detail;
            if (game->milesLeft == 0) {
                ++game->landmark;
                if ((game->landmark == 7 && (game->routeChoice & 1))
                    || (game->landmark == 14 && (game->routeChoice & 2))) {
                    game->legLength = game->milesLeft = legMiles[game->landmark].alternate;
                    ++game->landmark;
                } else
                    game->legLength = game->milesLeft = legMiles[game->landmark].normal;
            }
            game->flags |= trainMoving;
            dayTicks = 0;
        } else if (game->milesLeft == 0 && (game->landmark == kansasRiver
                   || game->landmark == bigBlueRiver || game->landmark == greenRiver
                   || game->landmark == snakeRiver)) {
            ++game->landmark;
            game->legLength = game->milesLeft = legMiles[game->landmark].normal;
        }
        break;
    case 16:  /* Suspend movement during a hunt. */
        party->wagonFlags |= wagonHunting;
        game->flags &= ~trainMoving;
        break;
    case 6:   /* Bring back fresh meat and charge for ammunition. */
        party->wagonFlags &= ~wagonHunting;
        party->supplies[freshFood] += request->detail;
        party->supplies[bullets] -= request->value;
        if (!CountFlags(game, -1, wagonHunting, 0)) {
            ++game->restDays;
            game->flags |= trainResting;
        }
        break;
    case 7:
        party->wagonFlags |= wagonShopping;
        break;
    case 8:
        party->wagonFlags &= ~wagonShopping;
        break;
    case 40:
        /* Validate the offer and the other party's capacity before
           taking payment. The oxen quantities are in pairs.
           Supply limits occupy one array of words. Indexing from the
           start of that record gives MPW the CD's word-sized index. */
        if (!skipTrade) {
            Trade *trade;

            trade = (Trade *)request;
            other = party;
            party = &game->records[game->slots[trade->slot]];
            result = dealReady;
            switch (trade->offered) {
            case cash:
                if (party->cents < trade->quantity)
                    result = missingOffer;
                break;
            case oxen:
                if (party->supplies[oxen] < trade->quantity * 2)
                    result = missingOffer;
                else if (other->supplies[oxen] + trade->quantity * 2 > supplyLimits.count[oxen])
                    result = noRoomForOffer;
                break;
            case noItem:
                break;
            default:
                if (party->supplies[trade->offered] < trade->quantity)
                    result = missingOffer;
                else if (other->supplies[trade->offered] + trade->quantity
                         > ((unsigned short *)&supplyLimits)[trade->offered])
                    result = noRoomForOffer;
                break;
            }
            if (result == dealReady) {
                switch (trade->wanted) {
                case cash:
                    if (other->cents < trade->price)
                        result = missingPayment;
                    else {
                        other->cents -= trade->price;
                        party->cents += trade->price;
                    }
                    break;
                case oxen:
                    if (other->supplies[oxen] < trade->price * 2)
                        result = missingPayment;
                    else if (party->supplies[oxen] + trade->price * 2 > supplyLimits.count[oxen])
                        result = noRoomForPayment;
                    else {
                        other->supplies[oxen] -= trade->price * 2;
                        party->supplies[oxen] += trade->price * 2;
                    }
                    break;
                case noItem:
                    break;
                default:
                    if (other->supplies[trade->wanted] < trade->price)
                        result = missingPayment;
                    else if (party->supplies[trade->wanted] + trade->price
                             > ((unsigned short *)&supplyLimits)[trade->wanted])
                        result = noRoomForPayment;
                    else {
                        other->supplies[trade->wanted] -= trade->price;
                        party->supplies[trade->wanted] += trade->price;
                    }
                    break;
                }
                if (result == dealReady) {
                    switch (trade->offered) {
                    case cash:
                        party->cents -= trade->quantity;
                        other->cents += trade->quantity;
                        break;
                    case oxen:
                        party->supplies[oxen] -= trade->quantity * 2;
                        other->supplies[oxen] += trade->quantity * 2;
                        break;
                    case noItem:
                        break;
                    default:
                        party->supplies[trade->offered] -= trade->quantity;
                        other->supplies[trade->offered] += trade->quantity;
                        break;
                    }
                    if (other->requestedItem == trade->offered)
                        other->requestedItem = 255;
                }
            }
        } else
            skipTrade = 0;
        break;
    case 17:
        party->extraFlags |= 16;
        break;
    case 18:
        party->extraFlags &= ~16;
        break;
    case 10:
        /* Each wagon enters the crossing. Only the local slot changes
           the active landmark and stops the travel clock. */
        party->extraFlags |= 2;
        deathNotice = 0;
        crossingDeath = false;
        if (request->slot == localSlot) {
            crossingDeath = false;
            dayTicks = 0;
            ++game->landmark;
            game->legLength = game->milesLeft = legMiles[game->landmark].normal;
            game->flags &= ~trainMoving;
        }
        break;
    case 11:
        party->extraFlags |= 1;
        break;
    case 12:
        /* The first pause request chooses a slot. Later requests get
           the same answer until the last participant resumes. */
        game->flags &= ~trainMoving;
        if (game->pauseSlot != 255)
            SendPartyEvent((unsigned char)request->value, request->extra, 11, game->pauseSlot, 0, 0);
        else {
            if (request->detail != 255)
                game->pauseSlot = request->detail;
            else
                game->pauseSlot = request->slot;
            SendPartyEvent(broadcast, 0, 11, game->pauseSlot, 1, 0);
        }
        break;
    case 13:
        party->wagonFlags |= wagonPaused;
        break;
    case 14:
        party->wagonFlags &= ~wagonPaused;
        if (!CountFlags(game, -1, wagonPaused, 0))
            game->pauseSlot = 255;
        SendPartyEvent(party->recipient, party->route, 12, 0, 0, 0);
        if (game->option581 == 2 && game->pauseSlot == 255)
            game->option581 = 1;
        break;
    case 60: {
        /* A river crossing reports all deaths together. Wait for the
           last wagon before resuming travel or announcing deaths. */
        Crossing *loss;

        party->extraFlags &= ~8;
        party->extraFlags &= ~2;
        game->flags &= ~trainCrossing;
        loss = (Crossing *)request;
        for (i = 0, lost = false; i < 8; ++i) {
            if (party->supplies[i] > loss->lost[i])
                party->supplies[i] -= loss->lost[i];
            else
                party->supplies[i] = 0;
            if (loss->lost[i])
                lost = true;
        }
        if (lost)
            BroadcastSupplies(66, request->slot, loss->lost, 0);
        for (i = 0, drowned = 0; i < 5; ++i) {
            if (loss->drowned[i] && party->healthCondition[i] != dead) {
                party->healthCondition[i] = dead;
                ++drowned;
                --party->living;
            }
        }
        if (drowned) {
            if (party->living == 0)
                RemoveParty(party, request->slot);
            deathNotice = 1;
            crossingDeath = true;
        }
        if (!CountFlags(game, -1, 0, 2)) {
            if (crossingDeath) {
                /* The other five bytes are left untouched on the CD. */
                event.kind = 13;
                SendMessage(7, broadcast, 0, &event, sizeof(event), false);
                crossingDeath = false;
            } else
                game->flags |= trainMoving;
        }
        break;
    }
    case 61: {
        /* This loss report instead calls MemberDeath for each victim. */
        Crossing *loss;

        party->extraFlags &= ~1;
        loss = (Crossing *)request;
        lost = false;
        for (i = 0; i < 8; ++i) {
            if (party->supplies[i] > loss->lost[i])
                party->supplies[i] -= loss->lost[i];
            else
                party->supplies[i] = 0;
            if (loss->lost[i])
                lost = true;
        }
        if (lost)
            BroadcastSupplies(66, request->slot, loss->lost, 0);
        i = 0;
        do {
            if (loss->drowned[i] && party->healthCondition[i] != dead)
                MemberDeath(party, request->slot, i, 53);
            ++i;
        } while (i < 5);
        break;
    }
    case 15:
        party->extraFlags |= 8;
        break;
    case 19: {
        /* Charge every wagon five dollars if possible. The fallback
           chooses the first available item in this exact order.
           A positive food supply can lose ten pounds even below ten. */

        for (i = 0; i < game->slotCount; ++i) {
            index = game->slots[i];
            if (index != 255) {
                if (game->records[index].cents >= 500) {
                    game->records[index].cents -= 500;
                    if (game->records[index].cents < 0)
                        game->records[index].cents = 0;
                } else if (game->records[index].supplies[clothing] > 0)
                    --game->records[index].supplies[clothing];
                else if (game->records[index].supplies[tongues] > 0)
                    --game->records[index].supplies[tongues];
                else if (game->records[index].supplies[axles] > 0)
                    --game->records[index].supplies[axles];
                else if (game->records[index].supplies[wheels] > 0)
                    --game->records[index].supplies[wheels];
                else if (game->records[index].supplies[oxen] > 2)
                    game->records[index].supplies[oxen] -= 2;
                else if (game->records[index].supplies[food] > 0)
                    game->records[index].supplies[food] -= 10;
                else if (game->records[index].supplies[freshFood] > 0)
                    game->records[index].supplies[freshFood] -= 10;
            }
        }
        break;
    }
    }
}

/* Use spares to repair damage in each wagon. Broadcast the first
   wagon that still blocks travel and stop scanning at that point. */
Boolean CheckWagonRepairs(void)
{
    short reason, slot, index;
    Record *party;
    struct {
        unsigned short year;
        unsigned char month, day, event, slot, reason;
    } message;

    reason = 0;
    for (slot = 0; slot < game->slotCount; ++slot) {
        index = game->slots[slot];
        if (index != 255) {
            party = &game->records[index];
            if (!party->supplies[oxen])
                reason = 1;
            else if (party->wagonFlags != 0) {
                if (party->wagonFlags & wagonShopping)
                    reason = 6;
                else if (party->wagonFlags & wagonHunting)
                    reason = 5;
                if (party->wagonFlags & needOx) {
                    if (!party->supplies[oxen])
                        reason = 1;
                    else
                        party->wagonFlags &= ~needOx;
                }
                /* Try all three repairs on this wagon. Each successful repair
                   uses one spare. The last missing part determines the notice. */
                if (party->wagonFlags & needWheel) {
                    if (!party->supplies[wheels])
                        reason = 2;
                    else {
                        party->wagonFlags &= ~needWheel;
                        --party->supplies[wheels];
                    }
                }
                if (party->wagonFlags & needAxle) {
                    if (!party->supplies[axles])
                        reason = 3;
                    else {
                        party->wagonFlags &= ~needAxle;
                        --party->supplies[axles];
                    }
                }
                if (party->wagonFlags & needTongue) {
                    if (!party->supplies[tongues])
                        reason = 4;
                    else {
                        party->wagonFlags &= ~needTongue;
                        --party->supplies[tongues];
                    }
                }
            }
            /* JournalDecision decodes event 110 using the wagon slot and
               the reason code from this scan. */
            if (reason) {
                message.year = game->year;
                message.month = game->month;
                message.day = game->day;
                message.event = 110;
                message.slot = slot;
                message.reason = reason;
                SendMessage(0, broadcast, 0, &message, sizeof(message), true);
                return true;
            }
        }
    }
    return false;
}

/* All three callers pass the source and route. The CD routine
   returns true without inspecting either argument. */
Boolean AcceptSender(unsigned char source, short route)
{
    return true;
}

/* Announce an empty team only once until its flag clears. */
short MinimumOxen(void)
{
    short fewest = 9999;
    short index;
    short slot;
    Record *party;

    for (slot = 0; slot < game->slotCount; ++slot) {
        index = game->slots[slot];
        if (index != 255) {
            party = &game->records[index];
            if (party->supplies[oxen] < fewest)
                fewest = party->supplies[oxen];
            if (!party->supplies[oxen] && !(party->wagonFlags & needOx)) {
                party->wagonFlags |= needOx;
                game->flags &= ~trainMoving;
                BroadcastPartyEvent(noOxen, slot, 0, true);
            }
        }
    }
    return fewest;
}

/* Sum the supplies and cash of the whole train in a single word.
   When the sum is zero, remove occupied slots in reverse order. */
void CheckEmptyWagons(void)
{
    short item, sum, slot, index;
    Record *party;

    sum = 0;
    for (slot = 0; slot < game->slotCount; ++slot) {
        index = game->slots[slot];
        if (index != 255) {
            party = &game->records[index];
            for (item = 0; item < 8; ++item) {
                sum += party->supplies[item];
            }
            sum += party->cents;
        }
    }
    if (!sum) {
        for (slot = game->slotCount - 1; slot >= 0; --slot) {
            index = game->slots[slot];
            if (index != 255) {
                party = &game->records[index];
                RemoveParty(party, slot);
            }
        }
    }
}

/* Round down each category separately before adding food and the
   500-pound base load. */
void UpdateWagonWeights(void)
{
    short index;
    short slot;
    Record *party;

    for (slot = 0; slot < game->slotCount; ++slot) {
        index = game->slots[slot];
        if (index != 255) {
            party = &game->records[index];
            party->weight = party->supplies[clothing] * 300 / 100
                          + party->supplies[bullets] * 10 / 100
                          + party->supplies[wheels] * 4000 / 100
                          + party->supplies[axles] * 7000 / 100
                          + party->supplies[tongues] * 5000 / 100
                          + party->supplies[food] + party->supplies[freshFood] + 500;
        }
    }
}

/* A stop with no miles remaining advances the date only while
   resting. Delays and rests suppress random incidents. */
void AdvanceGame(void)
{
    if (!MinimumOxen())
        game->flags &= ~trainMoving;
    if (game->milesLeft == 0) {
        game->flags &= ~trainMoving;
        if (!(game->flags & trainResting))
            return;
    }
    NextDay();
    if (!(game->flags & (trainResting | trainDelayed)))
        RandomEvents();
    TravelDay();
}

/* Removing the final member also removes this wagon from the train. */
void MemberDeath(Record *party, short slot, short member, short event)
{
    short remaining;

    if (party->groupHealth > 105)
        party->groupHealth = 105;
    party->healthCondition[member] = dead;
    --party->living;
    remaining = party->living;
    if (!remaining)
        RemoveParty(party, slot);
    else
        BroadcastPartyEvent(event, slot, member, true);
}

/* A departing host transfers control to another wagon. Of the
   remaining remote players, choose the lowest recipient number. */
void RemoveParty(Record *party, short slot)
{
    unsigned char recipient;
    short route;
    short i, index;
    unsigned char next;
    short nextRoute;

    BroadcastPartyEvent(partyGone, slot, 0, true);
    SendPartyEvent(party->recipient, party->route, 9, 0, 0, 0);
    game->slots[slot] = 255;
    party->wagonFlags = 0;
    party->extraFlags = 0;
    recipient = party->recipient;
    route = party->route;
    party->recipient = 255;
    party->route = 0;
    --game->count;
    if (game->count < 2 || game->captain == slot)
        game->captain = 255;
    if (recipient == game->host && route == game->hostRoute) {
        next = 255;
        for (i = 0; i < game->slotCount; ++i) {
            index = game->slots[i];
            if (index != 255 && i != localSlot && next > game->records[index].recipient) {
                next = game->records[index].recipient;
                nextRoute = game->records[index].route;
            }
        }
        if (next != 255) {
            game->host = next;
            game->hostRoute = nextRoute;
            game->flags = trainActive;
            SendModel();
        }
    }
    if (game->count < 1)
        game->flags = trainFinished;
}

/* Slot zero is exempt. Each other supply has a separate chance
   of losing anything from zero through the entire amount on hand. */
void RollSupplyLoss(short chance, Record *party, short *lost)
{
    short i;

    lost[0] = 0;
    for (i = 1; i <= 7; ++i) {
        if (GameRandom(100) < chance) {
            lost[i] = GameRandom(party->supplies[i] + 1);
            party->supplies[i] -= lost[i];
        } else
            lost[i] = 0;
    }
}

/* Repeat every 75 vertical retraces. The lobby runs even when
   the trail model is idle. During travel the selected speed sets
   how many calls to wait between game days. */
void AdvanceClock(VBLTask *task)
{
    task->vblCount = 75;
    if (lobby.status != 0)
        UpdateLobby();
    if (game->flags != 0) {
        UpdateWagonWeights();
        ++dayTicks;
        if (dayTicks >= game->ticksPerDay) {
            if ((!(game->flags & trainCrossing) && (game->flags & trainMoving)) || (game->flags & trainResting)) {
                AdvanceGame();
                dayTicks = 0;
            } else
                --dayTicks;
        }
        SendModel();
        /* The CD stops only if both host identifiers differ. */
        if (game->host != sender && game->hostRoute != senderRoute)
            game->flags = 0;
        if (game->flags == trainFinished)
            game->flags = 0;
    }
}

/* The trail calendar keeps February 29 every fourth year. */
void NextDay(void)
{
    ++game->day;
    if (game->day > monthDays[game->month - 1]) {
        if (game->day != 29 || game->year % 4 != 0) {
            game->day = 1;
            ++game->month;
            if (game->month > 12) {
                game->month = 1;
                ++game->year;
            }
        }
    }
}

/* Apply today's weather, rations, health changes and mileage.
   The original assumes an occupied slot, a living traveler in
   each active party and a positive average weight when moving. */
void TravelDay(void)
{
    short member, slot, sick, clothingRisk;
    Record *party;
    short index;
    struct {
        unsigned short year;
        unsigned char month, day, event, recipient, slot, item;
        long quantity, balance;
    } message;
    short team, oxenCount, foodRisk, paceRisk, temperatureRisk;
    Boolean resting;
    short maxMiles;
    long weight, capacity;
    short preserved;
    unsigned short snowFactor;
    short miles, normalMiles;

    CheckEmptyWagons();
    chosenEvent.selection = 255;
    chosenEvent.priority = false;
    currentEvent.selection = 255;
    currentEvent.priority = false;

    /* Delay and rest have independent countdowns. Remember whether today
       started as a rest day even if this update clears the flag. */
    if (game->flags & trainDelayed) {
        if (game->delay == 0)
            game->flags &= ~trainDelayed;
        else
            --game->delay;
    }
    resting = game->flags & trainResting;
    if (resting) {
        if (game->restDays == 0)
            game->flags &= ~trainResting;
        else
            --game->restDays;
    }

    /* A pending event overrides the normal weather draw. */
    if (game->weather & pendingWeather) {
        game->weather &= ~pendingWeather;
        switch (game->weather) {
        case stormWeather:
            game->rain = 100;
            break;
        case blizzardWeather:
            game->snow = 800;
            break;
        case hailWeather:
            game->rain = 50;
            break;
        }
    } else if (game->weather >= stormWeather || GameRandom(2)) {
        game->weather = GameRandom(3);
        game->temperature = RollTemperature();
        if (RollPrecipitation()) {
            /* Use the temperature band, after division by twenty. */
            if (game->temperature <= 1) {
                if (GameRandom(10) < 3) {
                    game->weather = heavySnow;
                    game->snow = 640;
                } else {
                    game->weather = snowWeather;
                    game->snow = 160;
                }
            } else {
                if (GameRandom(10) < 3) {
                    game->weather = downpour;
                    game->rain = 80;
                } else {
                    game->weather = rainWeather;
                    game->rain = 20;
                }
            }
        } else {
            game->rain = 0;
            game->snow = 0;
        }
    }

    /* A dry roll clears both inputs. A new fall updates only its own input. */
    game->totalRain = game->totalRain * 9 / 10 + game->rain;
    game->totalSnow = game->totalSnow * 97 / 100 + game->snow;
    if (game->totalSnow > 0 && (game->temperature >= 3 || game->weather == downpour)) {
        /* A thaw always adds 50. Only a thin snowpack is cleared. */
        game->totalRain += 50;
        if (game->totalSnow < 500)
            game->totalSnow = 0;
    }

    /* Rest (4) and delay (8) both remove the pace penalty. Bad
       weather still adds to the daily risk. */
    if (!(game->flags & (trainResting | trainDelayed)))
        paceRisk = (game->pace + 1) * 2;
    else
        paceRisk = 0;
    if (game->weather >= rainWeather) {
        ++paceRisk;
        if (game->weather >= snowWeather)
            ++paceRisk;
    }

    /* The whole train moves together. Use its smallest team of oxen
       and accumulate weight for the average wagon load. */
    team = 1000;
    weight = 0;
    for (slot = 0; slot < game->slotCount; ++slot) {
        index = game->slots[slot];
        if (index != 255) {
            party = &game->records[index];
            weight += party->weight;
            if (party->supplies[oxen] < team) {
                oxenCount = team = party->supplies[oxen];
            }
            /* Trade requests expire after their countdown. */
            if (party->requestedItem != 255) {
                --party->tradeDays;
                if (party->tradeDays == 0) {
                    message.year = game->year;
                    message.month = game->month;
                    message.day = game->day;
                    message.event = 70;
                    message.recipient = 255;
                    message.slot = slot;
                    message.item = party->requestedItem;
                    message.quantity = party->quantity;
                    message.balance = 0;
                    SendMessage(0, broadcast, 0, &message, sizeof(message), true);
                    party->requestedItem = 255;
                }
            }

            /* Count a sick traveler even on the last day of recovery. */
            sick = 0;
            if (party->groupHealth > 139)
                party->groupHealth = 139;
            for (member = 0; member < party->members; ++member) {
                if (party->healthCondition[member] != healthyMember &&
                    party->healthCondition[member] != dead) {
                    sick++;
                    --party->recoveryDays[member];
                    if (party->recoveryDays[member] == 0) {
                        party->healthCondition[member] = healthyMember;
                        BroadcastPartyEvent(36, slot, member, true);
                    }
                }
            }

            /* Temperature bands 2 and 3 are comfortable. Each step beyond
               them adds one risk point. Clothing offsets the cold separately. */
            if (game->temperature < 3)
                temperatureRisk = 2 - game->temperature;
            else
                temperatureRisk = game->temperature - 3;
            if (party->living > 0)
                clothingRisk = 5 - game->temperature * 2
                             - party->supplies[clothing] / party->living;
            if (clothingRisk < 0)
                clothingRisk = 0;
            if (party->supplies[food] + party->supplies[freshFood] > 0)
                foodRisk = party->rations * 2;
            else
                foodRisk = 16;
            party->shortageCarryover = (party->shortageCarryover - 1) / 2;
            if (clothingRisk >= 1 || party->supplies[food] + party->supplies[freshFood] <= 0)
                ++party->shortageCarryover;
            /* Shortages of clothing or food can affect later days. The
               event penalty applies only to this update. */
            party->groupHealth = party->groupHealth * 9 / 10 + temperatureRisk
                               + clothingRisk + foodRisk + paceRisk + party->shortageCarryover
                               + sick + party->dailyHealthRisk;

            /* One fifth of the meal comes from stores. Either stock can cover a deficit. */
            preserved = party->living * (3 - party->rations) / 5;
            party->supplies[food] -= preserved;
            party->supplies[freshFood] -= party->living * (3 - party->rations) - preserved;
            if (party->supplies[food] < 0) {
                if (party->supplies[freshFood] > 0) {
                    party->supplies[freshFood] += party->supplies[food];
                    if (party->supplies[freshFood] < 0)
                        party->supplies[freshFood] = 0;
                }
                party->supplies[food] = 0;
            }
            if (party->supplies[freshFood] < 0) {
                if (party->supplies[food] > 0) {
                    party->supplies[food] += party->supplies[freshFood];
                    if (party->supplies[food] < 0)
                        party->supplies[food] = 0;
                }
                party->supplies[freshFood] = 0;
            }

            /* Four health bands span 0 to 139. Crossing the upper bound
               triggers an illness check before the score is capped again. */
            if (party->groupHealth > 139) {
                Illness(party, slot);
                party->groupHealth = 139;
            }
            party->dailyHealthRisk = 0;
        }
    }

    /* Empty slots still count toward the divisor. */
    weight /= game->slotCount;
    if (!(game->flags & trainDelayed) && game->flags & trainMoving && !(game->flags & trainResting)) {
        snowFactor = 4000 - game->totalSnow;
        /* The original tests an unsigned word here, so this cannot clamp it. */
        if (snowFactor < 0)
            snowFactor = 0;
        if (team > 8)
            team = 8;
        /* The mileage calculation keeps the last occupied party's sick count. */
        sick = 10 - sick;
        if (game->landmark < 5)
            normalMiles = 20;
        else
            normalMiles = 12;
        maxMiles = normalMiles * (game->pace + 2) - 5;

        /* Speed stops increasing at eight oxen. Each pulls 250 pounds,
           then up to eight additional oxen add 50 pounds apiece. */
        if (oxenCount > 16)
            oxenCount = 16;
        if (oxenCount < 8)
            capacity = oxenCount * 250;
        else
            capacity = (oxenCount - 8) * 50 + 2000;
        miles = normalMiles * team * (game->pace + 2) * sick * snowFactor / 640000;
        miles = miles * capacity / weight;
        if (miles > maxMiles)
            miles = maxMiles;

        /* Finish the leg today if the distance left is less than
           today's mileage plus a tenth, rounded down. */
        if (miles * 11 / 10 > game->milesLeft)
            miles = game->milesLeft;
        game->totalMiles += miles;
        game->milesLeft -= miles;
        game->milesToday = miles;
        if (game->milesLeft == 0) {
            game->flags &= ~trainMoving;
            if (game->landmark == 16) {
                SendPartyEvent(broadcast, 0, 6, 0, 0, 0);
                game->flags = trainFinished;
                SendModel();
            } else {
                if (game->landmark == kansasRiver || game->landmark == bigBlueRiver
                    || game->landmark == greenRiver || game->landmark == snakeRiver)
                    SetRiverDimensions();
                if (!resting)
                    BroadcastEventDetail(45, game->landmark + 1);
            }
        }
    }

    /* The final notice goes to the last occupied party. */
    SendPartyEvent(party->recipient, party->route, partyNotice, 70, 0, 0);
}

/* Send every journal the model date, event number and one byte of extra
   information, such as the landmark reached. */
void BroadcastEventDetail(unsigned char event, unsigned char detail)
{
    DatedEvent message;

    message.year = game->year;
    message.month = game->month;
    message.day = game->day;
    message.event = event;
    message.detail = detail;
    SendMessage(0, broadcast, 0, &message, sizeof(message), true);
}

Boolean RollPrecipitation(void)
{
    game->weatherZone = (game->landmark + 1) / 3;
    return GameRandom(1000) < precipitation[game->weatherZone][game->month - 1];
}

/* The caller checks for these four river landmarks first. The model
   stores depth in half feet and width in tens of feet. */
void SetRiverDimensions(void)
{
    unsigned char depth;
    unsigned short width;

    switch (game->landmark) {
    case kansasRiver:
        depth = 2;
        width = 600;
        break;
    case bigBlueRiver:
        depth = 2;
        width = 220;
        break;
    case greenRiver:
        depth = 40;
        width = 400;
        break;
    case snakeRiver:
        depth = 12;
        width = 1000;
        break;
    }
    game->depthHalfFeet = depth + game->totalRain / 25;
    game->widthTensOfFeet = (width + game->totalRain * 3 / 20) / 10;
}

/* Send the model header and the first party record. The release
   reads the clock and ignores it, so that line is a best guess. */
void SendModel(void)
{
    short size;
    long now;

    now = TickCount();
    size = sizeof(Model) - (maxRecords - 1) * sizeof(Record);
    SendMessage(1, broadcast, 0, game, size, false);
}

/* The 22-byte notice stores the bullet and food counts as words.
   The other five counts use single bytes. The final byte is padding. */
void BroadcastSupplies(unsigned char event, unsigned char slot, short *items, long cents)
{
    struct {
        unsigned short year;
        unsigned char month, day, event, slot;
        unsigned char oxen, clothing, wheels, axles;
        short bullets, food, freshFood;
        long cents;
        unsigned char tongues;
    } message;

    message.year = game->year;
    message.month = game->month;
    message.day = game->day;
    message.event = event;
    message.slot = slot;
    message.cents = cents;
    message.oxen = items[oxen];
    message.clothing = items[clothing];
    message.bullets = items[bullets];
    message.wheels = items[wheels];
    message.axles = items[axles];
    message.tongues = items[tongues];
    message.food = items[food];
    message.freshFood = items[freshFood];
    SendMessage(0, broadcast, 0, &message, sizeof(message), true);
}

short RollTemperature(void)
{
    game->weatherZone = (game->landmark + 1) / 3;
    return (temperatures[game->weatherZone][game->month - 1] + GameRandom(41)) / 20;
}

/* Events without extra detail still use all six bytes. The original
   sender leaves the last byte untouched. */
void BroadcastTrailEvent(unsigned char event)
{
    DatedEvent message;

    message.year = game->year;
    message.month = game->month;
    message.day = game->day;
    message.event = event;
    SendMessage(0, broadcast, 0, &message, sizeof(message), true);
}

/* Five bits identify the party slot and three identify the member. */
void BroadcastPartyEvent(unsigned char event, unsigned char slot,
                         unsigned char member, Boolean flag)
{
    DatedEvent message;

    message.year = game->year;
    message.month = game->month;
    message.day = game->day;
    message.event = event;
    message.detail = slot | (member << 5);
    SendMessage(0, broadcast, 0, &message, sizeof(message), flag);
}

/* Roll for clothing, ammunition and spare parts independently.
   MPW uses a word index through the pointer to the limit table.
   Report the rolled amounts even if the wagon reaches a limit. */
void AbandonedWagon(void)
{
    short found[8];
    short i, slot;
    Record *party;

    found[food] = 0;
    found[oxen] = 0;
    found[freshFood] = 0;
    ChooseParty(&party, &slot);
    if (slot != 255) {
        for (i = clothing; i <= tongues; ++i) {
            if (GameRandom(2)) {
                if (i == bullets)
                    found[i] = GameRandom(40) + 20;
                else
                    found[i] = GameRandom(3) + 1;
                party->supplies[i] += found[i];
                if (party->supplies[i] > ((unsigned short *)&supplyLimits)[i])
                    party->supplies[i] = ((unsigned short *)&supplyLimits)[i];
            } else
                found[i] = 0;
        }
        BroadcastSupplies(foundWagon, slot, found, 0);
        SendPartyEvent(party->recipient, party->route, partyNotice, foundWagon, 0, 0);
    }
}

/* A broken arm or leg takes 28 to 32 days to heal. Keep any longer
   recovery time already assigned to the traveler. */
void BrokenLimb(void)
{
    short slot;
    short member, injury, days;
    Record *party;

    ChooseParty(&party, &slot);
    if (slot != 255) {
        member = ChoosePartyMember(party);
        injury = GameRandom(2);
        party->healthCondition[member] = injury;
        days = GameRandom(5) + 28;
        if (party->recoveryDays[member] < days)
            party->recoveryDays[member] = days;
        BroadcastPartyEvent(brokenArm + injury, slot, member, true);
        SendPartyEvent(party->recipient, party->route, partyNotice, brokenArm, injury, 0);
    }
}

/* Overloading can break a part even if the random breakdown did
   not occur. This path broadcasts a record index instead of a slot. */
void CheckWagonLoad(void)
{
    unsigned char result;
    short part, slot, index;
    Record *party;

    for (slot = 0; slot < game->slotCount; ++slot) {
        index = game->slots[slot];
        if (index != 255) {
            party = &game->records[index];
            if (party->weight > 2750 && GameRandom(100) > 90 - (party->weight - 2750) / 50) {
                part = GameRandom(3) + wheels;
                if (GameRandom(2) && HasOccupation(displayGame, occupationBlacksmith)) {
                    if (displayGame->count > 1)
                        result = blacksmithHelp;
                    else
                        result = partFixed;
                } else if (GameRandom(2) && HasOccupation(displayGame, occupationCarpenter)) {
                    if (displayGame->count > 1)
                        result = carpenterHelp;
                    else
                        result = partFixed;
                } else if (GameRandom(2)) {
                    result = partFixed;
                } else if (party->supplies[part] > 0) {
                    party->supplies[part]--;
                    result = partReplaced;
                } else {
                    result = wagonDisabled;
                    party->wagonFlags |= needWheel << (part - wheels);
                    game->flags &= ~trainMoving;
                }
                BroadcastPartyEvent(result, index, part, true);
                SendPartyEvent(party->recipient, party->route, partyNotice, brokenPart, part, 0);
            }
        }
    }
}

/* The oxen get a separate roll against the same weight threshold.
   The CD tests the empty slot sentinel a second time after the roll. */
void CheckOxenLoad(void)
{
    short index, slot;
    Record *party;

    for (slot = 0; slot < game->slotCount; ++slot) {
        index = game->slots[slot];
        if (index != 255) {
            party = &game->records[index];
            if (party->weight > 2750 && GameRandom(100) > 90 - (party->weight - 2750) / 50) {
                if (index == 255)
                    return;
                if (party->supplies[oxen] > 0) {
                    if (HasOccupation(displayGame, occupationFarmer) && GameRandom(2)) {
                        BroadcastPartyEvent(oxSaved, index, 0, true);
                        SendPartyEvent(party->recipient, party->route, partyNotice, sickOx, 0, 0);
                    } else {
                        --party->supplies[oxen];
                        if (party->supplies[oxen] % 2) {
                            BroadcastPartyEvent(sickOx, index, 0, true);
                            SendPartyEvent(party->recipient, party->route, partyNotice, sickOx, 0, 0);
                        } else {
                            BroadcastPartyEvent(deadOx, index, 0, true);
                            SendPartyEvent(party->recipient, party->route, partyNotice, deadOx, 0, 0);
                        }
                    }
                }
            }
        }
    }
}

/* Try the skilled trades and then a repair before using a spare. */
void BreakPart(void)
{
    unsigned char result;
    short part, slot;
    Record *party;

    ChooseParty(&party, &slot);
    if (slot != 255) {
        part = GameRandom(3) + wheels;
        if (GameRandom(2) && HasOccupation(displayGame, occupationBlacksmith)) {
            if (displayGame->count > 1)
                result = blacksmithHelp;
            else
                result = partFixed;
        } else if (GameRandom(2) && HasOccupation(displayGame, occupationCarpenter)) {
            if (displayGame->count > 1)
                result = carpenterHelp;
            else
                result = partFixed;
        } else if (GameRandom(2)) {
            result = partFixed;
        } else if (party->supplies[part] > 0) {
            party->supplies[part]--;
            result = partReplaced;
        } else {
            result = wagonDisabled;
            party->wagonFlags |= needWheel << (part - wheels);
            game->flags &= ~trainMoving;
        }
        BroadcastPartyEvent(result, slot, part, true);
        SendPartyEvent(party->recipient, party->route, partyNotice, brokenPart, part, 0);
    }
}

/* Try non-leaders first. The CD retries even when the counter
   reaches zero, then discards the result if the counter is nonpositive. */
short ChoosePartyMember(const Record *party)
{
    short attempts;
    short index;

    if (party->living <= 1)
        return 0;
    attempts = 1000;
    index = 0;
    do {
        index = GameRandom(party->members - 1) + 1;
        --attempts;
    } while (party->healthCondition[index] == dead && attempts >= 0);
    if (attempts <= 0)
        index = 0;
    return index;
}

/* An empty slot is 255. With no occupied slots, callers get that
   sentinel and a pointer to the first record. They check the slot first. */
void ChooseParty(Record **party, short *slot)
{
    unsigned char index;
    unsigned char count;
    unsigned char choices[maxRecords];

    index = 0;
    count = 0;
    while (index < game->slotCount) {
        if (game->slots[index] != 255) {
            choices[count] = index;
            count++;
        }
        ++index;
    }
    if (count) {
        index = GameRandom(count);
        *slot = choices[index];
        *party = &game->records[game->slots[choices[index]]];
    } else {
        *slot = 255;
        *party = game->records;
    }
}

/* Condition 255 means healthy. An existing condition can kill.
   A doctor gets a chance to intervene before the death is recorded. */
void Illness(Record *party, short slot)
{
    short condition, member, cause;
    Boolean doctor;

    member = ChoosePartyMember(party);
    doctor = HasOccupation(displayGame, occupationDoctor);
    condition = party->healthCondition[member];
    cause = illnessDeath;
    if (condition == snakeBiteCondition)
        cause = snakeDeath;
    else if (condition > 3 && condition < 8)
        cause = condition + 52;
    party->dailyHealthRisk = 20;
    if (condition != healthyMember) {
        if (!doctor) {
            MemberDeath(party, slot, member, cause);
            deathNotice = 1;
            SendPartyEvent(broadcast, 0, 13, 0, 0, 0);
        } else {
            if (condition < 2)
                condition = 2;
            else
                condition = 3;
            if (!GameRandom(condition))
                BroadcastPartyEvent(doctorSaved, slot, member, true);
            else {
                MemberDeath(party, slot, member, cause);
                deathNotice = 1;
                SendPartyEvent(broadcast, 0, 13, 0, 0, 0);
            }
        }
    } else {
        party->healthCondition[member] = GameRandom(6) + 3;
        party->recoveryDays[member] = GameRandom(3) + 9;
        BroadcastPartyEvent(34 + party->healthCondition[member], slot, member, true);
        SendPartyEvent(party->recipient, party->route, partyNotice, 37,
                       party->healthCondition[member], 0);
    }
}

/* Past the Snake River, temperature codes below 5 give a chance of
   losing a day to fog. Up to that crossing, code 5 triggers hail. */
void FogOrHail(void)
{
    if (game->landmark > snakeRiver && game->temperature < 5) {
        if (GameRandom(2)) {
            DelayTravel(1);
            BroadcastTrailEvent(heavyFog);
            SendPartyEvent(broadcast, 0, partyNotice, heavyFog, 0, 0);
        }
    } else if (game->landmark <= snakeRiver && game->temperature == 5) {
        BroadcastTrailEvent(hailStorm);
        SendPartyEvent(broadcast, 0, partyNotice, hailStorm, 0, 0);
        game->weather = pendingWeather | hailWeather;
    }
}

void FindFood(Record *party, short slot)
{
    party->supplies[freshFood] += 30;
    BroadcastPartyEvent(findFood, slot, 0, true);
    SendPartyEvent(party->recipient, party->route, partyNotice, findFood, 0, 0);
}

/* Concurrent delays overlap. Only a longer delay changes the schedule. */
void DelayTravel(short days)
{
    if (game->delay < days) {
        game->delay = days;
        game->flags |= trainDelayed;
    }
}

/* Allow one to three days to find the wandering ox. The wagon keeps the
   same number of oxen. */
void OxWanders(void)
{
    short slot;
    Record *party;

    ChooseParty(&party, &slot);
    if (slot != 255) {
        DelayTravel(GameRandom(3) + 1);
        BroadcastPartyEvent(oxWanders, slot, 0, true);
        SendPartyEvent(party->recipient, party->route, partyNotice, oxWanders, 0, 0);
    }
}

/* Choose the missing traveler for the journal and allow one to five days
   for the search. The traveler stays on the wagon roster. */
void LoseMember(void)
{
    short slot;
    short member;
    Record *party;

    ChooseParty(&party, &slot);
    if (slot != 255) {
        member = ChoosePartyMember(party);
        DelayTravel(GameRandom(5) + 1);
        BroadcastPartyEvent(lostMember, slot, member, true);
        SendPartyEvent(party->recipient, party->route, partyNotice, lostMember, 0, 0);
    }
}

/* Both losing the trail and taking a wrong turn cost one to five days. A
   second roll chooses which explanation the travelers see. */
void LoseTrail(void)
{
    DelayTravel(GameRandom(5) + 1);
    if (GameRandom(2)) {
        BroadcastTrailEvent(lostTrail);
        SendPartyEvent(broadcast, 0, partyNotice, lostTrail, 0, 0);
    } else {
        BroadcastTrailEvent(wrongTrail);
        SendPartyEvent(broadcast, 0, partyNotice, wrongTrail, 0, 0);
    }
}

/* Order matters. A random breakdown or sick ox suppresses its
   corresponding overload check. Keep the two risks independent. */
void RandomEvents(void)
{
    short slot, index;
    Boolean partEvent, oxEvent;
    Record *party;

    partEvent = false;
    oxEvent = false;
    if (game->count == 0)
        return;
    if (game->totalSnow > 3000)
        SnowboundWagon();
    if (game->temperature >= 3 && GameRandom(100) < 4)
        SnakeBite();
    if (game->temperature >= 3 && GameRandom(100) < 10)
        Spoilage();
    for (slot = 0; slot < game->slotCount; ++slot) {
        index = game->slots[slot];
        if (index != 255) {
            party = &game->records[index];
            if (GameRandom(100) < party->groupHealth / 15 + 1)
                Illness(party, slot);
            if (party->supplies[food] + party->supplies[freshFood] == 0 && GameRandom(100) < 5)
                FindFood(party, slot);
            if (game->month >= 5 && game->month <= 9 && GameRandom(100) < 4)
                GatherFruit(party, slot);
        }
    }
    if (game->weather == 4 || game->weather == 6
        || (game->temperature <= 1 && GameRandom(100) < 15))
        SevereWeather();
    if (GameRandom(100) < 6)
        FogOrHail();
    /* Reuse the completed loop index for the breakdown roll. */
    slot = GameRandom(100);
    if ((game->landmark > snakeRiver && slot < 7)
        || (game->landmark <= snakeRiver && slot < 4)) {
        switch (GameRandom(3)) {
        case 0:
            BreakPart();
            partEvent = true;
            break;
        case 1:
            SickOx();
            oxEvent = true;
            break;
        case 2:
            BrokenLimb();
            break;
        }
    }
    if (!partEvent)
        CheckWagonLoad();
    if (!oxEvent)
        CheckOxenLoad();
    if (GameRandom(100) < 2)
        LoseTrail();
    if (game->landmark > snakeRiver && GameRandom(100) < 5)
        RoughTrail();
    if (!GameRandom(100)) {
        switch (GameRandom(3)) {
        case 0: WagonFire(); break;
        case 1: OxWanders(); break;
        case 2: LoseMember(); break;
        }
    }
    switch (GameRandom(100)) {
    case 0: AbandonedWagon(); break;
    case 1: Theft(); break;
    }
    if (game->totalRain == 0 && GameRandom(2))
        CheckWaterAndGrass();
}

/* A rough stretch sets every occupied wagon's daily health risk to 10.
   An impassable stretch delays travel for one to ten days. */
void RoughTrail(void)
{
    short index;
    short slot;

    if (GameRandom(2)) {
        for (slot = 0; slot < game->slotCount; ++slot) {
            index = game->slots[slot];
            if (index != 255)
                game->records[index].dailyHealthRisk = 10;
        }
        BroadcastTrailEvent(roughTrail);
        SendPartyEvent(broadcast, 0, partyNotice, roughTrail, 0, 0);
    } else {
        DelayTravel(GameRandom(10) + 1);
        BroadcastTrailEvent(impassableTrail);
        SendPartyEvent(broadcast, 0, partyNotice, impassableTrail, 0, 0);
    }
}

/* After losing an ox, the parity of the remaining count determines
   which event the party sees. */
void SickOx(void)
{
    short slot;
    Record *party;

    ChooseParty(&party, &slot);
    if (slot != 255 && party->supplies[oxen] > 0) {
        if (HasOccupation(displayGame, occupationFarmer) && GameRandom(2)) {
            BroadcastPartyEvent(oxSaved, slot, 0, true);
            SendPartyEvent(party->recipient, party->route, partyNotice, sickOx, 0, 0);
        } else {
            --party->supplies[oxen];
            if (party->supplies[oxen] % 2) {
                BroadcastPartyEvent(sickOx, slot, 0, true);
                SendPartyEvent(party->recipient, party->route, partyNotice, sickOx, 0, 0);
            } else {
                BroadcastPartyEvent(deadOx, slot, 0, true);
                SendPartyEvent(party->recipient, party->route, partyNotice, deadOx, 0, 0);
            }
        }
    }
}

/* Allow nine to eleven days for a snakebite to heal, preserving any
   longer recovery time the traveler already has. */
void SnakeBite(void)
{
    short slot;
    short member, days;
    Record *party;

    ChooseParty(&party, &slot);
    if (slot != 255) {
        member = ChoosePartyMember(party);
        party->healthCondition[member] = snakeBiteCondition;
        days = GameRandom(3) + 9;
        if (party->recoveryDays[member] < days)
            party->recoveryDays[member] = days;
        BroadcastPartyEvent(snakeBite, slot, member, true);
        SendPartyEvent(party->recipient, party->route, partyNotice, snakeBite, 0, 0);
    }
}

/* Lose ten percent of the perishable food, rounded down. */
void Spoilage(void)
{
    short lost[8];
    short i, slot;
    Record *party;

    ChooseParty(&party, &slot);
    if (slot != 255) {
        for (i = 0; i < 8; ++i)
            lost[i] = 0;
        if (party->supplies[freshFood] > 0) {
            i = party->supplies[freshFood] * 10 / 100;
            if (i > 0) {
                party->supplies[freshFood] -= i;
                lost[freshFood] = i;
                BroadcastSupplies(spoiledFood, slot, lost, 0);
                SendPartyEvent(party->recipient, party->route, partyNotice, spoiledFood, 0, 0);
            }
        }
    }
}

void SnowboundWagon(void)
{
    DelayTravel(GameRandom(10) + 1);
    BroadcastTrailEvent(snowboundWagon);
    SendPartyEvent(broadcast, 0, partyNotice, snowboundWagon, 0, 0);
}

/* Dust storms take priority at dry landmarks 4 through 11. If that test
   fails, temperature can trigger a blizzard or severe storm. Each storm
   costs one day. */
void SevereWeather(void)
{
    if (game->totalRain < 5 && game->totalSnow == 0
        && displayGame->landmark >= 4 && displayGame->landmark < 12) {
        DelayTravel(1);
        BroadcastTrailEvent(dustStorm);
        SendPartyEvent(broadcast, 0, partyNotice, dustStorm, 0, 0);
        game->weather = pendingWeather | dustWeather;
    } else if (game->temperature <= 1) {
        DelayTravel(1);
        BroadcastTrailEvent(blizzard);
        SendPartyEvent(broadcast, 0, partyNotice, blizzard, 0, 0);
        game->weather = pendingWeather | blizzardWeather;
    } else if (game->temperature >= 4) {
        DelayTravel(1);
        BroadcastTrailEvent(severeStorm);
        SendPartyEvent(broadcast, 0, partyNotice, severeStorm, 0, 0);
        game->weather = pendingWeather | stormWeather;
    }
}

/* A thief targets oxen, clothes, bullets or food. Only an empty
   category redirects the loss to cash, taken in whole dollars. */
void Theft(void)
{
    short lost[8];
    short i, slot;
    Record *party;
    long cents;

    ChooseParty(&party, &slot);
    if (slot != 255) {
        for (i = 0; i < 8; ++i)
            lost[i] = 0;
        cents = 0;
        i = GameRandom(4);
        if (i > 2)
            i = food;
        if (party->supplies[i] > 0) {
            if (party->supplies[i] > 100)
                lost[i] = GameRandom(100) + 1;
            else
                lost[i] = GameRandom(party->supplies[i]) + 1;
            if (i == oxen) {
                lost[oxen] = (party->supplies[oxen] + lost[oxen] + 1) / 2
                              - (party->supplies[oxen] + 1) / 2;
                if (lost[oxen] & 1)
                    --lost[oxen];
            }
            if (lost[i] > 0) {
                party->supplies[i] -= lost[i];
                BroadcastSupplies(theft, slot, lost, cents);
                SendPartyEvent(party->recipient, party->route, partyNotice, theft, 0, 0);
            }
        } else if (party->cents > 100) {
            if (party->cents > 10000)
                cents = (GameRandom(100) + 1) * 100;
            else
                cents = (GameRandom(party->cents / 100) + 1) * 100;
            party->cents -= cents;
            BroadcastSupplies(theft, slot, lost, cents);
            SendPartyEvent(party->recipient, party->route, partyNotice, theft, 0, 0);
        }
    }
}

/* Do not post a loss message if every supply roll missed. */
void WagonFire(void)
{
    short lost[8];
    short i, count, slot;
    Record *party;

    ChooseParty(&party, &slot);
    if (slot != 255) {
        RollSupplyLoss(50, party, lost);
        for (i = 1, count = 0; i <= 7; ++i) {
            if (lost[i])
                ++count;
        }
        if (count) {
            BroadcastSupplies(wagonFire, slot, lost, 0);
            SendPartyEvent(party->recipient, party->route, partyNotice, wagonFire, 0, 0);
        }
    }
}

/* Lack of grass only triggers a notice here. With no snow, bad water
   sets every wagon's daily health risk to 20 and no water sets it to 10. */
void CheckWaterAndGrass(void)
{
    short penalty;
    short index;
    short slot;

    penalty = GameRandom(100);
    if (penalty < 40) {
        BroadcastTrailEvent(noGrass);
        SendPartyEvent(broadcast, 0, partyNotice, noGrass, 0, 0);
    } else if (game->totalSnow == 0) {
        if (penalty < 60) {
            penalty = 20;
            BroadcastTrailEvent(badWater);
            SendPartyEvent(broadcast, 0, partyNotice, badWater, 0, 0);
        } else {
            penalty = 10;
            BroadcastTrailEvent(noWater);
            SendPartyEvent(broadcast, 0, partyNotice, noWater, 0, 0);
        }
        for (slot = 0; slot < game->slotCount; ++slot) {
            index = game->slots[slot];
            if (index != 255)
                game->records[index].dailyHealthRisk = penalty;
        }
    }
}

/* Skip the notice when the wagon has no room for more fruit. */
void GatherFruit(Record *party, short slot)
{
    if (party->supplies[freshFood] < supplyLimits.count[freshFood]) {
        party->supplies[freshFood] += 20;
        if (party->supplies[freshFood] > supplyLimits.count[freshFood])
            party->supplies[freshFood] = supplyLimits.count[freshFood];
        BroadcastPartyEvent(wildFruit, slot, 0, true);
        SendPartyEvent(party->recipient, party->route, partyNotice, wildFruit, 0, 0);
    }
}

#pragma segment Raft

/* Tell the host this wagon has started rafting. Keep a local copy
   of the party and track everyone lost over the whole trip. */
void BeginRafting(void)
{
    MenuHandle menu;
    short i;

    menu = GetMHandle(1001);
    DisableItem(menu, 6);
    DisableItem(menu, 7);
    DisableItem(menu, 2);
    DisableItem(menu, 4);
    raftDamage.slot = localSlot;
    raftDamage.command = 11;
    SendMessage(2, displayGame->host, displayGame->hostRoute,
                &raftDamage, sizeof(raftDamage), true);
    raftParty = displayGame->records[displayGame->slots[localSlot]];
    for (i = 0; i < 5; ++i)
        raftDrowned[i] = false;
    StopEffect();
    QueueAction(RaftIntro);
}

/* The intro loads the resource for a collision before the
   timed handoff to the play area. */
unsigned long RaftIntro(ItemHandle item, ItemEvent *event)
{
    Handle effect;

    switch (event->kind) {
    case openItem:
        StopEffect();
        if (!(**item).data) {
            (**item).attributes = welcomeStyle;
            (**item).attributes.alignment = 1;
        } else {
            StartTimer(item, 30);
            effect = GetResource('snd ', 9006);
            if (effect) {
                MoveHHi(effect);
                HLock(effect);
            }
        }
        return DIALOG_RESOURCE(foregroundStyle, 9201);
    case tickItem:
        StopTimer(item);
        QueueAction(RaftDialog);
        break;
    }
    return 1;
}

/* DITL 9200 hosts the playfield in item one. Closing the parent
   clears the QuickDraw clipping region. */
unsigned long RaftDialog(ItemHandle item, ItemEvent *event)
{
    RgnHandle clip;

    switch (event->kind) {
    case openItem:
        StopEffect();
        if ((**item).data)
            SetDPItem(item, 1, RaftAction, 0);
        return DIALOG_RESOURCE(foregroundStyle, 9200);
    case closeItem:
        clip = NewRgn();
        SetClip(clip);
        DisposeRgn(clip);
        /* Fall through. */
    default:
        return 0;
        /* This redundant break makes MPW retain the unreachable
           return below the switch, as on the CD. */
        break;
    }
    return 1;
}

/* Keep the timer running during a collision but suspend movement
   until the report is dismissed. Redraw at both ends of the pause. */
unsigned long RaftAction(ItemHandle item, ItemEvent *event)
{
    short i;
    SpriteState *sprite;
    ItemEvent reset;
    Rect bounds;
    Point mouse;

    switch (event->kind) {
    case openItem:
        if (!(**item).data)
            break;
        StartTimer(item, 0);
        raftImages = OpenImages(10000, 20000, 0, 11, displayDepth);
        rightImages = OpenImages(10001, 20001, 0, 11, displayDepth);
        /* The two banks share an image sheet. Reflect the left bank
           both when opening the images and when loading its frames. */
        reflectImage = true;
        leftImages = OpenImages(10001, 20001, 0, 11, displayDepth);
        reflectImage = false;
        raftFrames = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * 11);
        leftBank = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * 11);
        rightBank = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * 11);
        raftMasks = (SpriteFrame *)NewPtr(sizeof(SpriteFrame) * 11);
        LoadFrames(raftImages, raftFrames, 0, 11, true);
        LoadFrames(rightImages, rightBank, 0, 11, true);
        reflectImage = true;
        LoadFrames(leftImages, leftBank, 0, 11, true);
        reflectImage = false;
        /* Frames 2 to 4 hold the raft, 5 to 10 the rocks. */
        for (i = 2; i <= 4; ++i)
            MakeMask(&raftFrames[i], &raftMasks[i]);
        for (i = 5; i <= 10; ++i)
            MakeMask(&raftFrames[i], &raftMasks[i]);

        bounds = (**item).bounds;
        InitAnimator(&raftAnimator, &bounds, 0, displayDepth, displayDevice);
        raftTicks = 1340;
        CreateRaft();
        CreateRaftMarker();
        CreateBanks(&raftAnimator);
        rockCount = 0;
        rockCooldown = 20;
        for (i = 0; i < 3; ++i)
            rockActive[i] = false;
        CreateRock();
        sprite = CreateSprite(&raftAnimator, 0, 0, raftFrames, 0, 11, 0);
        SetFrameRange(sprite, 0, 0, 0, 0);
        ShiftSprite(sprite, 0, 416 - sprite->current.position.h, 8 - sprite->current.position.v);
        ShowSprite(sprite);

        /* Higher rainfall lowers the limit on simultaneous rocks.
           The animation only has three rock slots. */
        rockLimit = 4 - (game->totalRain - 400) / 150;
        if (rockLimit < 1)
            rockLimit = 1;
        if (rockLimit > 3)
            rockLimit = 3;
        detailedRaft = false;
        if (displayDepth > 2)
            detailedRaft = true;
        probeX = -999;
        break;
    case tickItem:
        if (!raftPause && !EffectBusy())
            StartEffect(4006);
        /* The countdown forces a redraw at both ends of the report.
           A click skips ahead to the final redraw. */
        if (raftPause == 1 || raftPause == 100) {
            raftPause--;
            reset.kind = drawItem;
            RaftAction(item, &reset);
        }
        if (TickCount() >= raftNextTick) {
            if (raftPause) {
                raftPause--;
                raftNextTick = TickCount() + 2;
            } else {
                raftDirection = 0;
                if (FrontWindow() == qd.thePort && !raftPaused) {
                    GetMouse(&mouse);
                    if (mouse.h > raftLeft + raftWidth)
                        raftDirection = 1;
                    else if (mouse.h < raftLeft)
                        raftDirection = -1;
                }
                if (rockCooldown)
                    --rockCooldown;
                /* raftTicks measures progress downriver. At depths above two
                   bits, each update consumes two units instead of one. */
                if (raftTicks-- > 0 && raftParty.living != 0) {
                    if (displayDepth > 2)
                        --raftTicks;
                    raftNextTick = TickCount() + 3;
                    if ((GameRandom(40) == 7 || !rockCount) && !rockCooldown &&
                        raftTicks > 150 && rockCount < rockLimit) {
                        rockCooldown = 20;
                        CreateRock();
                    }
                    StepAnimator(&raftAnimator, 0, true, !(**item).suspendCount);
                } else {
                    FinishRafting();
                    --activityDepth;
                }
            }
        }
        break;
    case drawItem:
        (**item).attributes = lossStyle;
        /* When rebuilding the display, keep the remaining steps to
           the landing even though initialization resets the counter. */
        if ((i = event->detail.where.h) != 0) {
            reset.kind = closeItem;
            RaftAction(item, &reset);
            i = raftTicks;
            reset.kind = openItem;
            RaftAction(item, &reset);
            raftTicks = i;
        }
        if (raftPause) {
            paintSky = true;
            ReportRaftDamage();
        } else {
            bounds = (**qd.thePort->visRgn).rgnBBox;
            paintSky = true;
            StepAnimator(&raftAnimator, &bounds, false, true);
        }
        break;
    case closeItem:
        CloseAnimator(&raftAnimator);
        DisposeImages(raftImages);
        DisposePtr((Ptr)raftFrames);
        DisposeImages(rightImages);
        DisposePtr((Ptr)rightBank);
        DisposeImages(leftImages);
        DisposePtr((Ptr)leftBank);
        StopTimer(item);
        break;
    case clickItem:
        if (raftPause)
            raftPause = 1;
        break;
    default:
        return 0;
    }
    return 1;
}

/* The right-hand marker travels up the side of the play area. */
void CreateRaftMarker(void)
{
    SpriteState *sprite;
    short last, first;

    first = 1;
    last = first;
    sprite = CreateSprite(&raftAnimator, 0, 0, raftFrames, 0, 11, 0);
    sprite->kind = -4;
    SetFrameRange(sprite, first, first, last, UpdateRaftMarker);
    sprite->dx = 0;
    sprite->dy = -1;
    sprite->moveDelay = 1;
    sprite->frameDelay = 0;
    ShiftSprite(sprite, 0, 462 - sprite->current.position.h, 290 - sprite->current.position.v);
    ShowSprite(sprite);
}

/* Every five ticks the marker advances a pixel along the river map.
   The local slopes and offsets follow seven stretches of its path. */
void UpdateRaftMarker(SpriteState *sprite)
{
    short progress, x;
    long offset;

    progress = (1340 - raftTicks) / 5;
    if (progress < 19) {
        offset = 0.166666667 * 1000 * progress / 1000;
        x = 464 + offset;
    } else if (progress < 46) {
        offset = 0.0 * (progress - 19) / 1000;
        x = 466 + offset;
    } else if (progress < 115) {
        offset = 0.144927537 * 1000 * (progress - 46) / 1000;
        x = 466 + offset;
    } else if (progress < 154) {
        offset = -0.333333334 * 1000 * (progress - 115) / 1000;
        x = 475 + offset;
    } else if (progress < 192) {
        offset = -0.105263158 * 1000 * (progress - 154) / 1000;
        x = 462 + offset;
    } else if (progress < 221) {
        offset = -0.379310345 * 1000 * (progress - 192) / 1000;
        x = 457 + offset;
    } else {
        offset = 0.0 * (progress - 221) / 1000;
        x = 446 + offset;
    }
    sprite->dx = x - sprite->current.position.h;
    sprite->dy = 290 - progress - sprite->current.position.v;
}

/* Center the raft at x = 190 with its top at y = 210. It starts at rest
   and SteerRaft handles subsequent movement. */
void CreateRaft(void)
{
    SpriteState *sprite;
    short last, first;

    first = 3;
    last = first;
    sprite = CreateSprite(&raftAnimator, 0, 0, raftFrames, raftMasks, 11, -1);
    sprite->kind = -3;
    SetFrameRange(sprite, first, first, last, SteerRaft);
    sprite->dx = sprite->dy = 0;
    sprite->moveDelay = 1;
    sprite->frameDelay = 0;
    raftWidth = sprite->current.destination.right - sprite->current.destination.left;
    raftLeft = 190 - raftWidth / 2;
    ShiftSprite(sprite, 0, raftLeft - sprite->current.position.h, 210 - sprite->current.position.v);
    ShowSprite(sprite);
}

/* Select frames 2, 3 and 4 for the three steering directions.
   At either bank the CD cancels the step and recenters the frame. */
void SteerRaft(SpriteState *sprite)
{
    sprite->dx = raftDirection * 4;
    sprite->dy = 0;
    raftLeft += sprite->dx;
    if (raftLeft > 350) {
        raftLeft = 350;
        sprite->dx = 0;
        raftDirection = 0;
    }
    if (raftLeft < 10) {
        raftLeft = 10;
        sprite->dx = 0;
        raftDirection = 0;
    }
    if (raftDirection + 3 != sprite->currentFrame)
        SetFrameRange(sprite, raftDirection + 3, raftDirection + 3, raftDirection + 3, SteerRaft);
}

/* Both banks cycle through eleven frames. Their first delays
   differ, then SetRaftFrameDelay sets a five-tick interval. */
void CreateBanks(Animator *animator)
{
    SpriteState *sprite;
    short last, first;

    animator->background = DrawRaftBackground;
    first = 0;
    last = first + 10;
    sprite = CreateSprite(&raftAnimator, 0, 0, leftBank, 0, 11, 0);
    sprite->kind = -1;
    SetFrameRange(sprite, first, first, last, SetRaftFrameDelay);
    sprite->dx = sprite->dy = 0;
    sprite->moveDelay = 0;
    sprite->frameDelay = 1;
    ShiftSprite(sprite, 0, 7 - sprite->current.position.h, 9 - sprite->current.position.v);
    ShowSprite(sprite);

    first = 0;
    last = first + 10;
    sprite = CreateSprite(&raftAnimator, 0, 0, rightBank, 0, 11, 0);
    sprite->kind = -2;
    SetFrameRange(sprite, first, first, last, SetRaftFrameDelay);
    sprite->dx = sprite->dy = 0;
    sprite->moveDelay = 0;
    sprite->frameDelay = 5;
    ShiftSprite(sprite, 0, 327 - sprite->current.position.h, 9 - sprite->current.position.v);
    ShowSprite(sprite);
}

/* Raft installs this callback when it sets the sprite frame range. */
void SetRaftFrameDelay(SpriteState *sprite)
{
    sprite->frameDelay = 5;
}

/* Start in one of eight lanes, leaving a gap of at least 15
   units from the previous choice. The slope gives each rock
   a slight outward drift as its image grows downstream. */
void CreateRock(void)
{
    SpriteState *sprite;
    short first, last, slot, lane, distance;

    slot = 0;
    while (rockActive[slot])
        ++slot;
    rockActive[slot] = true;
    ++rockCount;
    first = 10;
    last = first;
    sprite = CreateSprite(&raftAnimator, 0, 0, raftFrames, raftMasks, 11, -1);
    sprite->kind = -5 - slot;
    distance = 0;
    while (distance > -15 && distance < 15) {
        lane = 23 - 7 * GameRandom(8);
        if (probeX == -999)
            probeX = lane;
        distance = lane - probeX;
    }
    probeX = lane;
    rockSlope[slot] = 0.0178 * lane;
    rockX[slot] = 189 + 2 * lane;
    rockY[slot] = 39;
    rockDrift[slot] = 0;
    SetFrameRange(sprite, first, first, last, MoveRock);
    sprite->dx = sprite->dy = 0;
    sprite->moveDelay = 1;
    sprite->frameDelay = 0;
    PlaceBeforeKind(&raftAnimator, sprite, -3);
    ShiftSprite(sprite, 0, rockX[slot] - sprite->current.position.h, 39 - sprite->current.position.v);
    ShowSprite(sprite);
}

/* Each band follows the raft's outline for the left, straight
   and right frames. Test both the top and the base of the rock. */
#define TEST_RAFT_BAND(topY, bottomY, l1, r1, l2, r2, l3, r3) \
    band.top = topY; \
    band.bottom = bottomY; \
    if (raftDirection == -1) { \
        band.left = raftLeft + l1; \
        band.right = raftLeft + r1; \
    } else if (raftDirection == 0) { \
        band.left = raftLeft + l2; \
        band.right = raftLeft + r2; \
    } else { \
        band.left = raftLeft + l3; \
        band.right = raftLeft + r3; \
    } \
    if (SectRect(&band, &top, &overlap)) \
        return true; \
    if (SectRect(&band, &base, &overlap)) \
        return true;

/* Reject distant rocks first. Test the rock's narrow top and wide base
   against four bands that follow the raft's outline as it turns. */
Boolean RockHitsRaft(SpriteState *sprite)
{
    Rect band, top, base, overlap;

    top.top = sprite->current.position.v + 5;
    top.bottom = sprite->current.position.v + 21;
    top.left = sprite->current.position.h + 21;
    top.right = sprite->current.position.h + 49;
    base.top = sprite->current.position.v + 21;
    base.bottom = sprite->current.position.v + 31;
    base.left = sprite->current.position.h + 1;
    base.right = sprite->current.position.h + 64;
    if (base.bottom < 210)
        return false;
    if (top.top > 254)
        return false;
    if (base.right < raftLeft)
        return false;
    if (base.left > raftLeft + 60)
        return false;
    TEST_RAFT_BAND(210, 217, 21, 41, 16, 36, 26, 46)
    TEST_RAFT_BAND(218, 222, 12, 40, 17, 45, 23, 49)
    TEST_RAFT_BAND(222, 240,  8, 48, 11, 50, 13, 53)
    TEST_RAFT_BAND(240, 253,  6, 58,  5, 57,  5, 57)
    return false;
}

#undef TEST_RAFT_BAND

/* Sprite kinds -5 through -7 select the three rock slots.
   A collision removes the sprite and starts the loss report.
   Otherwise the rock gets larger as it moves downstream. */
void MoveRock(SpriteState *sprite)
{
    short i, slot;
    Boolean hit;

    slot = -5 - sprite->kind;
    hit = RockHitsRaft(sprite);
    if (hit) {
        StopEffect();
        PlayEffect(9006);
        for (i = 0; i < 5; ++i)
            raftDamage.drowned[i] = false;
        for (i = 0; i < 8; ++i)
            raftDamage.lost[i] = 0;
        raftPause = 100;
        LoseRaftSupplies(50);
        LoseRaftOxen(40);
        LoseRaftMembers(40);
        /* Cap each reported loss at the amount actually aboard the raft. */
        for (i = 0; i < 8; ++i) {
            if (raftParty.supplies[i] > raftDamage.lost[i])
                raftParty.supplies[i] -= raftDamage.lost[i];
            else {
                raftDamage.lost[i] = raftParty.supplies[i];
                raftParty.supplies[i] = 0;
            }
        }
        sprite->remove = true;
        rockActive[slot] = false;
        --rockCount;
    } else {
        rockY[slot] = sprite->current.position.v;
        /* Accumulate sideways drift over each two-pixel descent.
           Carry the remainder into the next step. */
        rockDrift[slot] += rockSlope[slot] * 2;
        sprite->frameDelay = 0;
        sprite->dx = 0;
        sprite->dy = 2;
        if (rockSlope[slot] < 0) {
            if (rockDrift[slot] < -2) {
                sprite->dx = -2;
                rockDrift[slot] += 2;
            }
        } else if (rockSlope[slot] > 0) {
            if (rockDrift[slot] > 2) {
                sprite->dx = 2;
                rockDrift[slot] -= 2;
            }
        }
        if (rockY[slot] > 313) {
            HideSprite(sprite);
            sprite->remove = true;
            rockActive[slot] = false;
            --rockCount;
        } else {
            if (rockY[slot] < 64)
                i = 10;
            else {
                i = 10 - (rockY[slot] - 39) / 12;
                if (i < 5)
                    i = 5;
            }
            if (i != sprite->currentFrame)
                SetFrameRange(sprite, i, i, i, MoveRock);
        }
    }
}

/* Raft passes -3 as the marker kind. If the marker is missing,
   put the sprite at the end of the animator list. */
void PlaceBeforeKind(Animator *animator, SpriteState *sprite, short kind)
{
    short index = 0;
    SpriteState *other;

    UnlinkSprite(animator, sprite);
    other = animator->first;
    while (other) {
        if (kind == other->kind) {
            InsertSprite(animator, sprite, index);
            return;
        }
        other = other->next;
        ++index;
    }
    AppendSprite(animator, sprite);
}

/* The first pass draws the sky and the vertical divider. During
   animation only the water needs repainting behind the sprites. */
void DrawRaftBackground(Rect *clip)
{
#pragma unused(clip)
    Rect area;

    if (paintSky) {
        if (displayDepth == 1)
            PenPat(&qd.white);
        else
            RGBForeColor(&raftSky);
        SetRect(&area, 88, 9, 327, 36);
        PaintRect(&area);
        if (displayDepth == 1)
            PenPat(&qd.gray);
        else
            RGBForeColor(&raftWater);
        SetRect(&area, 9, 36, 414, 313);
        PaintRect(&area);
        if (displayDepth != 1)
            RGBForeColor(&raftBorder);
        PenPat(&qd.white);
        MoveTo(415, 9);
        LineTo(415, 313);
        ForeColor(blackColor);
        PenNormal();
        MoveTo(414, 9);
        LineTo(414, 313);
        paintSky = false;
    } else {
        if (displayDepth == 1)
            PenPat(&qd.gray);
        else
            RGBForeColor(&raftWater);
        SetRect(&area, 9, 36, 414, 313);
        PaintRect(&area);
        ForeColor(blackColor);
        PenNormal();
    }
}

/* Each pair of oxen gets one roll. Clamp the last loss when
   an odd number of animals remains. */
void LoseRaftOxen(short chance)
{
    short i, pairs;

    pairs = (raftParty.supplies[oxen] + 1) / 2;
    for (i = 0; i < pairs; ++i)
        if (GameRandom(100) < chance)
            ++raftDamage.lost[oxen];
    raftDamage.lost[oxen] *= 2;
    if (raftDamage.lost[oxen] > raftParty.supplies[oxen])
        raftDamage.lost[oxen] = raftParty.supplies[oxen];
}

/* The leader can drown only when no companions survive.
   Keep separate flags for this accident and for the full trip. */
void LoseRaftMembers(short chance)
{
    short i;

    for (i = 1; i < raftParty.members; ++i) {
        if (raftParty.healthCondition[i] != dead && GameRandom(100) < chance) {
            raftDamage.drowned[i] = true;
            raftParty.healthCondition[i] = dead;
            raftDrowned[i] = true;
            --raftParty.living;
        }
    }
    if (raftParty.living == 1 && raftParty.healthCondition[0] != dead &&
        GameRandom(100) < chance) {
        raftDamage.drowned[0] = true;
        raftParty.healthCondition[0] = dead;
        raftDrowned[0] = true;
        --raftParty.living;
    }
}

void LoseRaftSupplies(short chance)
{
    short i;

    for (i = 1; i <= 7; ++i)
        if (raftParty.supplies[i] && GameRandom(100) < chance)
            raftDamage.lost[i] = GameRandom(raftParty.supplies[i] + 1);
}

/* Continue in a second column just below the heading. */
#define NEXT_LOSS_LINE() \
    y += lineHeight; \
    if (y > area.bottom) { \
        x += 200; \
        y = area.top + 10 + lineHeight + lineHeight; \
    }

/* The heading depends on whether anyone or anything was lost.
   Display the supplies first, counting oxen in yokes, then the
   names of the drowned. The leader's name is stored separately. */
void ReportRaftDamage(void)
{
    Rect area;
    short x;
    FontInfo info;
    Str255 text, suffix;
    short font, face, mode, size;
    short i, y, lineHeight, losses;
    Boolean drowned;

    font = qd.thePort->txFont;
    face = qd.thePort->txFace;
    mode = qd.thePort->txMode;
    size = qd.thePort->txSize;
    TextMode(srcCopy);
    TextFont(6322);
    TextFace(bold);
    TextSize(12);
    if (displayDepth == 1)
        PenPat(&qd.white);
    else
        RGBForeColor(&raftPanel);
    SetRect(&area, 9, 150, 414, 300);
    PaintRect(&area);
    ForeColor(blackColor);
    PenNormal();
    FrameRect(&area);
    InsetRect(&area, 3, 3);
    PenSize(2, 2);
    FrameRect(&area);
    InsetRect(&area, 3, 3);
    PenSize(1, 1);
    GetFontInfo(&info);
    lineHeight = info.ascent + info.descent + info.leading;
    x = area.left + 10;
    y = area.top + 10 + lineHeight;

    /* Count affected supply types and travelers to choose the
       heading. Individual quantities are read again for each line. */
    losses = 0;
    for (i = 0; i < 8; ++i)
        if (raftDamage.lost[i])
            ++losses;
    for (i = 0; i < 5; ++i)
        if (raftDamage.drowned[i])
            ++losses;
    MoveTo(x, y);
    if (!losses) {
        GetIndString(text, 3021, 5);
        DrawString(text);
        y += lineHeight;
        MoveTo(x, y);
        GetIndString(text, 3021, 6);
        DrawString(text);
    } else {
        GetIndString(text, 3021, 7);
        DrawString(text);
        x += 20;
        y += lineHeight;
        /* Each lost supply takes one line. An unpaired ox still counts
           as a yoke in the report. */
        for (i = 0; i < 8; ++i) {
            if (raftDamage.lost[i]) {
                MoveTo(x, y);
                text[0] = 0;
                losses = raftDamage.lost[i];
                if (i == oxen)
                    losses = (losses + 1) / 2;
                AppendSupply(text, i, losses);
                DrawString(text);
                NEXT_LOSS_LINE()
            }
        }
        drowned = false;
        if (raftDamage.drowned[0]) {
            drowned = true;
            MoveTo(x, y);
            text[0] = 0;
            GetIndString(suffix, 3021, 8);
            AppendString(displayGame->leaderNames[displayGame->slots[localSlot]], text);
            AppendString(leaderSpace, text);
            AppendString(suffix, text);
            DrawString(text);
            NEXT_LOSS_LINE()
        }
        /* Member zero was the leader. Companion names start at index zero
           for the first remaining member. */
        for (i = 1; i < 5; ++i) {
            if (raftDamage.drowned[i]) {
                drowned = true;
                MoveTo(x, y);
                text[0] = 0;
                GetIndString(suffix, 3021, 8);
                AppendString(raftParty.names[i - 1], text);
                AppendString(memberSpace, text);
                AppendString(suffix, text);
                DrawString(text);
                NEXT_LOSS_LINE()
            }
        }
        if (drowned)
            PlayEffect(4001);
    }
    TextFont(font);
    TextFace(face);
    TextMode(mode);
    TextSize(size);
}

#undef NEXT_LOSS_LINE

#pragma segment River

/* The width text in DITL 8070 contributes a final zero. Depth is
   stored in half feet. Round up only for the singular/plural test. */
unsigned long RiverDialog(ItemHandle item, ItemEvent *event)
{
    short feet;
    Str255 width, depth, units;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            crossingActive = 1;
            crossingCount = displayGame->count;
            NumToString(displayGame->widthTensOfFeet, width);
            feet = displayGame->depthHalfFeet / 2;
            NumToString(feet, depth);
            depth[++depth[0]] = '.';
            if (displayGame->depthHalfFeet & 1) {
                depth[++depth[0]] = '5';
                ++feet;
            } else
                depth[++depth[0]] = '0';
            if (feet == 1)
                CopyString(footText, units);
            else
                CopyString(feetText, units);
            ParamText(width, depth, units, 0);
        } else {
            if (displayGame->landmark == bigBlueRiver || displayGame->landmark == snakeRiver)
                SuspendIndexedItem(item, 3);
            if (displayGame->landmark != snakeRiver)
                SuspendIndexedItem(item, 4);
        }
        if (crossingCount == 1)
            return DIALOG_RESOURCE(riverSingle, 8070);
        else
            return DIALOG_RESOURCE(riverTrain, 8070);
    case clickItem:
        /* Shallow water blocks floating and ferry service. */
        if (event->detail.where.h == caulk && displayGame->depthHalfFeet < minFloatHalfFeet) {
            QueueAction(NoCaulking);
            return 1;
        }
        if (event->detail.where.h == ferry) {
            if (displayGame->depthHalfFeet < minFerryHalfFeet) {
                QueueAction(NoFerry);
                return 1;
            }
            if (displayGame->records[displayGame->slots[localSlot]].cents < ferryCents) {
                QueueAction(FerryCost);
                return 1;
            }
        }
        if (event->detail.where.h == guide &&
            displayGame->records[displayGame->slots[localSlot]].supplies[clothing] < guideClothes) {
            QueueAction(GuideCost);
            return 1;
        }
        if (event->detail.where.h == riverHelpButton) {
            QueueAction(RiverHelp);
            return 1;
        }
        StartCrossing(event->detail.where.h);
        break;
    case closeItem:
        break;
    }
    return 1;
}

/* Depth is in half feet. The animation calls this after a mishap.
   A guide has already changed the choice to a ford or float. */
void RiverLosses(void)
{
    short depth;
    depth = displayGame->depthHalfFeet;
    switch (crossingChoice) {
    case ford:
        if (depth < 5) {
            LoseSupplies(GameRandom(30) + 10);
        } else {
            LoseSupplies(depth * 5);
            if (depth > 2)
                LoseOxen((depth - 2) * 5);
            if (depth > 5)
                LosePeople((depth - 5) * 5);
        }
        break;
    case caulk:
        LoseSupplies((RiverDifficulty() + 10) / 4);
        if (depth > 6)
            LosePeople((depth - 6) * 4 / 3);
        break;
    case ferry:
        LoseSupplies(80);
        LoseOxen(50);
        LosePeople(20);
        break;
    }
}

/* Both mud and wet supplies leave the animation on its safe path.
   The separate result selects the notice after the animation. */
void CrossRiver(void)
{
    short landmark, difficulty, depth;

    difficulty = RiverDifficulty();
    landmark = displayGame->landmark;
    depth = displayGame->depthHalfFeet;
    crossingAnimation = safe;
    crossingResult = safe;
    switch (crossingChoice) {
    case ford:
        /* Depth is in half feet. At two and a half feet the supplies
           get wet. At three feet or more a ford swamps the wagon. */
        if (depth < 5) {
            if ((landmark == greenRiver || landmark == snakeRiver) && GameRandom(100) < 16) {
                crossingAnimation = tipped;
                crossingResult = tipped;
            }
            if (landmark == bigBlueRiver && GameRandom(100) < 40)
                crossingResult = stuckInMud;
        } else if (depth < 6) {
            crossingResult = wetSupplies;
        } else {
            crossingAnimation = swamped;
            crossingResult = swamped;
        }
        break;
    case caulk:
        if (depth >= 5 && GameRandom(100) < difficulty * 5) {
            crossingAnimation = tipped;
            crossingResult = tipped;
        }
        break;
    case ferry:
        if (depth >= 5) {
            if ((difficulty > 10 && GameRandom(100) < 10)
                || (difficulty > 5 && difficulty <= 10 && GameRandom(100) < 5)) {
                crossingAnimation = tipped;
                crossingResult = tipped;
            }
        }
        break;
    case guide:
        /* A guide chooses the method by depth and uses lower risks
           than the same crossing without help. */
        if (depth < 5) {
            crossingChoice = ford;
            if ((landmark == greenRiver || landmark == snakeRiver) && GameRandom(1000) < 32) {
                crossingAnimation = tipped;
                crossingResult = tipped;
            }
            if (landmark == bigBlueRiver && GameRandom(100) < 8)
                crossingResult = stuckInMud;
        } else {
            crossingChoice = caulk;
            if (GameRandom(100) < difficulty) {
                crossingAnimation = tipped;
                crossingResult = tipped;
            }
        }
        break;
    }
}

/* Below 1.5 feet the wagon cannot float. Show the shallow water warning
   in the layout for a single wagon or a train. */
unsigned long NoCaulking(ItemHandle item, ItemEvent *event)
{
    RiverNotice(item, event);
    if (event->kind == openItem) {
        if (crossingCount == 1)
            return DIALOG_RESOURCE(riverSingle, 8071);
        else
            return DIALOG_RESOURCE(riverTrain, 8071);
    }
    return 1;
}

/* Once the dialog exists, tell the model this wagon has entered the
   crossing and attach the river animation to the first panel. */
unsigned long ShowRiver(ItemHandle item, ItemEvent *event)
{
    if (event->kind == openItem) {
        if ((**item).data) {
            SendModelCommand(10, 0, 0, 0);
            SetDPItem(item, 1, AnimateRiver, 0);
        }
        return DIALOG_RESOURCE(crossingSceneStyle, 5310);
    }
    return 0;
}

unsigned long AnimateRiver(ItemHandle item, ItemEvent *event)
{
    short i, offset;
    Boolean snowy;
    ItemEvent reset;
    Rect bounds;
    MenuHandle menu;

    snowy = displayGame->totalSnow > 0;
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            /* The three crossing methods use the same order in both sets
               of scripts. Safe crossings start at 7 and accidents at 10. */
            if (crossingChoice == ford)
                offset = 2;
            else if (crossingChoice == caulk)
                offset = 0;
            else
                offset = 1;
            StartTimer(item, 0);
            riverFrames = (SpriteFrame *)NewPtr(20 * sizeof(SpriteFrame));
            riverMasks = (SpriteFrame *)NewPtr(20 * sizeof(SpriteFrame));
            riverImages = OpenImages(5310, 15310, 0, 20, displayDepth);
            LoadFrames(riverImages, riverFrames, 0, 20, true);
            /* Substitute the snowy frames in place so the scripts can
               keep referring to frames 1 and 2. */
            if (snowy && colorDisplay) {
                riverFrames[1] = riverFrames[18];
                riverFrames[2] = riverFrames[19];
            }
            bounds = (**item).bounds;
            InitAnimator(&riverAnimator, &bounds, 0, displayDepth, displayDevice);
            riverActive = true;
            MakeMask(&riverFrames[7], &riverMasks[7]);
            MakeMask(&riverFrames[9], &riverMasks[9]);
            MakeMask(&riverFrames[12], &riverMasks[12]);
            if (crossingAnimation == safe) {
                CreateSprite(&riverAnimator, 5310, 7 + offset, riverFrames, riverMasks, 20, -1);
                CreateSprite(&riverAnimator, 5310, 1, riverFrames, 0, 20, 0);
            } else {
                for (i = 3; i <= 6; i++)
                    CreateSprite(&riverAnimator, 5310, i, riverFrames, 0, 20, 0);
                CreateSprite(&riverAnimator, 5310, 10 + offset, riverFrames, riverMasks, 20, -1);
            }
            CreateSprite(&riverAnimator, 5310, 2, riverFrames, 0, 20, 0);
            CreateSprite(&riverAnimator, 5310, 0, riverFrames, 0, 20, 0);
            StepAnimator(&riverAnimator, 0, true, false);
            riverStep = 0;
        }
        break;
    case tickItem:
        if (riverActive) {
            if (riverAnimator.first) {
                if (!(**item).suspendCount && TickCount() >= riverTime) {
                    riverTime = TickCount() + 3;
                    StepAnimator(&riverAnimator, 0, true, true);
                    /* Time the sound cues by animation step. Tipping and swamping
                       interrupt the crossing sound at different points. */
                    if (riverStep == 8) {
                        StopEffect();
                        PlayEffect(4008);
                    } else if (riverStep == 113 && crossingAnimation == safe) {
                        StopEffect();
                        PlayEffect(4010);
                    } else if (riverStep == 52 && crossingAnimation == tipped) {
                        StopEffect();
                        PlayEffect(4014);
                    } else if (riverStep == 67 && crossingAnimation == swamped) {
                        StopEffect();
                        PlayEffect(4014);
                    } else if (!EffectBusy() && riverStep < 113 && riverStep > 15 &&
                               !(crossingAnimation == tipped && riverStep > 52) &&
                               !(crossingAnimation == swamped && riverStep > 67))
                        StartEffect(4009);
                    ++riverStep;
                }
            } else {
                CloseAction(ShowRiver);
                CloseAction(CrossingNotice);
                riverActive = false;
                QueueAction(EndCrossing);
                StopEffect();
            }
        }
        break;
    case drawItem:
        if (riverActive) {
            /* If the drawing surface was lost, rebuild the scene
               and advance the scripts to the previous frame. */
            offset = event->detail.where.h;
            if (offset) {
                reset.kind = closeItem;
                AnimateRiver(item, &reset);
                i = riverStep;
                reset.kind = openItem;
                AnimateRiver(item, &reset);
                riverStep = i;
                while (i--)
                    StepAnimator(&riverAnimator, 0, true, false);
            }
            bounds = (**item).bounds;
            StepAnimator(&riverAnimator, &bounds, false, true);
        }
        break;
    case closeItem:
        CloseAnimator(&riverAnimator);
        DisposeImages(riverImages);
        ReleaseFrames(&riverMasks[7], 1);
        ReleaseFrames(&riverMasks[9], 1);
        ReleaseFrames(&riverMasks[12], 1);
        DisposPtr((Ptr)riverFrames);
        DisposPtr((Ptr)riverMasks);
        StopTimer(item);
        menu = GetMHandle(1001);
        EnableItem(menu, 6);
        EnableItem(menu, 7);
        EnableItem(menu, 2);
        EnableItem(menu, 4);
        break;
    default:
        return 0;
    }
    return 1;
}

/* In a train, wait for the other wagons. If the host changes or
   the local flag is still clear after 300 ticks, close the wait
   panel and start the animation. */
unsigned long WaitForCrossing(ItemHandle item, ItemEvent *event)
{
    ItemHandle field;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            crossingHost = displayGame->host;
            crossingRoute = displayGame->hostRoute;
            crossingDeadline = TickCount() + 300;
            field = FindItem(item, 2);
            readyBounds = (**field).bounds;
            StartTimer(item, 0);
            field = FindItem(item, 3);
            waitingBounds = (**field).bounds;
            SetItemSize(item, 1, 14);
            SetItemFace(item, 1, bold);
            SetItemSize(item, 4, 14);
            SetItemFace(item, 4, bold);
            SetItemSize(item, 5, 14);
            SetItemFace(item, 5, bold);
            waitingCount = 0;
            readyCount = 0;
            previousWaiting = 0;
            previousReady = 0;
            /* Show the local wagon as ready until the host's first count
               arrives. Poll the model every quarter second. */
            DrawWagonCounts(1, displayGame->count - 1, readyBounds, waitingBounds);
            StartTimer(item, 15);
        }
        return DIALOG_RESOURCE(crossingWaitStyle, 6360);
    case tickItem:
        previousReady = readyCount;
        previousWaiting = waitingCount;
        readyCount = CountFlags(displayGame, -1, 0, 8);
        waitingCount = displayGame->count - readyCount;
        /* The five-second deadline applies only when the host has yet
           to mark this wagon ready. Other wagons may take longer. */
        if (waitingCount == 0 ||
            (TickCount() > crossingDeadline &&
             !(displayGame->records[displayGame->slots[localSlot]].extraFlags & 8)) ||
            displayGame->host != crossingHost || displayGame->hostRoute != crossingRoute) {
            DrawWagonCounts(readyCount, waitingCount, readyBounds, waitingBounds);
            CloseAction(WaitForCrossing);
            return 1;
        }
        if (readyCount == previousReady && waitingCount == previousWaiting)
            return 1;
        DrawWagonCounts(readyCount, waitingCount, readyBounds, waitingBounds);
        previousReady = readyCount;
        previousWaiting = waitingCount;
        break;
    case drawItem:
        DrawWagonCounts(readyCount, waitingCount, readyBounds, waitingBounds);
        break;
    case closeItem:
        StopTimer(item);
        QueueAction(ShowRiver);
        QueueAction(CrossingNotice);
        break;
    default:
        return 0;
    }
    return 1;
}

/* Erase the old ready and waiting totals so shorter numbers leave no
   stray digits. Restore the dialog's font after drawing both counts. */
void DrawWagonCounts(short ready, short waiting, Rect readyArea, Rect waitingArea)
{
    Str255 text;
    FontInfo info;
    short font, size, face;

    font = qd.thePort->txFont;
    size = qd.thePort->txSize;
    face = qd.thePort->txFace;
    TextFont(6322);
    TextSize(14);
    TextFace(bold);
    GetFontInfo(&info);
    NumToString(ready, text);
    EraseRect(&readyArea);
    MoveTo(readyArea.left, readyArea.top + info.ascent);
    DrawString(text);
    NumToString(waiting, text);
    EraseRect(&waitingArea);
    MoveTo(waitingArea.left, waitingArea.top + info.ascent);
    DrawString(text);
    TextFont(font);
    TextSize(size);
    TextFace(face);
}

/* Broadcast the choice, charge the local wagon and roll the crossing.
   The CD asks SendMessage for 24 bytes starting at the eight-byte
   notice. That read extends beyond the local record. */
void StartCrossing(short choice)
{
    short i;
    MenuHandle menu;
    struct {
        unsigned char command, slot;
        short supplies[8];
        long cents;
    } payment;
    struct {
        unsigned short year;
        unsigned char month, day, event, kind, detail;
    } notice;

    menu = GetMHandle(1001);
    DisableItem(menu, 7);
    DisableItem(menu, 6);
    DisableItem(menu, 2);
    DisableItem(menu, 4);
    notice.year = displayGame->year;
    notice.month = displayGame->month;
    notice.day = displayGame->day;
    if (displayGame->count == 1)
        notice.event = 109;
    else
        notice.event = 108;
    /* Pack the wagon slot into the low five bits and the zero-based
       crossing method into the high three for JournalDecision. */
    notice.kind = 130;
    notice.detail = localSlot + ((choice - 1) << 5);
    SendMessage(0, broadcast, 0, &notice, 24, true);

    /* Send the host a change in inventory. A guide costs three
       sets of clothing and the ferry costs five dollars. */
    if (choice == guide || choice == ferry) {
        for (i = 0; i < 8; ++i)
            payment.supplies[i] = 0;
        if (choice == guide) {
            payment.supplies[clothing] = -guideClothes;
            payment.cents = 0;
        } else
            payment.cents = -ferryCents;
        payment.slot = localSlot;
        payment.command = 20;
        SendMessage(2, displayGame->host, displayGame->hostRoute, &payment, sizeof(payment), true);
    }
    crossingChoice = choice;
    CrossRiver();
    for (i = 0; i < 8; ++i)
        crossing.lost[i] = 0;
    for (i = 0; i < 5; ++i)
        crossing.drowned[i] = false;

    if (crossingCount == 1) {
        CloseAction(RiverDialog);
        QueueAction(ShowRiver);
        QueueAction(CrossingNotice);
    } else {
        SendModelCommand(15, 0, 0, 0);
        CloseAction(RiverDialog);
        QueueAction(WaitForCrossing);
    }
}

/* Supply the title before the dialog loads. Once the dialog creates its
   items, center the text in the first one. */
unsigned long CrossingNotice(ItemHandle item, ItemEvent *event)
{
    Str255 title;

    switch (event->kind) {
    case openItem:
        if (!(**item).data) {
            GetIndString(title, 3021, 4);
            ParamText(title, 0, 0, 0);
        } else
            SetItemAlignment(item, 1, 1);
        return DIALOG_RESOURCE(crossingCaptionStyle, 5400);
    }
    return 0;
}

/* The leader has a separate message. The remaining names are four
   consecutive Pascal strings in the local party record. */
unsigned long DrawCrossingLosses(ItemHandle item, ItemEvent *event)
{
    short i, count, x, y, lineHeight;
    FontInfo info;
    ItemStyle saved;
    Str255 text;

    switch (event->kind) {
    case drawItem:
        (**item).attributes = lossStyle;
        UseItemStyle(item, &saved);
        GetFontInfo(&info);
        /* Both coordinates use the same handle. Spelling both reads
           as **item makes MPW spill the pointer into a stack local. */
        x = (**item).bounds.left;
        y = item[0]->bounds.top + info.ascent;
        lineHeight = info.ascent + info.descent + info.leading;
        count = 0;
        for (i = 0; i < 8; ++i)
            if (crossing.lost[i])
                ++count;
        for (i = 0; i < 5; ++i)
            if (crossing.drowned[i])
                ++count;
        MoveTo(x, y);
        if (count == 0) {
            GetIndString(text, 3021, 5);
            DrawString(text);
            y += lineHeight;
            MoveTo(x, y);
            GetIndString(text, 3021, 6);
            DrawString(text);
        } else {
            GetIndString(text, 3021, 7);
            DrawString(text);
            x += 50;
            for (i = 0; i < 8; ++i) {
                if (crossing.lost[i]) {
                    MoveTo(x, y);
                    text[0] = 0;
                    count = crossing.lost[i];
                    if (i == oxen)
                        count = (count + 1) / 2;
                    AppendSupply(text, i, count);
                    DrawString(text);
                    y += lineHeight;
                }
            }
            if (crossing.drowned[0]) {
                MoveTo(x, y);
                GetIndString(text, 1522, 25);
                DrawString(text);
                y += lineHeight;
            } else {
                Record *party = &displayGame->records[displayGame->slots[localSlot]];
                for (i = 1; i < 5; ++i) {
                    if (crossing.drowned[i]) {
                        MoveTo(x, y);
                        DrawString(party->names[i - 1]);
                        GetIndString(text, 3021, 8);
                        DrawString(text);
                        y += lineHeight;
                    }
                }
            }
        }
        UseItemStyle(0, &saved);
        break;
    default:
        return 0;
    }
    return 1;
}

/* The original switch uses 9 here, although Snake is 11 elsewhere.
   Without a match the 68000 uses the incoming value in D7. This
   uninitialized local reproduces that build-specific behavior.
   Use the explicit fallback in river.cpp for portable simulations. */
short RiverDifficulty(void)
{
    short difficulty;

    switch (displayGame->landmark) {
    case kansasRiver:  difficulty = 300; break;
    case bigBlueRiver: difficulty = 200; break;
    case greenRiver:   difficulty = 500; break;
    case 9:            difficulty = 700; break;
    }
    difficulty = (difficulty + displayGame->totalRain) / 100;
    return difficulty;
}

/* The command packet includes all five member flags. Report deaths
   separately only when at least one party member survives. */
void SendCrossingLosses(void)
{
    short i, drowned;
    Record *party;

    party = &displayGame->records[displayGame->slots[localSlot]];
    crossing.command = 60;
    crossing.slot = localSlot;
    SendMessage(2, displayGame->host, displayGame->hostRoute, &crossing, sizeof(crossing), true);
    for (i = 0, drowned = 0; i < 5; ++i) {
        if (crossing.drowned[i] && party->healthCondition[i] != dead)
            ++drowned;
    }
    if (drowned && party->living - drowned > 0)
        BroadcastPartyEvent(53, localSlot, drowned, false);
}

/* Show this notice when the wagon has less than the $5 ferry fare.
   Dismissing it returns the player to the crossing choices. */
unsigned long FerryCost(ItemHandle item, ItemEvent *event)
{
    RiverNotice(item, event);
    if (event->kind == openItem) {
        if (crossingCount == 1)
            return DIALOG_RESOURCE(riverSingle, 8073);
        else
            return DIALOG_RESOURCE(riverTrain, 8073);
    }
    return 1;
}

/* The ferry needs at least 2.5 feet of water. Explain the shallow water
   restriction before offering the crossing choices again. */
unsigned long NoFerry(ItemHandle item, ItemEvent *event)
{
    RiverNotice(item, event);
    if (event->kind == openItem) {
        if (crossingCount == 1)
            return DIALOG_RESOURCE(riverSingle, 8072);
        else
            return DIALOG_RESOURCE(riverTrain, 8072);
    }
    return 1;
}

/* Clicking a notice returns to the crossing choices. */
void RiverNotice(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data)
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        break;
    case clickItem:
        QueueAction(RiverDialog);
        break;
    case closeItem:
        ClearDialogKeys();
        if (crossingCount != 1)
            StopTimer(item);
        break;
    }
}

/* Match the available crossing choices. Omit ferry help at the Big Blue
   and Snake rivers and offer guide help only at the Snake. */
unsigned long RiverHelp(ItemHandle item, ItemEvent *event)
{
    RiverNotice(item, event);
    if (event->kind == openItem) {
        if ((**item).data) {
            if (displayGame->landmark == bigBlueRiver || displayGame->landmark == snakeRiver)
                SuspendIndexedItem(item, 3);
            if (displayGame->landmark != snakeRiver)
                SuspendIndexedItem(item, 4);
        }
        (**item).attributes = helpStyle;
        if (crossingCount == 1)
            return DIALOG_RESOURCE(riverSingle, 8075);
        else
            return DIALOG_RESOURCE(riverTrain, 8075);
    }
    return 1;
}

/* The guide requires three sets of clothing. A wagon that cannot pay
   returns to the crossing choices after this notice. */
unsigned long GuideCost(ItemHandle item, ItemEvent *event)
{
    RiverNotice(item, event);
    if (event->kind == openItem) {
        if (crossingCount == 1)
            return DIALOG_RESOURCE(riverSingle, 8074);
        else
            return DIALOG_RESOURCE(riverTrain, 8074);
    }
    return 1;
}

/* Test once per pair, then cap the loss at the actual team size. */
void LoseOxen(short chance)
{
    short i, pairs;
    Record *party;

    party = &displayGame->records[displayGame->slots[localSlot]];
    pairs = (party->supplies[oxen] + 1) / 2;
    for (i = 0; i < pairs; ++i)
        if (GameRandom(100) < chance)
            ++crossing.lost[oxen];
    crossing.lost[oxen] *= 2;
    if (crossing.lost[oxen] > party->supplies[oxen])
        crossing.lost[oxen] = party->supplies[oxen];
}

/* Only test the leader if the other rolls leave one survivor. */
void LosePeople(short chance)
{
    short member, remaining;
    Record *party;

    party = &displayGame->records[displayGame->slots[localSlot]];
    remaining = party->living;
    for (member = 1; member < party->members; ++member) {
        if (party->healthCondition[member] != dead && GameRandom(100) < chance) {
            crossing.drowned[member] = 1;
            --remaining;
        }
    }
    if (remaining == 1 && party->healthCondition[0] != dead && GameRandom(100) < chance)
        crossing.drowned[0] = 1;
}

/* Excess wagon weight adds twenty percentage points. The loss
   packet keeps the eight supply slots in the same order as the wagon. */
void LoseSupplies(short chance)
{
    short i;
    Record *party;

    party = &displayGame->records[displayGame->slots[localSlot]];
    if (party->weight > 2750)
        chance += 20;
    for (i = 1; i <= 7; ++i)
        if (party->supplies[i] && GameRandom(100) < chance)
            crossing.lost[i] = GameRandom(party->supplies[i] + 1);
}

#pragma segment Startup

/* Reset the available games and both copies of the wagon roster
   before opening the welcome panel. */
void EnterLobby(void)
{
    short i;
    MenuHandle menu;
    Record *display, *party;

    FindService();
    InitJournal();
    sessionState = 1;
    menu = GetMHandle(1001);
    EnableItem(menu, 6);
    DisableItem(menu, 1);
    activityDepth = 0;
    game->count = 0;
    game->host = 255;
    displayGame->host = 255;
    game->hostRoute = 0;
    displayGame->hostRoute = 0;
    game->flags = 0;
    displayGame->flags = 0;
    lobby.gameName[0] = 0;
    lobbyTime = TickCount();
    for (i = 0; i < 60; ++i) {
        listings[i].status = 0;
        listings[i].sender = 0;
        listings[i].route = 0;
        listings[i].name[0] = 0;
        listings[i].gameName[0] = 0;
    }
    display = displayGame->records;
    party = game->records;
    for (i = 0; i < maxRecords; ++i, ++display, ++party) {
        game->slots[i] = 255;
        display->recipient = 255;
        display->route = 0;
        party->recipient = 255;
        party->route = 0;
    }
    lobbyCount = 0;
    players = 0;
    PktAddFilter(6, ReceiveLobby);
    lobby.status = 2;
    QueueAction(Welcome);
}

/* Announce departure before removing the kind 6 callback.
   Both copies of the model go idle. */
void LeaveLobby(void)
{
    MenuHandle menu;

    lobby.status = 1;
    SendMessage(6, broadcast, 0, &lobby, sizeof(lobby), false);
    lobby.status = 0;
    RemoveHandler(6);
    displayGame->flags = 0;
    game->flags = 0;
    menu = GetMHandle(1001);
    EnableItem(menu, 7);
}

/* Refresh the lobby announcement and drop entries older than
   2,250 ticks. Player slots and game listings have separate clocks.
   A listing moved into an expired slot waits for the next scan. */
void UpdateLobby(void)
{
    short i, last;
    long now, deadline;

    now = TickCount();
    if (lobbyTime > 2 && now > lobbyTime + 300)
        lobbyTime = 0;
    for (i = game->count - 1; i >= 0; --i) {
        if (now > playerSeen[i] + 2250) {
            last = game->count - 1;
            if (i != last) {
                playerSeen[i] = playerSeen[last];
                game->records[i] = game->records[last];
            }
            --game->count;
            playerSeen[last] = 0;
            game->records[last].recipient = 255;
            game->records[last].route = 0;
        }
    }
    for (i = 0; i < lobbyCount; ++i) {
        deadline = listings[i].lastSeen + 2250;
        if (now > deadline) {
            --lobbyCount;
            if (i != lobbyCount)
                listings[i] = listings[lobbyCount];
            listings[lobbyCount].status = 0;
            listings[lobbyCount].sender = 0;
            listings[lobbyCount].route = 0;
            listings[lobbyCount].name[0] = 0;
            listings[lobbyCount].gameName[0] = 0;
        }
    }
    SendMessage(6, broadcast, 0, &lobby, sizeof(lobby), false);
}

/* A listing is identified by its sender and route. A player in the
   selected game also has a wagon record with the party and supplies. */
void ReceiveLobby(Ptr bytes)
{
    short i, slot;
    Fragment *header;
    LobbyMessage *update;
    Record *party;

    header = (Fragment *)bytes;
    update = (LobbyMessage *)(bytes + sizeof(Fragment));
    slot = -1;
    for (i = 0; i < lobbyCount; ++i) {
        if (header->source == listings[i].sender &&
            header->sourceRoute == listings[i].route) {
            slot = i;
            break;
        }
    }
    if (slot > -1) {
        if (update->status < 2) {
            /* Fill the vacant listing with the last one. Its old slot
               must be cleared even when it was the one being removed. */
            --lobbyCount;
            if (slot != lobbyCount)
                listings[slot] = listings[lobbyCount];
            listings[lobbyCount].status = 0;
            listings[lobbyCount].sender = 0;
            listings[lobbyCount].route = 0;
            listings[lobbyCount].name[0] = 0;
            listings[lobbyCount].gameName[0] = 0;
            return;
        }
        listings[slot].status = update->status;
        listings[slot].lastSeen = TickCount();
        if (update->status >= 3) {
            CopyString(update->gameName, listings[slot].gameName);
            CopyString(update->names[0], listings[slot].name);
        } else {
            listings[slot].name[0] = 0;
            listings[slot].gameName[0] = 0;
        }
    } else {
        if (update->status < 2)
            return;
        if (lobbyCount < 60) {
            slot = lobbyCount;
            listings[slot].sender = header->source;
            listings[slot].route = header->sourceRoute;
            listings[slot].status = update->status;
            listings[slot].lastSeen = TickCount();
            listings[slot].name[0] = 0;
            listings[slot].gameName[0] = 0;
            ++lobbyCount;
        }
    }
    switch (update->status) {
    case 2:
        lobbyTime = TickCount();
        break;
    case 3:
        if (SameString(lobby.gameName, update->gameName))
            lobbyTime = TickCount();
        break;
    case 4:
        if (lobby.status < 3 || !SameString(lobby.gameName, update->gameName))
            return;
        /* The original rechecks the status after SameString,
           even though this case was entered for status 4. */
        if (update->status == 3)
            lobbyTime = TickCount();
        /* Status 4 carries a complete wagon. The game roster has its
           own order, so find the sender and route again there. */
        slot = -1;
        party = game->records;
        for (i = 0; i < game->count; ++i, ++party) {
            if (header->source == party->recipient && header->sourceRoute == party->route) {
                slot = i;
                break;
            }
        }
        if (slot < 0) {
            if (game->count < 30)
                ++game->count;
            else {
                party = game->records;
                for (i = 0; i < maxRecords; ++i, ++party)
                    if (header->source > party->recipient)
                        return;
                i = 1;
                party = &game->records[1];
            }
        }
        playerSeen[i] = lobbyTime;
        CopyString(update->names[0], game->leaderNames[i]);
        for (i = 0; i < 4; ++i)
            CopyString(update->names[i + 1], party->names[i]);
        party->occupation = update->occupation;
        party->cents = update->cents;
        for (i = 0; i < 8; ++i)
            party->supplies[i] = update->supplies[i];
        party->living = update->living;
        party->recipient = header->source;
        party->route = header->sourceRoute;
        break;
    }
}

/* The welcome panel opens the registration form on Continue. */
unsigned long Welcome(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetDialogKeys(item, 1, 1, 0, 0, 1, 0, 0);
            StartEffect(10001);
        } else
            (**item).attributes = welcomeStyle;
        return DIALOG_RESOURCE(fullWindowStyle, 9220);
    case clickItem:
        switch (event->detail.where.h) {
        case 1:
            StopEffect();
            CloseAction(Welcome);
            QueueAction(SignUp);
            break;
        }
        break;
    default:
        return 0;
    }
    return 1;
}

/* The sign-up form has five name fields starting with the leader.
   The four picture items start at firstPortrait. */
enum {
    continueButton = 1, leaderField, firstCompanion, backdrop = 7,
    occupationList, helpButton, firstPortrait = 13
};
enum { suggestedNames = 3006 };

/* Occupation radio buttons. The upper word gives the dialog style,
   the lower word selects its item list. ph is the parent item handle. */
#define NAME_OINFO DIALOG_RESOURCE(fullWindowStyle, 9022)

/* Compact the accepted names so a blank field never creates a gap. */
unsigned long SignUp(ItemHandle ph, ItemEvent *event)
{
    short i, j, swap;
    short order[10];
    Str255 text;
    Record *party;

    switch (event->kind) {
    case openItem:
        if ((**ph).data) {
            LoadConfiguration();
            SetDPItem(ph, backdrop, PatternItem, (unsigned long)&qd.gray);
            SetDPItem(ph, occupationList, RadioUPanel, NAME_OINFO);
            for (i = 0, j = 0; i < 4; ++i) {
                if (i > 0)
                    j = i + 1;
                SetDPItem(ph, i + firstPortrait, DisplayPicture, 0);
                SetItemPicture(ph, i + firstPortrait, 9010, 19010, j, displayDepth, false);
            }
            /* The CD counts the enabled journeys here, but only
               uses the separate slot search on confirmation. */
            j = 0;
            for (i = 0; i < 8; ++i)
                if (settings.journeyEnabled[i])
                    ++j;
            lobby.occupation = occupationBanker;
            journeyIndex = 0;
            /* Shuffle the ten suggested names, then take entries
               one through four, leaving entry zero unused. */
            for (i = 0; i < 10; ++i)
                order[i] = i;
            for (i = 0; i < 10; ++i) {
                j = GameRandom(10);
                swap = order[i];
                order[i] = order[j];
                order[j] = swap;
            }
            for (i = 1; i < 5; ++i) {
                GetIndString(text, suggestedNames, order[i] + 1);
                SetItemText(ph, i + leaderField, text);
            }
        }
        ClearDialogKeys();
        limitEditWidth = 1;
        editWidth = 117;
        return DIALOG_RESOURCE(fullWindowStyle, 9020);
    case clickItem:
        switch (event->detail.where.h) {
        case helpButton:
            QueueAction(OccupationHelp);
            break;
        case occupationList:
            lobby.occupation = event->detail.where.v - 1;
            break;
        case continueButton:
            /* The journey supplies a name. The selected occupation
               in lobby.occupation independently sets the starting cash. */
            for (i = 0; i < 8; ++i) {
                if (settings.journeyEnabled[i])
                    --journeyIndex;
                if (journeyIndex < 0)
                    break;
            }
            journeyIndex = i;
            ItemText(ph, leaderField, text);
            if (text[0] >= 1 && text[0] <= 15) {
                game->count = 1;
                CopyString(text, lobby.names[0]);
                CopyString(text, game->leaderNames[0]);
                lobby.living = 1;
                party = game->records;
                /* Leave out blank or overlong names. The lobby includes the
                   leader in slot zero, while the wagon stores companions only. */
                for (i = 0, j = 1; i < 4; ++i) {
                    ItemText(ph, i + firstCompanion, text);
                    if (text[0] >= 1 && text[0] <= 15) {
                        CopyString(text, party->names[j - 1]);
                        CopyString(text, lobby.names[j++]);
                        ++lobby.living;
                    }
                }
                party->living = lobby.living;
                party->occupation = lobby.occupation;
                for (j = 0; j < 8; ++j)
                    party->supplies[j] = lobby.supplies[j];
                party->recipient = sender;
                party->route = senderRoute;
                lobby.cents = startingCash[lobby.occupation];
                party->cents = lobby.cents;
                CopyString(settings.journeyNames.bySlot[journeyIndex], lobby.gameName);
                CopyString(settings.journeyNames.bySlot[journeyIndex], game->gameName);
                playerSeen[0] = lobbyTime = TickCount();
                storeMode = 1;
                limitEditWidth = 0;
                lobby.status = 3;
                QueueAction(BuySupplies);
            } else
                QueueAction(NameRequired);
            break;
        }
        break;
    }
    return 1;
}

/* The wagon leader's name must be 1 to 15 characters long. Dismiss the
   warning and return to the sign-up form for correction. */
unsigned long NameRequired(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        if ((**item).data) {
            SetItemAlignment(item, 2, 1);
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        }
        return DIALOG_RESOURCE(overlayStyle, 9019);
    case clickItem:
        ClearDialogKeys();
        CloseAction(NameRequired);
        break;
    }
    return 1;
}

/* Open help over the sign-up form. Accepting the help dialog clears its
   keyboard shortcuts and leaves the occupation choice intact. */
unsigned long OccupationHelp(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case openItem:
        (**item).attributes = helpStyle;
        if ((**item).data)
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        return DIALOG_RESOURCE(overlayStyle, 9021);
    case clickItem:
        ClearDialogKeys();
        CloseAction(OccupationHelp);
        break;
    }
    return 1;
}

/* The local player is the sole wagon and the host. Keep a saved
   copy before marking the live game and display as active. */
void StartLocalJourney(void)
{
    Record *party;
    short i;

    lobby.status = 0;
    RemoveHandler(6);
    lobbyTime = 1;
    game->captain = 255;
    game->month = 3;
    game->day = 1;
    displayGame->flags = 0;
    displayGame->host = 255;
    displayGame->hostRoute = 0;
    InitTravel();
    displayGame->records[0].recipient = sender;
    displayGame->records[0].route = senderRoute;
    game->records[0].recipient = sender;
    game->records[0].route = senderRoute;
    party = game->records;
    for (i = 0; i < 8; ++i)
        party->supplies[i] = lobby.supplies[i];
    party->cents = lobby.cents;
    game->count = 1;
    game->slotCount = 1;
    game->recordCount = 1;
    game->host = sender;
    game->hostRoute = senderRoute;
    game->captain = 255;
    CopyModel(game, displayGame);
    CopyModel(game, savedGame);
    game->flags = trainActive;
    displayGame->flags = trainActive;
    QueueAction(ChooseDeparture);
}

/* The buttons run from March through August. Only March seeds
   accumulated snow. The initial rainfall declines each month. */
unsigned long ChooseDeparture(ItemHandle item, ItemEvent *event)
{
    enum { monthButtonOffset = 1 - 3 };
    MenuHandle menu;

    switch (event->kind) {
    case openItem:
        if ((**item).data)
            StartEffect(10002);
        return DIALOG_RESOURCE(fullWindowStyle, 9080);
    case clickItem:
        StopEffect();
        game->month = event->detail.where.h - monthButtonOffset;
        if (game->month == 3)
            game->totalSnow = GameRandom(1200);
        game->totalRain = (8 - game->month) * 100 + GameRandom(100);
        game->weather = 0;
        game->temperature = RollTemperature();
        displayGame->startMonth = displayGame->month = game->startMonth = game->month;
        game->day = 1;
        displayGame->startDay = displayGame->day = game->startDay = game->day;
        OpenTrail();
        sessionState = 2;
        menu = GetMHandle(1001);
        EnableItem(menu, 4);
        EnableItem(menu, 2);
        EnableItem(menu, 6);
        EnableItem(menu, 7);
        break;
    }
    return 1;
}

#undef DIALOG_RESOURCE

#pragma segment UnPack

void LoadUnPackSegment(void)
{
}

/* Palette controls do not consume a row. A later control may use
   an earlier row's palette, either whole or with a shorter count. */
#define READ_PALETTE(data) \
    for (i = 0; i < paletteCount; ++i) \
        paletteIndex[i] = data[i + 1]; \
    if (swapColors) { \
        for (i = 0; i < paletteCount; ++i) { \
            if (paletteIndex[i] == 2) \
                paletteIndex[i] = replaceTwo; \
            if (paletteIndex[i] == 1) \
                paletteIndex[i] = replaceOne; \
        } \
    }
#define PACKED_BYTES(count, bits) (((count) * (bits) + 7) / 8)

/* Width and height are little-endian. Each command selects one
   of four row formats with the top two header bits. */
Ptr UnpackImage(Ptr source, Ptr pixels)
{
    unsigned short height, packedSize, samples;
    unsigned char *packed, *values, *data, *dest;
    unsigned short row;
    unsigned char header, format, run, table, operation, color;
    long length;
    /* MPW-specific behavior. The CD passes the old value of consumed
       to UnpackRuns even when the first row has left it uninitialized.
       Main 16be ignores this last argument and returns a fresh count.
       A portable implementation should initialize consumed to zero. */
    unsigned short i, width, consumed;
    unsigned char bits;
    unsigned char *input;

    width = ((unsigned char *)source)[1] * 256 + ((unsigned char *)source)[0];
    height = ((unsigned char *)source)[3] * 256 + ((unsigned char *)source)[2];
    packed = (unsigned char *)*imageBuffer;
    values = (unsigned char *)*secondBuffer;
    input = (unsigned char *)source + 5;
    dest = (unsigned char *)pixels;
    row = 0;
    /* Rows have a fixed output width but a variable input size.
       Follow the decoder's byte count to find the next header. */
    while (row < height) {
        dest = (unsigned char *)pixels + row * width;
        header = *input;
        ++input;
        format = (header >> 6) & 3;
        switch (format) {
        case 0:     /* signed palette deltas */
            bits = (header >> 3) & 7;
            run = header & 7;
            samples = input[1] * 256 + input[0];
            /* Run code 7 selects blocks, codes 1 to 6 give the run width,
               and zero leaves the packed fields directly in the input. */
            if (run == 7) {
                packedSize = PACKED_BYTES(samples, bits);
                consumed = UnpackBlocks(input + 2, packed, packedSize);
                input += consumed + 2;
                ExpandSigned(packed, values, samples, bits);
            } else if (run > 0) {
                packedSize = PACKED_BYTES(samples, bits);
                consumed = UnpackRuns(input + 2, packed, packedSize, run, consumed);
                input += consumed + 2;
                ExpandSigned(packed, values, samples, bits);
            } else {
                ExpandSigned(input + 2, values, samples, bits);
                input += PACKED_BYTES(samples, bits) + 2;
            }
            consumed = ApplyDeltas(values, dest, width, bits);
            ++row;
            break;
        case 1:     /* each palette index starts at zero and may span several fields */
            bits = (header >> 3) & 7;
            run = header & 7;
            samples = input[1] * 256 + input[0];
            if (run == 7) {
                packedSize = PACKED_BYTES(samples, bits);
                consumed = UnpackBlocks(input + 2, packed, packedSize);
                input += consumed + 2;
                UnpackFields(packed, values, samples, bits);
            } else if (run > 0) {
                data = input + 2;
                packedSize = PACKED_BYTES(samples, bits);
                consumed = UnpackRuns(data, packed, packedSize, run, consumed);
                input += consumed + 2;
                UnpackFields(packed, values, samples, bits);
            } else {
                data = input + 2;
                UnpackFields(data, values, samples, bits);
                input += PACKED_BYTES(samples, bits) + 2;
            }
            consumed = ExpandPaletteIndices(values, dest, width, bits, paletteIndex);
            ++row;
            break;
        case 2:     /* packed palette indices */
            bits = (header >> 3) & 7;
            run = header & 7;
            data = input;
            if (run == 7) {
                packedSize = PACKED_BYTES(width, bits);
                consumed = UnpackBlocks(input, packed, packedSize);
                input += consumed;
                data = packed;
            } else if (run > 0) {
                packedSize = PACKED_BYTES(width, bits);
                consumed = UnpackRuns(input, packed, packedSize, run, consumed);
                input += consumed;
                data = packed;
            }
            UnpackFields(data, values, width, bits);
            consumed = PACKED_BYTES(width, bits);
            if (run == 0)
                input += consumed;
            for (i = 0; i < width; ++i)
                dest[i] = paletteIndex[values[i]];
            ++row;
            break;
        case 3:     /* whole rows and palette changes */
            operation = (header >> 3) & 7;
            switch (operation) {
            case 0:
                /* The original remaps literal bytes in the source only
                   after copying each one to the output. */
                for (i = 0; i < width; ++i) {
                    dest[i] = input[i];
                    if (swapColors) {
                        if (input[i] == 2)
                            input[i] = replaceTwo;
                        if (input[i] == 1)
                            input[i] = replaceOne;
                    }
                }
                input += width;
                ++row;
                break;
            case 1:
                color = *input;
                if (swapColors) {
                    if (color == 2)
                        color = replaceTwo;
                    if (color == 1)
                        color = replaceOne;
                }
                for (i = 0; i < width; ++i)
                    dest[i] = color;
                ++input;
                ++row;
                break;
            case 2:
                data = (unsigned char *)pixels + input[0] * width;
                for (i = 0; i < width; ++i)
                    dest[i] = data[i];
                ++input;
                ++row;
                break;
            case 3:
                data = (unsigned char *)pixels + (unsigned long)(unsigned short)(input[0] + input[1] * 256) * width;
                for (i = 0; i < width; ++i)
                    dest[i] = data[i];
                input += 2;
                ++row;
                break;
            case 4:
                data = (unsigned char *)pixels + (row - 1) * width;
                for (i = 0; i < width; ++i)
                    dest[i] = data[i];
                ++row;
                break;
            case 5:
                run = header & 7;
                data = input;
                if (run == 7)
                    consumed = UnpackBlocks(input, dest, width);
                else
                    consumed = UnpackRuns(input, dest, width, run, consumed);
                input += consumed;
                ++row;
                break;
            case 6:
                table = header & 7;
                switch (table) {
                case 0:
                    paletteRows[row] = input;
                    paletteCount = *input;
                    READ_PALETTE(input)
                    input += paletteCount + 1;
                    break;
                case 2:
                    paletteCount = *input;
                    data = paletteRows[row - input[1]];
                    READ_PALETTE(data)
                    input += 2;
                    break;
                case 1:
                    data = paletteRows[row - input[0]];
                    paletteCount = *data;
                    READ_PALETTE(data)
                    ++input;
                    break;
                }
                break;
            }
            break;
        }
    }
    length = (Ptr)input - source;
    if (length % 2)
        ++input;
    return (Ptr)input;
}

#undef READ_PALETTE
#undef PACKED_BYTES

/* Read a little-endian word even when the field fits one byte.
   The loop includes the sample at the supplied limit. */
void ExpandSigned(const unsigned char *input, unsigned char *output,
                  unsigned short limit, unsigned short bits)
{
    unsigned long base, written, offset, mask, count, stride;
    unsigned long position[8], shift[8];
    unsigned long i, value, field;

    for (i = 0; i < 8; ++i) {
        position[i] = fieldByte[bits][i];
        shift[i] = fieldShift[bits][i];
    }
    mask = fieldMask[bits];
    count = fieldsPerGroup[bits];
    stride = bytesPerGroup[bits];
    base = 0;
    written = 0;
    field = 0;
    while (written <= limit) {
        offset = position[field];
        i = base + offset;
        value = input[i];
        ++i;
        value += (unsigned short)(input[i] * 256);
        offset = shift[(unsigned)field];
        value = (value >> offset) & mask;
        if (value & (1UL << (bits - 1)))
            value |= 255UL << (bits - 1);
        output[written] = value;
        ++written;
        ++field;
        if (field == count) {
            field = 0;
            base += stride;
        }
    }
}

/* Both limits extend a signed delta into the next sample. Wrap
   the resulting index within this row's palette, then emit a pixel. */
unsigned short ApplyDeltas(const unsigned char *input, unsigned char *output,
                           unsigned short width, unsigned short bits)
{
    signed char minimum;
    signed char maximum;
    unsigned short i, consumed = bits;
    signed char delta, index;
    const signed char *deltas = (const signed char *)input;

    /* The CD reuses the width counter for the input position once
       both limits are known. The starting palette index is zero. */
    maximum = 0;
    index = maximum;
    maximum = 1;
    consumed--;
    for (i = 0; i < consumed; ++i)
        maximum *= 2;
    minimum = 0 - maximum--;
    consumed = 0;
    for (i = 0; i < width; ++i) {
        delta = deltas[consumed++];
        while (delta == maximum || delta == minimum) {
            index += delta;
            delta = deltas[consumed++];
        }
        index += delta;
        if (index < 0)
            index += paletteCount;
        if (index > paletteCount - 1)
            index = index - paletteCount;
        output[i] = paletteIndex[index];
    }
    return consumed;
}

/* This stream uses a different encoding from Display's columns.
   Headers above 127 introduce literal bytes. Lower headers give the
   repeat count minus one, followed by a block width and its bytes.
   Input must expand to whole blocks. Return the source bytes consumed. */
unsigned short UnpackBlocks(const unsigned char *input, unsigned char *output,
                            unsigned short length)
{
    unsigned short written = 0;
    unsigned short consumed = 0;
    unsigned short i, offset, width;
    unsigned char count;

    while (written < length) {
        count = input[consumed];
        if (count > 127) {
            for (i = 0; i < count - 127; ++i)
                output[written++] = input[consumed + i + 1];
            consumed += count - 126;
        } else {
            ++consumed;
            width = input[consumed];
            for (i = 0; i < count + 1; ++i)
                for (offset = 1; offset <= width; ++offset)
                    output[written++] = input[consumed + offset];
            consumed += width + 1;
        }
    }
    return consumed;
}
