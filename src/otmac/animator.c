#include "game.h"

#pragma segment Animator

/* Preserve the list when changing depth or moving between displays.
   Only a new animator starts with no sprites. */
void InitAnimator(Animator *animator, const Rect *bounds, short purgeable,
                  short depth, GDHandle device)
{
    animator->hasColorQuickDraw = systemInfo.hasColorQD;
    animator->bounds = *bounds;
    animator->purgeable = purgeable;
    animator->first = 0;
    animator->last = 0;
    animator->signal = 0;
    OpenSurface(animator, depth, device);
}

void ResetSurface(Animator *animator, short depth, GDHandle device)
{
    CloseSurface(animator);
    OpenSurface(animator, depth, device);
}

/* The river sequence can advance without painting or repaint a
   paused frame. Save next before the callback and possible removal. */
void StepAnimator(Animator *animator, const Rect *area, Boolean advance, Boolean paint)
{
    SpriteState *next;
    Rect bounds;
    SpriteState *sprite;

    if (paint)
        LockSurface(animator);
    if (advance) {
        for (sprite = animator->first; sprite; sprite = sprite->next) {
            sprite->changed = 0;
            if (sprite->script)
                Scriptor(animator, sprite);
            else {
                sprite->previous = sprite->current;
                if (sprite->frameProc)
                    sprite->frameProc(sprite);
                /* Animation and travel run on separate clocks. A zero delay
                   stops just that part of the sprite's motion. */
                if (sprite->frameDelay && ++sprite->frameTicks >= sprite->frameDelay) {
                    SetSpriteFrame(sprite, sprite->currentFrame + 1);
                    sprite->frameTicks = 0;
                }
                if (sprite->moveDelay && ++sprite->moveTicks >= sprite->moveDelay) {
                    ShiftSprite(sprite, 0, sprite->dx, sprite->dy);
                    sprite->moveTicks = 0;
                }
            }
        }
    }
    if (paint) {
        if (area)
            DrawSprites(animator, animator->last, area, true);
        else {
            for (sprite = animator->first; sprite; sprite = sprite->next) {
                if (sprite->changed) {
                    if (sprite->previous.visible) {
                        if (sprite->current.visible) {
                            /* Cover both positions in one repaint. */
                            EncloseRects(&sprite->previous.destination,
                                         &sprite->current.destination, &bounds);
                            DrawSprites(animator, sprite, &bounds, true);
                        } else
                            DrawSprites(animator, sprite, &sprite->previous.destination, false);
                    } else if (sprite->current.visible)
                        DrawSprites(animator, sprite, &sprite->current.destination, true);
                }
            }
        }
    }
    if (advance) {
        for (sprite = animator->first; sprite; sprite = next) {
            next = sprite->next;
            if (sprite->afterDraw)
                sprite->afterDraw(sprite);
            if (sprite->remove)
                DisposeSprite(animator, sprite);
        }
    }
    if (paint)
        UnlockSurface(animator);
}

void CloseAnimator(Animator *animator)
{
    SpriteState *sprite;

    CloseSurface(animator);
    while ((sprite = animator->first) != 0)
        DisposeSprite(animator, sprite);
}

/* Monochrome ports have word-aligned rows. Color ports follow
   their device depth up to eight bits, even on direct-color screens. */
