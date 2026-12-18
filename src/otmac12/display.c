/* Drawing, editing, dispatching events and advancing sprites on the Macintosh. */
#include <Dialogs.h>
#include <Menus.h>
#include <Memory.h>
#include <Resources.h>
#include <ToolUtils.h>
#include <Events.h>
#include <TextEdit.h>
#include <Files.h>
#include <Fonts.h>
#include <Errors.h>
#include <OSUtils.h>
#include <Lists.h>
#include <Palettes.h>
#include <OSEvents.h>
#include <Scrap.h>
#include <QDOffscreen.h>
#include "items.h"
#include "images.h"

typedef struct {
    Boolean hasColorQuickDraw;
    Boolean color;
    Rect bounds;
    GWorldPtr world;
    GrafPort port;
    GDHandle device;
    short depth;
    short purgeable;
    Handle pixels;
    long size;
    GrafPtr savedPort;
    GDHandle savedDevice;
    short signal;
    SpriteState *first;
    SpriteState *last;
    void (*background)(Rect *);
    void (*signalProc)(short);
} Animator;

typedef struct {
    unsigned char size, opcode;
    short value;
} ScriptCommand;

typedef struct {
    unsigned char size, opcode;
    unsigned short ticks;
    short x, y;
} ScriptMove;

typedef struct {
    unsigned char size, opcode;
    unsigned short count;
    short unknown;     /* The loop handler reads count and target around this word. */
    unsigned short target;
} ScriptLoop;

enum { maxActions = 24, maxTimers = 16 };

typedef struct {
    unsigned long elapsed, interval;
    ItemHandle item;
} ItemTimer;

/* A compressed Imag record includes its own length and either
   a BitMap or a PixMap header. Colors may refer to a previous table. */
typedef struct {
    long size;
    PixMap map;
} ImageRecord;

/* Scpt opcodes. The loop count and target follow the command header.
   A custom instruction hands control back to the caller. */
enum {
    scriptSkip, scriptWait, scriptMoveBy, scriptMoveTo, scriptFrame,
    scriptNext, scriptPrevious, scriptRepeat, scriptHide, scriptShow,
    scriptSignal, scriptWaitSignal, scriptTransfer, scriptNotify,
    scriptCustom = 254, scriptEnd
};

enum { maskedTransfer = -1, scriptFailure = -5000 };
enum { imageBufferSize = 11000, fourBitPalette = 1004, eightBitPalette = 1008 };
enum { rowByteMask = 0x3fff, colorMapFlag = 0x8000, packedMap = 0xc000 };
enum { displayWarnings = 2049, missingExtensions = 1 };
enum { paletteExtensionTrap = 0xab03, unimplementedTrap = 0xa89f };

/* TextEdit and ParamText globals in low memory (SysEqu.h and ToolEqu.a). */
#define ScrapLength() ((long) *(unsigned short *)0x0ab0)
#define ScrapText() (*(Handle *)0x0ab4)
#define DialogParameters ((Handle *)0x0aa0)

SysEnvRec systemInfo;
Boolean hasColorFile, preferColor, displayHasColorQD;
Boolean colorDisplay, hasPaletteExtensions, raftPaused;
short displayDepth = 1;
GDHandle displayDevice;
GrafPtr trailPort;
RGBColor displayColor = {0xff00, 0xf66d, 0x8997};
CGrafPtr savedWorld;
GDHandle savedScreen;
RGBColor surfaceColor = {0xff00, 0xf66d, 0x8997};
RGBColor panelOrange = {0xf500, 0x9600, 0x1a00};

ItemHandle displayRoot;
ItemAction actionQueue[maxActions];
short actionCount;
ItemTimer timers[maxTimers];
short timerCount;
unsigned long lastTick;
ItemStyle welcomeStyle = {6322, bold, srcOr, 14, 0};

