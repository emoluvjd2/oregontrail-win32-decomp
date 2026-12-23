/* Wagon movement and trail animation. */
#include "main.h"

#pragma segment Main

enum { tollCents = 500 };

/* Allow the current sound up to three seconds to finish before opening
   another dialog. */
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

/* Confirmation sends the host a pause request and tells the other
   wagons about the trail action. */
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

/* The frame list contains the backdrop, two scrolling strips, wagon
   frames and one image for each kind of landmark. */
unsigned long TrailAnimation(ItemHandle item, ItemEvent *event)
{
    ItemEvent redraw;
    Rect bounds;
    short paused, x, flagged, y, repaint, scrollX, frame;
    SpriteState *sprite;

    switch (event->kind) {
    case openItem:
        if ((**item).data) {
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
            frame = trailSceneFrames[savedGame->landmark + 1] + 7;
            sprite = CreateSprite(&trailAnimator, 0, 0, trailFrames, 0, 22, 0);
            trailLandmark = sprite;
            SetFrameRange(sprite, 8, frame, 21, AdvanceLandmark);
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
            scrollX = -TRAIL_WIDTH(sprite) + 326;
            ShiftSprite(sprite, 0, scrollX - sprite->current.position.h, 81 - sprite->current.position.v);
            sprite->moveDelay = 1;
            sprite->dx = trailPace + 1;
            ShowSprite(sprite);

            sprite = CreateSprite(&trailAnimator, 0, 0, trailFrames, 0, 22, 0);
            SetFrameRange(sprite, 1, 1, 1, ScrollTrailSky);
            scrollX = -TRAIL_WIDTH(sprite) + 326;
            sprite->moveDelay = 3 - displayGame->pace;
            sprite->dx = 1;
            ShiftSprite(sprite, 0, scrollX - sprite->current.position.h, 32 - sprite->current.position.v);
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
        repaint = event->detail.where.h;
        if (repaint) {
            redraw.kind = closeItem;
            TrailAnimation(item, &redraw);
            redraw.kind = openItem;
            TrailAnimation(item, &redraw);
        }
        bounds = (**qd.thePort->visRgn).rgnBBox;
        StepAnimator(&trailAnimator, &bounds, false, true);
        break;
    case closeItem:
        CloseAnimator(&trailAnimator);
        DisposeImages(trailImages);
        DisposPtr((Ptr)trailFrames);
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

    if (qd.thePort != FrontWindow() || raftPaused)
        return;
    {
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

/* Wrap the sky strip at its seam and stop it when the landmark reaches
   the arrival position. */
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

/* Estimate ticks per frame from the elapsed time, clipping unusually
   slow frames. The landmark slides toward the wagon as miles fall. */
void AdvanceLandmark(SpriteState *sprite)
{
    long distance, x, frames, interval;
    short y;

    ++trailFrameCount;
    if (!trailTicks) {
        interval = trailTicks = 5;
        lastTrailTick = TickCount();
    } else {
        distance = TickCount() - lastTrailTick;
        if (distance > 15)
            distance = 15;
        trailTicks += distance;
        interval = trailTicks / trailFrameCount;
        lastTrailTick = TickCount();
    }
    frames = (displayGame->ticksPerDay * 60) / interval;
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