short OpenSurface(Animator *animator, short depth, GDHandle device)
{
    BitMap bitmap;
    GDHandle saved;
    PixMapPtr pixels;
    CTabHandle palette;
    short height, width;
    QDErr result;     /* The CD saves this status and returns the depth. */

    GetPort(&animator->savedPort);
    animator->color = false;
    animator->depth = 1;
    animator->device = 0;
    animator->savedDevice = 0;
    animator->world = 0;
    if (animator->hasColorQuickDraw && depth != 1) {
        if (device)
            animator->device = device;
        else
            animator->device = GetGDevice();
        pixels = *(**animator->device).gdPMap;
        animator->depth = pixels->pixelSize;
        if (animator->depth > 8)
            animator->depth = 8;
        animator->color = true;
        animator->savedDevice = GetGDevice();
    }
    width = animator->bounds.right - animator->bounds.left;
    height = animator->bounds.bottom - animator->bounds.top;
    if (animator->depth == 1) {
        bitmap.bounds = animator->bounds;
        bitmap.rowBytes = ((width + 15) / 16) * 2;
        bitmap.baseAddr = animator->port.portBits.baseAddr;
        animator->size = bitmap.rowBytes * height;
        OpenPort(&animator->port);
        SetPortBits(&bitmap);
        if (animator->size) {
            animator->pixels = NewHandle(animator->size);
            if (animator->purgeable)
                HPurge(animator->pixels);
        }
        animator->port.portRect = animator->bounds;
        RectRgn(animator->port.visRgn, &animator->port.portRect);
    } else {
        saved = GetGDevice();
        SetGDevice(animator->device);
        if (displayDepth > 8) {
            palette = GetCTable(1008);
            if (!palette)
                palette = GetCTable(1004);
        } else
            palette = (**(**animator->device).gdPMap).pmTable;
        if (palette) {
            HLock((Handle)palette);
            result = NewGWorld(&animator->world, animator->depth, &animator->bounds,
                               palette, 0, keepLocal);
            HUnlock((Handle)palette);
            if (displayDepth > 8)
                DisposeCTable(palette);
        } else
            result = NewGWorld(&animator->world, animator->depth, &animator->bounds,
                               0, 0, keepLocal);
        SetGDevice(saved);
        animator->size = 0;
        animator->pixels = 0;
    }
    SetPort(animator->savedPort);
    return animator->depth;
}

void CloseSurface(Animator *animator)
{
    if (animator->color)
        DisposeGWorld(animator->world);
    else {
        ClosePort(&animator->port);
        DisposeHandle(animator->pixels);
    }
}

/* A purgeable monochrome handle can lose its storage between
   frames. Restore storage if needed and refresh the port's base address. */
void LockSurface(Animator *animator)
{
    if (!animator->color) {
        if (animator->purgeable) {
            HNoPurge(animator->pixels);
            if (!StripAddress(*animator->pixels)) {
                ResrvMem(animator->size);
                ReallocHandle(animator->pixels, animator->size);
            }
        }
        HLock(animator->pixels);
        animator->port.portBits.baseAddr = *animator->pixels;
    }
}

/* The monochrome port has a separate pixel handle. */
void UnlockSurface(Animator *animator)
{
    if (!animator->color) {
        HUnlock(animator->pixels);
        if (animator->purgeable)
            HPurge(animator->pixels);
    }
}

SpriteState *NewSprite(void)
{
    SpriteState *sprite;

    sprite = (SpriteState *)NewPtrClear(sizeof(SpriteState));
    if (sprite)
        sprite->lastFrame = 1;
    return sprite;
}

/* A null argument requests a new sprite. A supplied sprite must
   already be detached from the list. */
SpriteState *AppendSprite(Animator *animator, SpriteState *sprite)
{
    SpriteState *last;

    if (!sprite)
        sprite = NewSprite();
    if (sprite) {
        last = animator->last;
        animator->last = sprite;
        if (last) {
            sprite->previousSprite = last;
            last->next = sprite;
        } else
            animator->first = sprite;
    }
    return sprite;
}

/* Position zero inserts before the first sprite. An index beyond
   the list appends the sprite instead. */
SpriteState *InsertSprite(Animator *animator, SpriteState *sprite, short index)
{
    SpriteState *next;

    next = animator->first;
    while (index-- && next)
        next = next->next;
    if (!next)
        return AppendSprite(animator, sprite);
    if (!sprite)
        sprite = NewSprite();
    if (sprite) {
        sprite->previousSprite = next->previousSprite;
        sprite->next = next;
        next->previousSprite = sprite;
        if (next == animator->first)
            animator->first = sprite;
        else
            sprite->previousSprite->next = sprite;
    }
    return sprite;
}

/* Detach the sprite from the drawing order. Removing the only sprite
   clears both ends of the list. */