/* A modal panel temporarily takes over the keyboard and TextEdit. */
ItemHandle activeDialog, savedDialog;
short activeButton, activeDigits, activeRestrictEntry, activeFields, activeCancel, activeAccept;
short savedButton, savedDigits, savedRestrictEntry, savedFields, savedCancel, savedAccept;
short limitEditWidth, editWidth;
ItemHandle editingItem;
TEHandle activeEdit;
short trackedPart;
ItemHandle trackedItem;

/* The game and UnPack share the two image work buffers. */
ImageListHandle frameImages;
Handle imageBuffer, secondBuffer;
ImageRecord *paletteSource;
Boolean reflectImage;
unsigned char reverseBits[256];

unsigned char emptyParam0[], emptyParam1[], emptyParam2[], emptyParam3[];
unsigned char imageError[];
unsigned char convertError[14] = "\pPMap256To16";
unsigned char scriptError[10] = "\pScriptor";
unsigned char commandError[10] = "\pScriptor";

/* PanelItem splits the style into a stacking level and a rectangle
   index. For example, 0x010d uses level 1 and rectangle 13, the
   whole interior. QuickDraw stores top, left, bottom, right. */
Rect displayPanels[14] = {
    {   0,   0,   0,   0 },
    {   9,   9, 313,  61 },
    {   9,  64,  86, 326 },
    {  89,  64, 208, 326 },
    {   9,  64, 164, 326 },
    { 167,  64, 208, 326 },
    { 211,  64, 313, 326 },
    {   9, 329, 260, 448 },
    { 263, 329, 313, 448 },
    {   9, 451, 313, 503 },
    {   9,  64, 208, 326 },
    { 165,  64, 313, 326 },
    {   9,  64, 313, 326 },
    {   9,   9, 313, 503 }
};

/* Display converts pairs of indexed pixels to a packed four-bit image.
 * The first lookup supplies the high nibble, the second the low nibble. */
unsigned char paletteToNibble[256] = {
    DISK_PALETTE(paletteToNibble)
};

/* Other application segments. */
void ReportError(short code, const unsigned char *routine);
void CautionMessage(Str255 text);
void SaveGameColors(void);
unsigned long CustomControl(ItemHandle item, ItemEvent *event);
pascal void ClearBackground(Rect *clip);
pascal void TransferBits(BitMap *source, BitMap *target, Rect *from, Rect *to,
                         short mode, RgnHandle mask);
Ptr UnpackImage(Ptr source, Ptr pixels);

/* Local routines called before their definitions. */
Boolean RectsTouch(const Rect *a, const Rect *b);
short OpenSurface(Animator *animator, short depth, GDHandle device);
void CloseSurface(Animator *animator);
void LockSurface(Animator *animator);
void UnlockSurface(Animator *animator);
void DisposeSprite(Animator *animator, SpriteState *sprite);
void SetSpriteBounds(SpriteState *sprite);
void ShiftSprite(SpriteState *sprite, short ticks, short dx, short dy);
void SetSpriteFrame(SpriteState *sprite, short frame);
void Scriptor(Animator *animator, SpriteState *sprite);
void DrawSprites(Animator *animator, SpriteState *changed, const Rect *area,
                 Boolean drawCurrent);