void UnlinkSprite(Animator *animator, SpriteState *sprite)
{
    if (sprite) {
        if (sprite == animator->first)
            animator->first = sprite->next;
        if (sprite == animator->last)
            animator->last = sprite->previousSprite;

        if (sprite->previousSprite)
            sprite->previousSprite->next = sprite->next;
        if (sprite->next)
            sprite->next->previousSprite = sprite->previousSprite;
        sprite->next = sprite->previousSprite = 0;
    }
}

/* The sprite owns its script. Frame arrays are managed separately. */
void DisposeSprite(Animator *animator, SpriteState *sprite)
{
    if (sprite) {
        UnlinkSprite(animator, sprite);
        if (sprite->script)
            DisposePtr(sprite->script);
        DisposePtr((Ptr)sprite);
    }
}

/* A Scpt resource starts with a short count. Each script's long
   length includes the length field itself. Copy only the payload so
   the resource can be unlocked while the sprite is active. */
SpriteState *CreateSprite(Animator *animator, short scriptID, short index,
                          SpriteFrame *images, SpriteFrame *masks, short count,
                          short transferMode)
{
    SpriteState *sprite;
    Handle resource;
    Ptr script;
    long size;

    sprite = AppendSprite(animator, 0);
    if (sprite) {
        if (images)
            sprite->current.image = *images;
        if (masks)
            sprite->current.mask = *masks;
        SetSpriteBounds(sprite);
        sprite->current.transferMode = transferMode;
        sprite->lastFrame = count - 1;
        sprite->images = images;
        sprite->masks = masks;

        if (scriptID) {
            resource = GetResource('Scpt', scriptID);
            if (resource) {
                MoveHHi(resource);
                HLock(resource);
                script = *resource + sizeof(short);
                while (index--)
                    script += *(long *)script;
                size = *(long *)script - sizeof(long);
                script += sizeof(long);
                sprite->script = NewPtr(size);
                BlockMove(script, sprite->script, size);
                HUnlock(resource);
            }
        }
    }
    return sprite;
}

void SetFrameRange(SpriteState *sprite, short first, short current, short last,
                   void (*frameProc)(SpriteState *))
{
    sprite->frameProc = frameProc;
    sprite->firstFrame = first;
    sprite->lastFrame = last;
    SetSpriteFrame(sprite, current);
}

/* A negative format takes its bounds from the pixel map. Translate those
   bounds by the sprite position to find the destination on screen. */
void SetSpriteBounds(SpriteState *sprite)
{
    if (sprite && sprite->current.image.pixels.data) {
        if (sprite->current.image.format < 0)
            sprite->current.source = (**sprite->current.image.pixels.map).bounds;
        else
            sprite->current.source = sprite->current.image.bounds;

        sprite->current.destination = sprite->current.source;
        sprite->current.destination.left += sprite->current.position.h;
        sprite->current.destination.right += sprite->current.position.h;
        sprite->current.destination.top += sprite->current.position.v;
        sprite->current.destination.bottom += sprite->current.position.v;
    }
}

/* Release a pixel map's separately allocated buffer before disposing of
   its QuickDraw handle. The CD tests the storage again in both branches. */
void ReleaseFrames(SpriteFrame *frames, short count)
{
    PixMapHandle pixels;

    while (count--) {
        if (frames->pixels.data) {
            if (frames->format < 0) {
                pixels = frames->pixels.map;
                if (pixels) {
                    if ((**pixels).baseAddr)
                        DisposePtr((**pixels).baseAddr);
                    DisposePixMap(pixels);
                }
            } else if (frames->pixels.data)
                DisposePtr(frames->pixels.data);
        }
        frames++;
    }
}

/* QuickDraw color search callback. Only pure white maps to index zero. */
pascal Boolean MonochromeIndex(RGBColor *color, long *index)
{
    if (color->red == 65535 && color->green == 65535 && color->blue == 65535)
        *index = 0;
    else
        *index = 1;
    return true;
}

/* CalcCMask uses the white seed and the color search callback.
   A monochrome mask has the same row stride as its source bitmap. */
void MakeMask(SpriteFrame *frame, SpriteFrame *mask)
{
    RGBColor white;
    PixMapHandle map;
    Rect bounds;
    short height;

    if (frame->pixels.data) {
        if (frame->format < 0) {
            map = frame->pixels.map;
            mask->bounds = (**map).bounds;
            height = mask->bounds.bottom - mask->bounds.top;
            mask->format = ((mask->bounds.right - mask->bounds.left + 15) / 16) * 2;
            mask->pixels.data = NewPtrClear(height * mask->format);
            if (mask->pixels.data) {
                bounds = mask->bounds;
                bounds.right = (bounds.right + 15) & ~15;
                white.green = white.blue = white.red = 65535;
                HLock((Handle)map);
                CalcCMask((BitMap *)*map, (BitMap *)mask, &bounds, &bounds,
                          &white, MonochromeIndex, 0);
                HUnlock((Handle)map);
            }
        } else {
            height = frame->bounds.bottom - frame->bounds.top;
            mask->pixels.data = NewPtrClear(height * frame->format);
            if (mask->pixels.data) {
                mask->format = frame->format;
                mask->bounds = frame->bounds;
                CalcMask(frame->pixels.data, mask->pixels.data, frame->format,
                         mask->format, height, frame->format / 2);
            }
        }
    }
}

/* Shift in unsigned arithmetic to convert signed values to 16.16.
   A positive duration spreads the displacement across script ticks.
   A zero duration moves both the sprite and its rectangle immediately. */
void ShiftSprite(SpriteState *sprite, short ticks, short dx, short dy)
{
    if (ticks) {
        sprite->x = (Fixed)((unsigned long)sprite->current.position.h << 16);
        sprite->y = (Fixed)((unsigned long)sprite->current.position.v << 16);
        sprite->speedX = ((Fixed)((unsigned long)dx << 16)) / ticks;
        sprite->speedY = ((Fixed)((unsigned long)dy << 16)) / ticks;
    } else {
        sprite->current.position.h += dx;
        sprite->current.destination.left += dx;
        sprite->current.destination.right += dx;
        sprite->current.position.v += dy;
        sprite->current.destination.top += dy;
        sprite->current.destination.bottom += dy;
        if (sprite->current.position.h != sprite->previous.position.h ||
            sprite->current.position.v != sprite->previous.position.v)
            sprite->changed = 1;
    }
}

/* Accumulate velocity in 16.16 fixed point and round to the nearest pixel.
   Set the change flag if the position differs from the previous one. */
void MoveSprite(SpriteState *sprite)
{
    short delta;

    sprite->x += sprite->speedX;
    delta = ((sprite->x + 0x8000) >> 16) - sprite->current.position.h;
    sprite->current.position.h += delta;
    sprite->current.destination.left += delta;
    sprite->current.destination.right += delta;

    sprite->y += sprite->speedY;
    delta = ((sprite->y + 0x8000) >> 16) - sprite->current.position.v;
    sprite->current.position.v += delta;
    sprite->current.destination.top += delta;
    sprite->current.destination.bottom += delta;

    if (sprite->current.position.h != sprite->previous.position.h ||
        sprite->current.position.v != sprite->previous.position.v)
        sprite->changed = 1;
}

/* The frame range is inclusive. Wrap by one cycle in either direction. */
void SetSpriteFrame(SpriteState *sprite, short frame)
{
    if (frame < sprite->firstFrame)
        frame += sprite->lastFrame - sprite->firstFrame + 1;
    else if (frame > sprite->lastFrame)
        frame -= sprite->lastFrame - sprite->firstFrame + 1;

    if (frame != sprite->currentFrame) {
        sprite->currentFrame = frame;
        if (sprite->images)
            sprite->current.image = sprite->images[frame];
        if (sprite->masks)
            sprite->current.mask = sprite->masks[frame];

        if (sprite->current.image.format < 0)
            sprite->current.source = (**sprite->current.image.pixels.map).bounds;
        else
            sprite->current.source = sprite->current.image.bounds;

        sprite->current.destination.left = sprite->current.source.left + sprite->current.position.h;
        sprite->current.destination.right = sprite->current.source.right + sprite->current.position.h;
        sprite->current.destination.top = sprite->current.source.top + sprite->current.position.v;
        sprite->current.destination.bottom = sprite->current.source.bottom + sprite->current.position.v;
        sprite->changed = 1;
    }
}