void EncloseRects(const Rect *a, const Rect *b, Rect *result);
void SetGamePalette(WindowPtr window, Boolean replace);
void ChooseDisplay(Rect *area, GDHandle *device, short *depth);
void SetItemPort(ItemHandle item, GrafPtr *saved);
void ProcessActions(void);
void ClearActions(void);
void ResetTimers(void);
void CheckTimers(void);
void ResetTick(void);
long PreviousField(ItemHandle item);
long NextField(ItemHandle item);
void SelectField(ItemHandle item, short start, short end);
Boolean UpdateEditText(ItemHandle item);
ItemHandle NewItem(void);
void DisposeItem(ItemHandle item);
void ClearDialogKeys(void);
void SaveDialogKeys(void);
void PressButton(ItemHandle dialog, unsigned short index);
void UpdateChildren(ItemHandle item, ItemEvent *event, const Rect *area);
Boolean RectsOverlap(const Rect *a, const Rect *b);
unsigned long WindowItem(ItemHandle item, ItemEvent *event);
unsigned long PanelItem(ItemHandle item, ItemEvent *event);
pascal void ControlAction(ControlHandle control, short part);
long ReadDialog(ItemHandle parent, short id);
void ReplaceParameters(Handle text);
ItemHandle FindItem(ItemHandle item, short index);
void SuspendIndexedItem(ItemHandle item, short index);
void ResumeIndexedItem(ItemHandle item, short index);
Boolean PictureClick(ItemHandle item, short index);
ImageListHandle OpenImages(short monoID, short colorID, short first, short count, short depth);
void DrawImageAt(ImageListHandle list, short index, short left, short top, short mode);
void SetImageDepth(ImageListHandle list, short requested);
void DisposeImages(ImageListHandle list);
void PrepareImages(ImageListHandle list);
void ReleaseImageMaps(ImageListHandle list);
void PrepareImage(ImageListHandle list, short index);
void ReleaseImageMap(ImageListHandle list, short index);
void LockImages(ImageListHandle list, short start, short count, Boolean high);
void UnlockImages(ImageListHandle list, short start, short count);
void KeepImages(ImageListHandle list, short start, short count);
void PurgeImages(ImageListHandle list, short start, short count);
void ImagToBitMap(short resource, short index, SpriteFrame *frame, short depth, Boolean useHandle);
ImageRecord *FindImageRecord(Handle resource, short index);
void ReadBitMap(ImageRecord **record, SpriteFrame *frame, short depth, Boolean useHandle);
PixMapHandle ReadPixMap(ImageRecord **record, short depth, Boolean useHandle);
void UnpackColumn(signed char **input, char *dest, short length, short stride);
void PMap256To16(PixMapHandle map, Handle pixels, short palette);
short ReducePixels(unsigned char *source, short height, short stride);

#pragma segment Display