void ShowSprite(SpriteState *sprite)
{
    sprite->current.visible = 1;
    sprite->changed = 1;
}

void HideSprite(SpriteState *sprite)
{
    sprite->current.visible = 0;
    sprite->changed = 1;
}

/* Execute immediate commands together. A delay or move consumes
   one animation tick per call. The final tick advances the script
   pointer but leaves the next command for the following call. */
void Scriptor(Animator *animator, SpriteState *sprite)
{
    ScriptCommand *command;
    Boolean proceed, first;

    proceed = true;
    first = true;
    sprite->previous = sprite->current;
    if (sprite->elapsed != sprite->duration) {
        ++sprite->elapsed;
        first = false;
    }
    while (proceed) {
        command = (ScriptCommand *)(sprite->script + sprite->offset);
        if (!command)
            ReportError(-5000, scriptError);
        proceed = true;
        switch (command->opcode) {
        case 0:
            break;
        case 1:
            if (first) {
                sprite->elapsed = 1;
                sprite->duration = command->value;
                if (!sprite->duration) {
                    sprite->elapsed = 0;
                    break;
                }
            }
            proceed = false;
            break;
        case 2:     /* relative movement */
        case 3:     /* absolute destination */
            proceed = false;
            if (first) {
                ScriptMove *move = (ScriptMove *)command;
                if (move->ticks) {
                    sprite->duration = move->ticks;
                    sprite->elapsed = 1;
                } else {
                    sprite->elapsed = sprite->duration = 0;
                    proceed = true;
                }
                if (move->opcode == 2)
                    ShiftSprite(sprite, move->ticks, move->x, move->y);
                else
                    ShiftSprite(sprite, move->ticks, move->x - sprite->current.position.h,
                                move->y - sprite->current.position.v);
                if (move->ticks)
                    MoveSprite(sprite);
            } else
                MoveSprite(sprite);
            break;
        case 4:
            SetSpriteFrame(sprite, command->value);
            break;
        case 5:
            SetSpriteFrame(sprite, sprite->currentFrame + 1);
            break;
        case 6:
            SetSpriteFrame(sprite, sprite->currentFrame - 1);
            break;
        case 7: {
            ScriptLoop *loop = (ScriptLoop *)command;
            /* The normal advance below adds the command length. */
            if (sprite->repetitions == 0) {
                sprite->repetitions = loop->count;
                sprite->offset = loop->target - loop->size;
            } else if (--sprite->repetitions)
                sprite->offset = loop->target - loop->size;
            break;
        }
        case 8:
            sprite->current.visible = 0;
            sprite->changed = 1;
            break;
        case 9:
            sprite->current.visible = 1;
            sprite->changed = 1;
            break;
        case 10:
            animator->signal = command->value;
            break;
        case 11:
            /* Wait for another sprite to set the shared signal. */
            if (first)
                sprite->duration = sprite->elapsed = 1;
            if (animator->signal != command->value) {
                sprite->elapsed = 0;
                proceed = false;
            }
            break;
        case 12:
            sprite->current.transferMode = command->value;
            sprite->changed = 1;
            break;
        case 13:
            if (animator->signalProc)
                animator->signalProc(command->value);
            break;
        case 254:
            /* The callback may redirect the script to another command. */
            if (sprite->commandProc) {
                proceed = sprite->commandProc(command->value, sprite, first);
                command = (ScriptCommand *)(sprite->script + sprite->offset);
            }
            break;
        case 255:
            sprite->remove = 1;
            proceed = false;
            break;
        default:
            ReportError(-5000, commandError);
            break;
        }
        if (proceed) {
            sprite->offset += command->size;
            first = true;
        }
    }
    if (sprite->elapsed == sprite->duration)
        sprite->offset += command->size;
}

/* Older systems expose the pixel map through the color port. */
PixMapHandle SurfaceMap(GWorldPtr world)
{
    if (systemInfo.systemVersion >= 0x700)
        return GetGWorldPixMap(world);
    return world->portPixMap;
}

/* All three passes use the same transfer rules for the chosen pose.
   A mode of -1 requests a mask, applied in two passes on monochrome. */
#define DRAW_POSE(pose) \
    if (pose.visible && RectsTouch(&clip, &pose.destination)) { \
        if (pose.transferMode == -1) { \
            if (animator->color) { \
                if (pose.image.format < 0) { \
                    map = pose.image.pixels.map; \
                    HLock((Handle)map); \
                    MaskPixels(*map, (BitMap *)&pose.mask, *target, &pose.source, \
                               &pose.mask.bounds, &pose.destination, &clip); \
                    HUnlock((Handle)map); \
                } else \
                    CopyMask((BitMap *)&pose.image, (BitMap *)&pose.mask, \
                             (BitMap *)*target, &pose.source, &pose.mask.bounds, \
                             &pose.destination); \
                if (systemInfo.systemVersion >= 0x700) \
                    while (!QDDone((GrafPtr)animator->world)) \
                        ; \
            } else { \
                TransferBits((BitMap *)&pose.mask, &animator->port.portBits, \
                             &pose.mask.bounds, &pose.destination, srcBic, 0); \
                TransferBits((BitMap *)&pose.image, &animator->port.portBits, \
                             &pose.source, &pose.destination, srcXor, 0); \
            } \
        } else { \
            if (animator->color) { \
                if (pose.image.format < 0) { \
                    map = pose.image.pixels.map; \
                    HLock((Handle)map); \
                    CopyPixels(*map, *target, &pose.source, &pose.destination, \
                               pose.transferMode, 0, &clip); \
                    HUnlock((Handle)map); \
                } else \
                    TransferBits((BitMap *)&pose.image, (BitMap *)*target, \
                                 &pose.source, &pose.destination, pose.transferMode, 0); \
            } else \
                TransferBits((BitMap *)&pose.image, &animator->port.portBits, \
                             &pose.source, &pose.destination, pose.transferMode, 0); \
        } \
    }

/* Repaint just the changed rectangle. Walking from the tail, draw
   previous poses up to the changed sprite and current poses after it. */
void DrawSprites(Animator *animator, SpriteState *changed, const Rect *area,
                 Boolean drawCurrent)
{
    Rect clip;
    RGBColor background, foreground;
    PixMapHandle map, target;
    SpriteState *sprite;

    if (!changed)
        return;
    if (animator->color) {
        GetGWorld(&savedWorld, &savedScreen);
        if (!LockPixels(SurfaceMap(animator->world)))
            return;
        SetGWorld(animator->world, 0);
        target = SurfaceMap(animator->world);
    } else
        SetPort(&animator->port);

    /* Restrict both background repair and the final copy to the
       part of the damaged area inside the animation surface. */
    clip = *area;
    if (clip.left < animator->bounds.left)
        clip.left = animator->bounds.left;
    if (clip.right > animator->bounds.right)
        clip.right = animator->bounds.right;
    if (clip.top < animator->bounds.top)
        clip.top = animator->bounds.top;
    if (clip.bottom > animator->bounds.bottom)
        clip.bottom = animator->bounds.bottom;
    if (animator->color)
        (**animator->world->clipRgn).rgnBBox = clip;
    else
        (**animator->port.clipRgn).rgnBBox = clip;
    if (animator->background)
        animator->background(&clip);
    else
        ClearBackground(&clip);

    /* Working back from the tail, switch from previous poses to
       current poses at the changed sprite. Skip that sprite when
       repairing the area it just vacated. */
    for (sprite = animator->last; sprite != changed; sprite = sprite->previousSprite) {
        DRAW_POSE(sprite->previous)
    }
    if (drawCurrent) {
        DRAW_POSE(sprite->current)
    }
    for (sprite = sprite->previousSprite; sprite; sprite = sprite->previousSprite) {
        DRAW_POSE(sprite->current)
    }

    if (animator->color)
        SetGWorld(savedWorld, savedScreen);
    else
        SetPort(animator->savedPort);
    if (animator->hasColorQuickDraw) {
        GetBackColor(&background);
        GetForeColor(&foreground);
        if (!preferColor)
            RGBBackColor(&surfaceColor);
        else
            BackColor(whiteColor);
        ForeColor(blackColor);
    }
    /* Copy the repaired rectangle from the offscreen surface while
       the color pixels are still locked. */
    if (animator->color) {
        CopyBits((BitMap *)*target, &animator->savedPort->portBits, &clip, &clip, srcCopy, 0);
        UnlockPixels(target);
    } else
        CopyBits(&animator->port.portBits, &animator->savedPort->portBits, &clip, &clip, srcCopy, 0);
    if (systemInfo.systemVersion >= 0x700)
        while (!QDDone(animator->savedPort))
            ;
    if (animator->hasColorQuickDraw) {
        RGBBackColor(&background);
        RGBForeColor(&foreground);
    }
}