/* Sprite animation */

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
    QDErr result;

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
        /* The offscreen image uses indices even on a direct-color
           monitor. Only that path owns a temporary color table. */
        if (displayDepth > 8) {
            palette = GetCTable(eightBitPalette);
            if (!palette)
                palette = GetCTable(fourBitPalette);
        } else
            palette = (**(**animator->device).gdPMap).pmTable;
        if (palette) {
            HLock((Handle)palette);
            result = NewGWorld(&animator->world, animator->depth, &animator->bounds,
                               palette, 0, keepLocal);
            HUnlock((Handle)palette);
            if (displayDepth > 8)
                DisposCTable(palette);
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

/* A color GWorld owns its storage. The monochrome port uses a separate handle. */
void CloseSurface(Animator *animator)
{
    if (animator->color)
        DisposeGWorld(animator->world);
    else {
        ClosePort(&animator->port);
        DisposHandle(animator->pixels);
    }
}

/* A purgeable handle can survive after its pixels have been released.
   Reallocate it before putting the address into the QuickDraw port. */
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

/* Detach the sprite without freeing it. Removing the only sprite
   must clear both ends of the animator's list. */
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
            DisposPtr(sprite->script);
        DisposPtr((Ptr)sprite);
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

/* A negative format selects the color PixMap's bounds. Translate
   the source rectangle by the sprite position to place it on screen. */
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
   its QuickDraw handle. The game tests the storage again in both branches. */
void ReleaseFrames(SpriteFrame *frames, short count)
{
    PixMapHandle pixels;

    while (count--) {
        if (frames->pixels.data) {
            if (frames->format < 0) {
                pixels = frames->pixels.map;
                if (pixels) {
                    if ((**pixels).baseAddr)
                        DisposPtr((**pixels).baseAddr);
                    DisposPixMap(pixels);
                }
            } else if (frames->pixels.data)
                DisposPtr(frames->pixels.data);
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
            ReportError(scriptFailure, scriptError);
        proceed = true;
        switch (command->opcode) {
        case scriptSkip:
            break;
        case scriptWait:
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
        case scriptMoveBy:     /* relative movement */
        case scriptMoveTo:     /* absolute destination */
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
                if (move->opcode == scriptMoveBy)
                    ShiftSprite(sprite, move->ticks, move->x, move->y);
                else
                    ShiftSprite(sprite, move->ticks, move->x - sprite->current.position.h,
                                move->y - sprite->current.position.v);
                if (move->ticks)
                    MoveSprite(sprite);
            } else
                MoveSprite(sprite);
            break;
        case scriptFrame:
            SetSpriteFrame(sprite, command->value);
            break;
        case scriptNext:
            SetSpriteFrame(sprite, sprite->currentFrame + 1);
            break;
        case scriptPrevious:
            SetSpriteFrame(sprite, sprite->currentFrame - 1);
            break;
        case scriptRepeat: {
            ScriptLoop *loop = (ScriptLoop *)command;
            /* The normal advance below adds the command length. */
            if (sprite->repetitions == 0) {
                sprite->repetitions = loop->count;
                sprite->offset = loop->target - loop->size;
            } else if (--sprite->repetitions)
                sprite->offset = loop->target - loop->size;
            break;
        }
        case scriptHide:
            sprite->current.visible = 0;
            sprite->changed = 1;
            break;
        case scriptShow:
            sprite->current.visible = 1;
            sprite->changed = 1;
            break;
        case scriptSignal:
            animator->signal = command->value;
            break;
        case scriptWaitSignal:
            /* Wait for another sprite to set the shared signal. */
            if (first)
                sprite->duration = sprite->elapsed = 1;
            if (animator->signal != command->value) {
                sprite->elapsed = 0;
                proceed = false;
            }
            break;
        case scriptTransfer:
            sprite->current.transferMode = command->value;
            sprite->changed = 1;
            break;
        case scriptNotify:
            if (animator->signalProc)
                animator->signalProc(command->value);
            break;
        case scriptCustom:
            /* The callback may redirect the script to another command. */
            if (sprite->commandProc) {
                proceed = sprite->commandProc(command->value, sprite, first);
                command = (ScriptCommand *)(sprite->script + sprite->offset);
            }
            break;
        case scriptEnd:
            sprite->remove = 1;
            proceed = false;
            break;
        default:
            ReportError(scriptFailure, commandError);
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

/* System 7 (0x0700) supplies GetGWorldPixMap. On older systems
   the game reads the same handle from the color port itself. */
PixMapHandle SurfaceMap(GWorldPtr world)
{
    if (systemInfo.systemVersion >= 0x700)
        return GetGWorldPixMap(world);
    return world->portPixMap;
}

/* The three passes below share this drawing operation. Masked color
   images use QuickDraw. On a monochrome screen, clear the silhouette
   with the mask before drawing the sprite with XOR. */
#define DRAW_POSE(pose) \
    if (pose.visible && RectsTouch(&clip, &pose.destination)) { \
        if (pose.transferMode == maskedTransfer) { \
            if (animator->color) { \
                if (pose.image.format < 0) { \
                    map = pose.image.pixels.map; \
                    HLock((Handle)map); \
                    CopyMask((BitMap *)*map, (BitMap *)&pose.mask, \
                             (BitMap *)*target, &pose.source, &pose.mask.bounds, \
                             &pose.destination); \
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
                    TransferBits((BitMap *)*map, (BitMap *)*target, \
                                 &pose.source, &pose.destination, pose.transferMode, 0); \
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
        if (LockPixels(SurfaceMap(animator->world))) {
            SetGWorld(animator->world, 0);
            target = SurfaceMap(animator->world);
        } else
            return;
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
        CopyBits((BitMap *)*target, &qd.thePort->portBits, &clip, &clip, srcCopy, 0);
        UnlockPixels(target);
    } else
        CopyBits(&animator->port.portBits, &qd.thePort->portBits, &clip, &clip, srcCopy, 0);
    if (systemInfo.systemVersion >= 0x700)
        while (!QDDone(animator->savedPort))
            ;
    if (animator->hasColorQuickDraw) {
        RGBBackColor(&background);
        RGBForeColor(&foreground);
    }
}

#undef DRAW_POSE

/* Cover the old and new sprite positions in one rectangle so a
   single repaint can erase the old pose and draw the new one. */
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

/* Window setup and event dispatch */

void LoadDisplaySegment(void)
{
}

/* One strip buffer suffices for monochrome reflection. Color decoding
   also needs the second buffer, allocated only with the palette trap. */
void PrepareDisplay(void)
{
    preferColor = hasColorFile;
    displayHasColorQD = systemInfo.hasColorQD;
    imageBuffer = 0;
    imageBuffer = NewHandle(imageBufferSize);
    if (displayHasColorQD) {
        hasPaletteExtensions = NGetTrapAddress(paletteExtensionTrap, ToolTrap) !=
                               NGetTrapAddress(unimplementedTrap, ToolTrap);
        if (hasPaletteExtensions)
            secondBuffer = NewHandle(imageBufferSize);
        else
            secondBuffer = 0;
    }
    colorDisplay = false;
    displayDepth = 1;
    displayDevice = 0;
    ParamText(emptyParam0, emptyParam1, emptyParam2, emptyParam3);
    ClearActions();
    ResetTimers();
}

/* The main monitor loses the height of the menu bar. Secondary screens
   use their entire device rectangle. */
void InitializeDisplay(GrafPtr window, Boolean color, Boolean center)
{
#pragma unused(color)
    ItemEvent event;
    Rect screen;
    Str255 text;
    short top;

    ChooseDisplay(0, &displayDevice, &displayDepth);
    if (preferColor && displayHasColorQD && !hasPaletteExtensions &&
            displayDepth > 1) {
        GetIndString(text, displayWarnings, missingExtensions);
        CautionMessage(text);
        preferColor = false;
        displayDepth = 1;
    }
    colorDisplay = displayDepth != 1 && preferColor;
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
                size = ScrapLength();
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
                if (displayHasColorQD && !hasPaletteExtensions && depth > 1) {
                    GetIndString(text, displayWarnings, missingExtensions);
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
                DisposCTable(colors);
            }
            InvalRect(&(**displayDevice).gdRect);
        }
        HideWindow(window);
    }
}

void FreeImageBuffers(void)
{
    if (imageBuffer)
        DisposHandle(imageBuffer);
    if (secondBuffer)
        DisposHandle(secondBuffer);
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
            colors = GetCTable(fourBitPalette);
            entries = 16;
        } else if (displayDepth >= 8) {
            colors = GetCTable(eightBitPalette);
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
            DisposCTable(colors);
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
    if (preferColor && displayHasColorQD) {
        choice = GetMainDevice();
        if (area && !SectRect(area, &(**choice).gdRect, &overlap))
            choice = GetMaxDevice(area);
        bits = (**(**choice).gdPMap).pixelSize;
        current = GetDeviceList();
        do {
            if (!area || SectRect(area, &(**current).gdRect, &overlap) != false) {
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

/* A child draws in the window owned by its topmost ancestor.
   Pass a null item to restore the previous QuickDraw port. */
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

/* With an item, save the port's text settings in *style and apply
   the item's own settings. Pass a null item to restore the saved style. */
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

/* Action queue and timers */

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

/* A null item marks a free timer slot. Start timing new entries
   from the current tick. */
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

/* Keyboard focus and editing */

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

    selectedWidth = 0;
    currentWidth = 0;
    insertWidth = 0;
    insert[0] = 0;
    if (paste) {
        scrap = ScrapText();
        /* Display reads the scrap length here. StringWidth below
           supplies the measurement used in the comparison. */
        i = ScrapLength();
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
            DisposHandle((**activeEdit).hText);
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
                        size = ScrapLength();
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

/* The child link points to the last item in dialog order. Mask off
   the disabled bit (128) to test for editText (16). Selecting through
   32767 selects all the text, even in a shorter field. */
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

/* The child link starts at the end of dialog order. Walk backward
   past labels and buttons to select the last editable field. */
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

/* Keyboard navigation stays inside the active dialog. Moving past
   either end wraps to the opposite end of its editable fields. */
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

/* Move forward from the current editor, wrapping to the first
   field when no editable sibling follows it in this dialog. */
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

/* Dialog items */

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

/* Several panels can cover the same item. Notify it on the first
   suspension and again only after the last covering panel releases it. */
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

/* Each covering panel releases one hold. Only the last release
   wakes the item and marks its rectangle for repainting. */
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

/* Requires a non-null parent. Callers pass index zero to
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

/* Send the event to every child, including suspended items.
   The newest child receives it first. */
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
void SetDialogKeys(ItemHandle item, short button, short accept, short cancelItem,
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
        if (cancelItem != -1)
            activeCancel = cancelItem;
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
    if (cancelItem != -1)
        activeCancel = cancelItem;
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

/* A modal panel borrows the keyboard. There is one saved set of
   bindings, so a second save replaces the previous one. */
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

/* Return keyboard focus, button shortcuts and entry restrictions
   to the dialog that was active before the temporary panel opened. */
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
        if (active != false && activeButton) {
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
    if (active != false) {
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

/* Paint in dialog order, starting at the oldest sibling. A null
   update rectangle asks every active child to handle the event. */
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

/* The first open binds the root item to a QuickDraw window. Later
   opens carry panel actions. Keep this window's port current while
   dispatching events, then restore the port the caller was using. */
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
        /* The seven-pixel border starts at x = 505 on the right and
           y = 315 at the bottom. Each edge has a separate image. */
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
    case tickItem:
        (**item).action(item, event);
        break;
    case clickItem: {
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
    case keyItem:
        if ((event->detail.message & charCodeMask) == 9 && NextField(item))
            return true;
        return DispatchToChildren(item, event);
    case drawItem: {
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
    case closeItem: {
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
    case activateItem:
        BroadcastToChildren(item, event);
        break;
    case deactivateItem:
        BroadcastToChildren(item, event);
        break;
    case suspendEvent:
        SuspendChildren(item);
        break;
    case resumeEvent:
        ResumeChildren(item);
        break;
    default:
        return false;
    }
    return true;
}

/* Item handlers */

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
            DisposHandle(text);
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
            image = (Handle)GetCIcon(event->detail.where.h);
            if (!image)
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
                DisposCIcon((CIconHandle)image);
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

/* Keep the picture resident while visible. Covering the item lets
   the Memory Manager purge its pixels. A depth change selects the
   appropriate image when the item next draws. */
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
            first.v = first.h = 0;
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
unsigned long ChoiceList(ItemHandle item, ItemEvent *event)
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
            DisposHandle(text);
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

/* Dialog resources */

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
        count = *(unsigned short *)data + 1;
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
        parameter = DialogParameters;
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
void SetItemHandler(ItemHandle item, short index, ItemAction handler, unsigned long message)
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
    /* The diskette initializes hit, then returns the rectangle test directly. */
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

void SetItemPicture(ItemHandle item, short index, short monoID, short colorID,
                    short frame, short depth, Boolean now)
{
    ImageListHandle images;
    Rect area;

    item = FindItem(item, index);
    if (item) {
        /* SetItemHandler leaves -1 until the handler acquires data.
           Only an actual image list needs to be released here. */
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

/* Select a range only in an editText item (16). TextEdit uses
   the window's drawing port to show the selection. */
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

/* Keep the TextEdit record in sync even while its field is covered.
   An active item also needs a repaint with the new attributes. */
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

/* Image cache and drawing */

/* ImageList already contains space for one image. Allocate only
   the remaining entries after it and cap indexed images at eight bits. */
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

/* Lock the pixel storage before copying the frame descriptors.
   The sprite frames point to pixels that still belong to the list. */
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

/* Rebuild the maps only when their effective depth changes.
   Displays deeper than eight bits use the same indexed frames. */
void SetImageDepth(ImageListHandle list, short requested)
{
    short depth;

    if (requested > 8)
        depth = 8;
    else
        depth = requested;
    if ((**list).depth != depth) {
        ReleaseImageMaps(list);
        (**list).depth = depth;
        PrepareImages(list);
    }
}

/* Release the image maps first. Lock the list while walking its
   entries so disposing a pixel handle cannot move the next entry. */
void DisposeImages(ImageListHandle list)
{
    Image *image;
    short count;

    ReleaseImageMaps(list);
    HLock((Handle)list);
    image = (**list).images;
    count = (**list).count;
    while (count--) {
        DisposHandle(image->data);
        image++;
    }
    HUnlock((Handle)list);
    DisposHandle((Handle)list);
}

/* Prepare frame zero first because the remaining color frames
   share its palette. */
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
        /* MPW C 3.1 keeps the stride in its argument slot when
           its address is taken. A plain assignment puts it in D6
           and spills the carry used to join adjacent bytes. The diskette
           confirms the allocation, but the spelling is inferred. */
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
            DisposHandle(data);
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
                DisposCTable(table);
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
        if (purge)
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
                DisposPixMap(map);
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

/* Let the Memory Manager move these pixels again. Any cached
   pixel addresses must be refreshed on the next lock. */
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

/* Allow the Memory Manager to discard these pixels under pressure.
   Keep the handles so PrepareImage can detect a missing frame. */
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

/* Image decoding */

/* The diskette uses Imag at every depth. A four-bit screen gets
   a converted copy of the eight-bit image in ReadPixMap. */
void ImagToBitMap(short resource, short index, SpriteFrame *frame, short depth, Boolean useHandle)
{
    Handle image;
    ImageRecord *record;

    image = GetResource('Imag', resource);
    if (image) {
        record = FindImageRecord(image, index);
        ReadBitMap(&record, frame, depth, useHandle);
        HUnlock(image);
    } else
        ReportError(ResError(), imageError);
}

/* Cap out-of-range indices at the last image. Walking the variable
   lengths also finds the most recent map with an embedded color table.
   The caller unlocks the resource after decoding the selected image. */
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
        frame->format = packedMap;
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
        palette = GetCTable(eightBitPalette);
        if (palette) {
            if (!(**map).pmTable)
                data += bytes;
            (**map).pmTable = palette;
            /* QuickDraw reserves the top two rowBytes bits for flags.
               Only the low fourteen bits count towards the pixel buffer. */
            stride = (**map).rowBytes & rowByteMask;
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
                    PMap256To16(map, storage, fourBitPalette);
                return map;
            }
            DisposHandle((Handle)palette);
        }
        DisposHandle((Handle)map);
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
        stride = ReducePixels((unsigned char *)*pixels, height, (**map).rowBytes & rowByteMask);
        SetHandleSize(pixels, height * stride);
    } else {
        stride = ReducePixels((unsigned char *)(**map).baseAddr, height, (**map).rowBytes & rowByteMask);
        SetPtrSize((**map).baseAddr, height * stride);
    }
    (**map).rowBytes = stride + colorMapFlag;
    (**map).cmpSize = 4;
    (**map).pixelSize = 4;
    DisposCTable((**map).pmTable);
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
            /* MPW C 3.1 reads left to right here. The original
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

unsigned char imageError[14] = "\pImagToBitMap";
unsigned char emptyParam0[2] = "\p";
unsigned char emptyParam1[2] = "\p";
unsigned char emptyParam2[2] = "\p";
unsigned char emptyParam3[2] = "\p";