#undef DRAW_POSE

/* One redraw must cover both positions so the old sprite disappears even
   when the two rectangles do not overlap. */
void EncloseRects(const Rect *a, const Rect *b, Rect *result)
{
    *result = *a;
    if (b->top < result->top)
        result->top = b->top;
    if (b->left < result->left)
        result->left = b->left;
    if (b->bottom > result->bottom)
        result->bottom = b->bottom;
    if (b->right > result->right)
        result->right = b->right;
}

/* The animator counts contact at a shared edge or corner. */
Boolean RectsTouch(const Rect *a, const Rect *b)
{
    if (a->left <= b->right && b->left <= a->right &&
        a->top <= b->bottom && b->top <= a->bottom)
        return true;
    return false;
}

/* The indexed-color path handles widths up to 460 pixels.
   Other depths and wider rectangles use the general transfer path. */
void MaskPixels(PixMapPtr source, BitMap *mask, PixMapPtr target, Rect *from,
                Rect *maskRect, Rect *to, Rect *clip)
{
    Rect area;
    Ptr dest, pixels;
    short height, dx;
    short dy, srcStride, dstStride, width;

    if (source->pixelSize != 8) {
        CopyMask((BitMap *)source, mask, (BitMap *)target, from, maskRect, to);
        return;
    }
    SectRect(&target->bounds, to, &area);
    SectRect(&area, clip, &area);
    srcStride = source->rowBytes & 0x7fff;
    dstStride = target->rowBytes & 0x7fff;
    width = area.right - area.left;
    height = area.bottom - area.top;
    if (width > 460) {
        CopyMask((BitMap *)source, mask, (BitMap *)target, from, maskRect, to);
        return;
    }
    dx = area.left - to->left;
    dy = area.top - to->top;
    dest = target->baseAddr + (area.top - target->bounds.top) * dstStride
           + (area.left - target->bounds.left);
    pixels = source->baseAddr + dy * srcStride + dx;
    MaskRows(pixels, dest, srcStride, dstStride, width, height);
}

/* A nonzero source origin also selects the general copy routine. */
void CopyPixels(PixMapPtr source, PixMapPtr target, Rect *from, Rect *to,
                short mode, RgnHandle mask, Rect *clip)
{
    Rect area;
    Ptr dest, pixels;
    short height, dx, dy;
    short srcStride, dstStride, width;

    if (source->pixelSize != 8) {
        TransferBits((BitMap *)source, (BitMap *)target, from, to, mode, mask);
        return;
    }
    SectRect(&target->bounds, to, &area);
    SectRect(&area, clip, &area);
    width = area.right - area.left;
    if (width > 460) {
        TransferBits((BitMap *)source, (BitMap *)target, from, to, mode, mask);
        return;
    }
    srcStride = source->rowBytes & 0x7fff;
    dstStride = target->rowBytes & 0x7fff;
    height = area.bottom - area.top;
    dx = area.left - to->left;
    dy = area.top - to->top;
    dest = target->baseAddr + (area.top - target->bounds.top) * dstStride
           + (area.left - target->bounds.left);
    pixels = source->baseAddr + dy * srcStride + dx;
    if (from->top || from->left) {
        TransferBits((BitMap *)source, (BitMap *)target, from, to, mode, mask);
        return;
    }
    CopyRows(pixels, dest, srcStride, dstStride, width, height);
}
