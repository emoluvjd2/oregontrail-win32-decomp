/* Reconstructed Mac helpers. Function and field names are inferred. */
#include <AppleEvents.h>
#include <Dialogs.h>
#include <Events.h>
#include <Lists.h>
#include <Menus.h>
#include <Memory.h>
#include <QDOffscreen.h>
#include <Resources.h>
#include <Retrace.h>
#include <ToolUtils.h>

#pragma segment About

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

#pragma segment Init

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

enum {
    enterKey = 3, backspaceKey = 8, tabKey = 9, returnKey = 13,
    escapeKey = 27, leftKey = 28, rightKey = 29, upKey = 30,
    downKey = 31, deleteKey = 127
};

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

Boolean OptionKeyDown(short modifiers)
{
    if (modifiers & optionKey)
        return true;
    return false;
}

typedef struct {
    ResType type;
    short count;
} ResourceCount;

/* The caller reads entry->count and handles CODE resources separately.
   Return the next table entry. The caller stops if the error flag is set. */
ResourceCount *CheckResourceCount(ResourceCount *entry, short expected, short *error)
{
    if (Count1Resources(entry->type) != expected)
        *error = 2;
    return ++entry;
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

typedef struct {
    short kind;
    union {
        Point where;
        unsigned long message;
    } detail;
    short modifiers;
} ItemEvent;

typedef struct {
    short font, face, mode, size, alignment;
} ItemStyle;

typedef struct Item **ItemHandle;
typedef unsigned long (*ItemAction)(ItemHandle, ItemEvent *);
typedef struct Item {
    short suspendCount;
    short kind;
    Rect bounds;
    ItemAction handle;
    ItemAction action;
    Handle data;
    ItemStyle attributes;
    ItemHandle parent;
    ItemHandle child;
    ItemHandle next;
    ItemHandle previous;
} Item;

#pragma segment Main2

/* Main2 uses this 32-pixel square for a point-in-rectangle test. */
void GetCornerRect(ItemHandle item, Rect *rect)
{
    *rect = (**item).bounds;
    rect->top = rect->bottom - 32;
    rect->left = rect->right - 32;
    OffsetRect(rect, 5, -11);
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

#pragma segment Animator

/* A negative format selects a QuickDraw pixel map and its own bounds.
   Otherwise the frame stores a direct pointer and an explicit rectangle. */
typedef union {
    PixMapHandle map;
    Ptr data;
} FrameStorage;

typedef struct {
    FrameStorage pixels;
    short format;
    Rect bounds;
} SpriteFrame;

/* The animator takes a 52-byte snapshot before each update.
   Both the old and new rectangles can need repainting. */
typedef struct {
    short visible;
    Point position;
    Rect destination;
    Rect source;
    SpriteFrame image;
    SpriteFrame mask;
    short transferMode;
} SpritePose;

typedef struct SpriteState {
    short kind;
    short changed;
    SpritePose current;
    SpritePose previous;
    short moveTicks;
    short moveDelay;
    short dx, dy;
    Fixed speedX;
    Fixed speedY;
    Fixed x;
    Fixed y;
    short frameTicks;
    short frameDelay;
    short firstFrame;
    short currentFrame;
    short lastFrame;
    SpriteFrame *images;
    SpriteFrame *masks;
    void (*frameProc)(struct SpriteState *);
    unsigned char unknown154[8];
    void (*afterDraw)(struct SpriteState *);
    unsigned char unknown166[6];
    Ptr script;
    long offset;
    unsigned short elapsed, duration;
    Boolean (*commandProc)(short, struct SpriteState *, Boolean);
    unsigned short repetitions;
    short remove;
    struct SpriteState *next;
    struct SpriteState *previousSprite;
} SpriteState;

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

void CloseSurface(Animator *animator)
{
    if (animator->color)
        DisposeGWorld(animator->world);
    else {
        ClosePort(&animator->port);
        DisposeHandle(animator->pixels);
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

void CloseAnimator(Animator *animator)
{
    SpriteState *sprite;

    CloseSurface(animator);
    while ((sprite = animator->first) != 0)
        DisposeSprite(animator, sprite);
}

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

void SetFrameRange(SpriteState *sprite, short first, short current, short last,
                   void (*frameProc)(SpriteState *))
{
    sprite->frameProc = frameProc;
    sprite->firstFrame = first;
    sprite->lastFrame = last;
    SetSpriteFrame(sprite, current);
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

#pragma segment Main3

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

/* ioFlFndrInfo holds the Finder's file type and creator codes.
   The file dialog hides a file when this filter returns true. */
pascal Boolean ExcludeFile(ParmBlkPtr file)
{
    Boolean matches;

    matches = file->fileParam.ioFlFndrInfo.fdType == 'CDDC' &&
              file->fileParam.ioFlFndrInfo.fdCreator == 'OTCD';
    return !matches;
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

#pragma segment Display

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

/* Display requires overlap on both axes. Touching edges alone do not count. */
Boolean RectsOverlap(const Rect *a, const Rect *b)
{
    if (a->left < b->right && b->left < a->right &&
        a->top < b->bottom && b->top < a->bottom)
        return true;
    return false;
}

/* A list contains count entries. Depth zero suppresses image work.
   A negative rowBytes identifies a QuickDraw pixel map. */
typedef struct {
    Handle data;
    PixMapHandle map;
    short rowBytes;
    Rect bounds;
} Image;

typedef struct {
    short monoID, colorID, first;
    short count;
    short depth;
    Image images[1];
} ImageList, **ImageListHandle;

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

ItemHandle NewItem(void)
{
    ItemHandle item;

    item = (ItemHandle)NewHandleClear(sizeof(Item));
    return item;
}

/* Notify the handler only on the first suspension and the final
   resumption. Neither notification supplies keyboard modifiers. */
enum { suspendEvent = 9, resumeEvent = 10 };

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

void SuspendIndexedItem(ItemHandle item, short index)
{
    SuspendItem(FindItem(item, index));
}

void ResumeIndexedItem(ItemHandle item, short index)
{
    ResumeItem(FindItem(item, index));
}

void SetItemAction(ItemHandle item, short index, ItemAction action)
{
    item = FindItem(item, index);
    if (item)
        (**item).action = action;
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

#pragma segment Ending

void DrawRightAligned(ConstStr255Param text, short right, short baseline)
{
    right -= StringWidth(text);
    MoveTo(right, baseline);
    DrawString(text);
}

#pragma segment Game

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

#pragma segment UnPack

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

#pragma segment Message

typedef struct {
    short entryIndex;
    short firstLine;
    unsigned char *data;
    Str255 text;
    short lineCount;
    unsigned char lineStart[5];
    unsigned char face;
} Message;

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

void AppendChar(Str255 text, unsigned char c)
{
    unsigned char length = text[0];

    if (length != 255) {
        ++length;
        text[length] = c;
        text[0] = length;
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

#pragma segment Management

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

#pragma segment Model

/* Model and Main both use 116-byte records. The first two bytes
   hold separate flag sets. HasRecordKind compares byte 3. */
typedef struct {
    unsigned char flags, extraFlags, rations;
    unsigned char kind;
    unsigned char living;
    unsigned char members;
    Str15 names[4];
    short supplies[8];
    long cents;
    long quantity;
    unsigned char requestedItem, tradeDays, illnessRisk, exposure, penalty;
    unsigned char condition[5];
    unsigned char recovery[5], unknown109;
    short weight;
    unsigned char recipient, unknown113;
    short route;
} Record;

enum { maxRecords = 32 };

typedef struct {
    unsigned short year;
    unsigned char month, day;
    unsigned char pace, flags, delay, restDays;
    unsigned char count;
    unsigned char captain;
    unsigned char slots[maxRecords];
    Str15 leaderNames[maxRecords];
    unsigned char riverDepth, riverWidth;
    unsigned char weatherZone, condition, temperature, unknown559;
    unsigned short totalRain, totalSnow, rain, snow;
    signed char landmark;
    unsigned char milesLeft;
    short totalMiles;
    unsigned char legLength, milesToday, routeChoice;
    unsigned char recordCount;
    unsigned char slotCount;
    unsigned char startMonth, startDay, ticksPerDay;
    unsigned char option580, option581, option582, option583, option584, pauseSlot;
    unsigned char host, unknown587;
    short hostRoute;
    Str15 gameName;
    Record records[maxRecords];
} Model;

/* Active slots contain a valid record index or the empty marker 255. */
Boolean HasRecordKind(const Model *model, short kind)
{
    short i = 0;
    short slot;
    Boolean found = false;
    const Record *record;

    while (i < model->slotCount) {
        slot = model->slots[i];
        if (slot != 255) {
            record = &model->records[slot];
            if (record->kind == kind) {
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

#pragma segment Raft

/* Raft installs this callback when it sets the sprite frame range. */
void SetRaftFrameDelay(SpriteState *sprite)
{
    sprite->frameDelay = 5;
}

#pragma segment Main

void FrameButton(ControlHandle button)
{
    Rect bounds;

    PenSize(3, 3);
    bounds = (**button).contrlRect;
    InsetRect(&bounds, -4, -4);
    FrameRoundRect(&bounds, 16, 16);
    PenSize(1, 1);
}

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

void SetItemValue(DialogPtr dialog, short item, short state)
{
    short kind;
    Handle control;
    Rect bounds;

    GetDItem(dialog, item, &kind, &control, &bounds);
    SetCtlValue((ControlHandle)control, state);
}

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
                if (record->flags & mask)
                    ++count;
                if (record->extraFlags & extraMask)
                    ++count;
            }
        }
    } else if (slot < model->slotCount && model->slots[slot] != 255) {
        record = &model->records[model->slots[slot]];
        if (record->flags & mask)
            ++count;
        if (record->extraFlags & extraMask)
            ++count;
    }
    return count;
}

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

void ClearHandle(Handle *handle)
{
    DisposeHandle(*handle);
    *handle = 0;
}

void ClearPointer(Ptr *pointer)
{
    DisposePtr(*pointer);
    *pointer = 0;
}

typedef struct {
    GrafPtr port;
    Handle pixels;
} OffscreenPort;

void CloseOffscreenPort(OffscreenPort *surface)
{
    if (surface->port) {
        ClosePort(surface->port);
        ClearHandle(&surface->pixels);
        ClearPointer((Ptr *)&surface->port);
    }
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

/* Keep the error strings and help number in memory when the
   application clears its grow-zone hook. */
void RetainErrorResources(void)
{
    Handle resource;

    SetGrowZone(0);
    resource = GetResource('STR#', 1000);
    if (resource)
        HNoPurge(resource);
    resource = GetResource('STR#', 1001);
    if (resource)
        HNoPurge(resource);
    resource = GetResource('MECC', 2);
    if (resource)
        HNoPurge(resource);
    FreeAlert(1000);
}

/* Append the signed decimal error code to an existing Pascal string. */
void AppendNumber(short number, Str255 text)
{
    short place;
    short digit;
    Boolean started = false;

    if (number < 0) {
        number = -number;
        text[++text[0]] = '-';
    }
    for (place = 10000; place > 0; place /= 10) {
        for (digit = 0; number >= place; digit++)
            number -= place;
        if (digit || place == 1 || started) {
            text[++text[0]] = digit + '0';
            started = true;
        }
    }
}

/* The first 13 entries of STR# 1000 have the form "number,message".
   Return the text after the comma only for a complete code match. */
Boolean LookupError(ConstStr255Param code, Str255 text)
{
    Handle resource;
    unsigned char *entry;
    unsigned char *output;
    const unsigned char *p;
    unsigned char i;
    unsigned char length;
    short count;

    resource = GetResource('STR#', 1000);
    if (resource) {
        entry = (unsigned char *)*resource;
        count = *(short *)entry;
        entry += 2;
        while (count--) {
            length = *entry++;
            i = 0;
            p = code + 1;
            while (*entry != ',') {
                if (i > code[0])
                    break;
                if (*entry != *p)
                    break;
                ++p;
                ++entry;
                i++;
            }
            if (*entry == ',' && i == code[0]) {
                ++entry;
                output = text;
                i = length - i - 1;
                *output++ = i;
                while (i--)
                    *output++ = *entry++;
                return true;
            }
            entry += length - i;
        }
    }
    return false;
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

typedef struct {
    short unknown;
    short iconID;
    Handle mono;
    CIconHandle color;
    Str255 text;
} IconInfo, **IconInfoHandle;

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

typedef struct {
    unsigned char header[12];
    long userInfo;
} Channel;

typedef struct {
    unsigned short command;
    short param1;
    long param2;
} ChannelCommand;

/* The completion command carries the four-character marker 'Paul'.
   The channel starts with userInfo set to 1. */
pascal void FinishCommand(Channel *channel, ChannelCommand *command)
{
    ChannelCommand done;

    done = *command;
    if (done.param2 == 'Paul')
        channel->userInfo = 2;
}

/* Format one has a list of six-byte synthesizer records before the
   command count. Main tests only the first command, even if count
   exceeds one. The offset is relative to the resource start. */
long SoundHeaderOffset(Handle sound)
{
    enum {
        formatOne = 1, soundCmd = 80, bufferCmd = 81, dataOffset = 0x8000,
        synthesizerBytes = 6
    };
    short *p;
    short count;
    long offset = 0;

    if (sound) {
        p = (short *)*sound;
        if (p) {
            if (*p == formatOne) {
                count = p[1];
                p = (short *)((Ptr)p + 4 + count * synthesizerBytes);
            } else
                p = (short *)((Ptr)p + 4);
            count = *p++;
            while (count > 0) {
                switch ((unsigned short)*p) {
                case dataOffset | soundCmd:
                case dataOffset | bufferCmd:
                    offset = ((ChannelCommand *)p)->param2;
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

#pragma segment Hunt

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

#pragma segment Raft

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

#pragma segment Model

/* Offset 4 counts survivors. Offset 5 includes all members of
   the party, including the leader at index zero. */
enum { dead = 9 };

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
    } while (party->condition[index] == dead && attempts >= 0);
    if (attempts <= 0)
        index = 0;
    return index;
}

#pragma segment Main3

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

#pragma segment Main

/* Fill the complete block through its movable handle. */
void FillHandle(Handle data, unsigned char value)
{
    Size length;

    if (data) {
        length = GetHandleSize(data);
        FillBytes(*data, length, value);
    }
}

#pragma segment Init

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

typedef struct {
    short id;
    long size;
    unsigned short checksum;
} CodeEntry;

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

#pragma segment Display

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

/* Free image zero last so the shared color table stays available. */
void ReleaseImageMaps(ImageListHandle list)
{
    short index;

    index = (**list).count;
    while (index--)
        ReleaseImageMap(list, index);
}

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

#pragma segment Main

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

pascal Boolean FilterDialogKeys(DialogPtr dialog, EventRecord *event, short *item)
{
    Boolean handled = false;

    if (event->what != updateEvt || (DialogPtr)event->message == dialog) {
        if (event->what == keyDown || event->what == autoKey)
            handled = DialogKey(dialog, event, item);
    }
    return handled;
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

#pragma segment Init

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

#pragma segment Animator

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

#pragma segment Main2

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

#pragma segment Model

Model *game;
Model *displayGame;

/* Each weather zone has twelve monthly values, January first.
   Precipitation is a threshold on a roll from 0 through 999. */
signed char temperatures[6][12] = {
    { 19,  23,  33,  46,  55,  65,  70,  68,  60,  49,  35,  24},
    { 13,  18,  26,  39,  49,  59,  65,  63,  53,  41,  27,  17},
    { 13,  17,  22,  32,  42,  52,  61,  59,  48,  37,  23,  16},
    { 10,  14,  22,  33,  42,  51,  59,  57,  47,  36,  21,  11},
    { 20,  26,  32,  40,  48,  55,  64,  62,  53,  42,  30,  22},
    { 28,  33,  36,  41,  47,  51,  56,  56,  53,  44,  36,  31}
};

short precipitation[6][12] = {
    { 39,  42,  78,  99, 144, 144, 117, 120, 126,  90,  57,  45},
    { 15,  15,  30,  63,  90,  99,  81,  66,  48,  30,  15,  15},
    { 15,  15,  27,  48,  63,  39,  30,  18,  27,  27,  21,  15},
    { 15,  21,  36,  69,  75,  39,  24,  15,  33,  42,  24,  18},
    { 45,  39,  39,  36,  36,  27,   9,   9,  18,  30,  39,  42},
    {171, 123, 108,  69,  63,  48,  15,  30,  51,  99, 162, 192}
};

signed char monthDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

enum { kansasRiver = 0, bigBlueRiver = 1, greenRiver = 8, snakeRiver = 11 };
enum { oxen, clothing, bullets, wheels, axles, tongues, food, freshFood };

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

Boolean RollPrecipitation(void)
{
    game->weatherZone = (game->landmark + 1) / 3;
    return GameRandom(1000) < precipitation[game->weatherZone][game->month - 1];
}

short RollTemperature(void)
{
    game->weatherZone = (game->landmark + 1) / 3;
    return (temperatures[game->weatherZone][game->month - 1] + GameRandom(41)) / 20;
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

/* Concurrent delays overlap. Only a longer delay changes the schedule. */
void DelayTravel(short days)
{
    if (game->delay < days) {
        game->delay = days;
        game->flags |= 8;
    }
}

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
            if (party->flags != 0) {
                if ((party->flags & 32) || (party->flags & 64) || (party->flags & 16)
                    || ((party->flags & 1) && !party->supplies[oxen])
                    || ((party->flags & 2) && !party->supplies[wheels])
                    || ((party->flags & 4) && !party->supplies[axles])
                    || ((party->flags & 8) && !party->supplies[tongues]))
                    return true;
            }
        }
    }
    return false;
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
    game->riverDepth = depth + game->totalRain / 25;
    game->riverWidth = (width + game->totalRain * 3 / 20) / 10;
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

#pragma segment Main

long RectArea(const Rect *bounds)
{
    return (bounds->right - bounds->left) * (bounds->bottom - bounds->top);
}

void IconBounds(ItemHandle item, Rect *bounds)
{
    *bounds = (**item).bounds;
    if (bounds->right - bounds->left > 42)
        bounds->right = bounds->left + 42;
    bounds->top = (bounds->bottom + bounds->top - 46) / 2;
    bounds->bottom = bounds->top + 46;
}

enum { packetCount = 16, maxPayload = 570, maxPlayers = 32, broadcast = 255 };

typedef struct {
    short status;
    signed char busy;
    unsigned char recipient;
    short route;
    long retryAt;
    unsigned char retryCount;
    unsigned char recipients;
    unsigned char acknowledged[maxPlayers];
    unsigned char unknown44[114];
    long serial;
    unsigned short length;
    unsigned char source, fragments, part, flags, kind, reserved;
    short unknown170, sourceRoute;
    char payload[maxPayload];
} Packet;

Packet *outbox;
short outboxFull;
long nextSerial;
unsigned char sender;
short senderRoute;
short localMode;
unsigned char players;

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

long SendMessage(unsigned char kind, unsigned char recipient, short route,
                 void *data, short length, Boolean flag)
{
    unsigned char flags = 0;

    if (!flag)
        flags |= 128;
    return QueueMessage(kind, recipient, (Ptr)data, length, flags, route);
}

#pragma segment Model

typedef struct {
    unsigned short year;
    unsigned char month, day, event, detail;
} DatedEvent;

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

typedef struct {
    unsigned char kind, detail;
    short first, second;
} PartyEvent;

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

/* The trail messages in STR# 1501 and 1502 identify the event numbers. */
enum {
    heavyFog, hailStorm, lostTrail, wrongTrail, roughTrail, impassableTrail,
    snowboundTrain, blizzard, severeStorm, noGrass, noWater, badWater,
    snowboundWagon, dustStorm,
    findFood = 20, oxWanders, oxSaved, sickOx, deadOx, wildFruit,
    brokenArm, brokenLeg, lostMember, snakeBite, noOxen = 35
};

enum { partyNotice = 14 };

void SnowboundWagon(void)
{
    DelayTravel(GameRandom(10) + 1);
    BroadcastTrailEvent(snowboundWagon);
    SendPartyEvent(broadcast, 0, partyNotice, snowboundWagon, 0, 0);
}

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

void FindFood(Record *party, short slot)
{
    party->supplies[freshFood] += 30;
    BroadcastPartyEvent(findFood, slot, 0, true);
    SendPartyEvent(party->recipient, party->route, partyNotice, findFood, 0, 0);
}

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

void SnakeBite(void)
{
    short slot;
    short member, days;
    Record *party;

    ChooseParty(&party, &slot);
    if (slot != 255) {
        member = ChoosePartyMember(party);
        party->condition[member] = 2;
        days = GameRandom(3) + 9;
        if (party->recovery[member] < days)
            party->recovery[member] = days;
        BroadcastPartyEvent(snakeBite, slot, member, true);
        SendPartyEvent(party->recipient, party->route, partyNotice, snakeBite, 0, 0);
    }
}

void BrokenLimb(void)
{
    short slot;
    short member, injury, days;
    Record *party;

    ChooseParty(&party, &slot);
    if (slot != 255) {
        member = ChoosePartyMember(party);
        injury = GameRandom(2);
        party->condition[member] = injury;
        days = GameRandom(5) + 28;
        if (party->recovery[member] < days)
            party->recovery[member] = days;
        BroadcastPartyEvent(brokenArm + injury, slot, member, true);
        SendPartyEvent(party->recipient, party->route, partyNotice, brokenArm, injury, 0);
    }
}

void RoughTrail(void)
{
    short index;
    short slot;

    if (GameRandom(2)) {
        for (slot = 0; slot < game->slotCount; ++slot) {
            index = game->slots[slot];
            if (index != 255)
                game->records[index].penalty = 10;
        }
        BroadcastTrailEvent(roughTrail);
        SendPartyEvent(broadcast, 0, partyNotice, roughTrail, 0, 0);
    } else {
        DelayTravel(GameRandom(10) + 1);
        BroadcastTrailEvent(impassableTrail);
        SendPartyEvent(broadcast, 0, partyNotice, impassableTrail, 0, 0);
    }
}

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
                game->records[index].penalty = penalty;
        }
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
        if (HasRecordKind(displayGame, 4) && GameRandom(2)) {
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

enum {
    stormWeather = 7, blizzardWeather, hailWeather, dustWeather,
    pendingWeather = 128
};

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
        game->condition = pendingWeather | hailWeather;
    }
}

void SevereWeather(void)
{
    if (game->totalRain < 5 && game->totalSnow == 0
        && displayGame->landmark >= 4 && displayGame->landmark < 12) {
        DelayTravel(1);
        BroadcastTrailEvent(dustStorm);
        SendPartyEvent(broadcast, 0, partyNotice, dustStorm, 0, 0);
        game->condition = pendingWeather | dustWeather;
    } else if (game->temperature <= 1) {
        DelayTravel(1);
        BroadcastTrailEvent(blizzard);
        SendPartyEvent(broadcast, 0, partyNotice, blizzard, 0, 0);
        game->condition = pendingWeather | blizzardWeather;
    } else if (game->temperature >= 4) {
        DelayTravel(1);
        BroadcastTrailEvent(severeStorm);
        SendPartyEvent(broadcast, 0, partyNotice, severeStorm, 0, 0);
        game->condition = pendingWeather | stormWeather;
    }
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
            if (!party->supplies[oxen] && !(party->flags & 1)) {
                party->flags |= 1;
                game->flags &= ~2;
                BroadcastPartyEvent(noOxen, slot, 0, true);
            }
        }
    }
    return fewest;
}

#pragma segment River

enum { ford = 1, caulk, ferry, guide };
enum { safe, swamped, tipped, stuckInMud, wetSupplies };

typedef struct {
    unsigned char command, slot;
    short lost[8];
    unsigned char drowned[5], unused;
} Crossing;

unsigned char localSlot;
Crossing crossing;
short crossingChoice, crossingResult, crossingAnimation;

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
        if (party->condition[member] != dead && GameRandom(100) < chance) {
            crossing.drowned[member] = 1;
            --remaining;
        }
    }
    if (remaining == 1 && party->condition[0] != dead && GameRandom(100) < chance)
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

/* Depth is in half feet. The animation calls this after a mishap.
   A guide has already changed the choice to a ford or float. */
void RiverLosses(void)
{
    short depth;
    depth = displayGame->riverDepth;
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
    depth = displayGame->riverDepth;
    crossingAnimation = safe;
    crossingResult = safe;
    switch (crossingChoice) {
    case ford:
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
        if (crossing.drowned[i] && party->condition[i] != dead)
            ++drowned;
    }
    if (drowned && party->living - drowned > 0)
        BroadcastPartyEvent(53, localSlot, drowned, false);
}

#pragma segment Model

struct {
    unsigned short count[8];
} supplyLimits = {{40, 50, 1980, 3, 3, 3, 2000, 1000}};

enum {
    partFixed = 30, carpenterHelp, blacksmithHelp, partReplaced, wagonDisabled,
    brokenPart = 47, foundWagon = 63, theft, wagonFire, spoiledFood = 69
};

typedef struct {
    unsigned char command, slot, detail;
    long value;
    short extra;
} ModelCommand;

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

/* The clock read survives even though its result is unused.
   Send the model header and the first party record. */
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

/* Try the skilled trades and then a repair before using a spare. */
void BreakPart(void)
{
    unsigned char result;
    short part, slot;
    Record *party;

    ChooseParty(&party, &slot);
    if (slot != 255) {
        part = GameRandom(3) + wheels;
        if (GameRandom(2) && HasRecordKind(displayGame, 1)) {
            if (displayGame->count > 1)
                result = blacksmithHelp;
            else
                result = partFixed;
        } else if (GameRandom(2) && HasRecordKind(displayGame, 2)) {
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
            party->flags |= 2 << (part - wheels);
            game->flags &= ~2;
        }
        BroadcastPartyEvent(result, slot, part, true);
        SendPartyEvent(party->recipient, party->route, partyNotice, brokenPart, part, 0);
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
                if (GameRandom(2) && HasRecordKind(displayGame, 1)) {
                    if (displayGame->count > 1)
                        result = blacksmithHelp;
                    else
                        result = partFixed;
                } else if (GameRandom(2) && HasRecordKind(displayGame, 2)) {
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
                    party->flags |= 2 << (part - wheels);
                    game->flags &= ~2;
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
                    if (HasRecordKind(displayGame, 4) && GameRandom(2)) {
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

short deathNotice;

enum { partyGone = 44, doctorSaved = 52, illnessDeath = 54, snakeDeath = 55 };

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
    party->flags = 0;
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
            game->flags = 1;
            SendModel();
        }
    }
    if (game->count < 1)
        game->flags = 32;
}

/* Removing the final member also removes this wagon from the train. */
void MemberDeath(Record *party, short slot, short member, short event)
{
    short remaining;

    if (party->illnessRisk > 105)
        party->illnessRisk = 105;
    party->condition[member] = dead;
    --party->living;
    remaining = party->living;
    if (!remaining)
        RemoveParty(party, slot);
    else
        BroadcastPartyEvent(event, slot, member, true);
}

/* Condition 255 means healthy. An existing condition can kill.
   A doctor gets a chance to intervene before the death is recorded. */
void Illness(Record *party, short slot)
{
    short condition, member, cause;
    Boolean doctor;

    member = ChoosePartyMember(party);
    doctor = HasRecordKind(displayGame, 3);
    condition = party->condition[member];
    cause = illnessDeath;
    if (condition == 2)
        cause = snakeDeath;
    else if (condition > 3 && condition < 8)
        cause = condition + 52;
    party->penalty = 20;
    if (condition != 255) {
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
        party->condition[member] = GameRandom(6) + 3;
        party->recovery[member] = GameRandom(3) + 9;
        BroadcastPartyEvent(34 + party->condition[member], slot, member, true);
        SendPartyEvent(party->recipient, party->route, partyNotice, 37, party->condition[member], 0);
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
            if (GameRandom(100) < party->illnessRisk / 15 + 1)
                Illness(party, slot);
            if (party->supplies[food] + party->supplies[freshFood] == 0 && GameRandom(100) < 5)
                FindFood(party, slot);
            if (game->month >= 5 && game->month <= 9 && GameRandom(100) < 4)
                GatherFruit(party, slot);
        }
    }
    if (game->condition == 4 || game->condition == 6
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

/* The event selector copies 14 bytes per choice. It marks a
   priority event at byte 1 and uses 255 for no selection. */
typedef struct {
    unsigned char flag, priority, regional, alternateSound;
    short event, selection;
    short second;
    long sound;
} EventChoice;

EventChoice chosenEvent, currentEvent;

enum { rainWeather = 3, downpour, snowWeather, heavySnow };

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
    if (game->flags & 8) {
        if (game->delay == 0)
            game->flags &= ~8;
        else
            --game->delay;
    }
    resting = game->flags & 4;
    if (resting) {
        if (game->restDays == 0)
            game->flags &= ~4;
        else
            --game->restDays;
    }

    /* A pending event overrides the normal weather draw. */
    if (game->condition & pendingWeather) {
        game->condition &= ~pendingWeather;
        switch (game->condition) {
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
    } else if (game->condition >= stormWeather || GameRandom(2)) {
        game->condition = GameRandom(3);
        game->temperature = RollTemperature();
        if (RollPrecipitation()) {
            /* Use the temperature band, after division by twenty. */
            if (game->temperature <= 1) {
                if (GameRandom(10) < 3) {
                    game->condition = heavySnow;
                    game->snow = 640;
                } else {
                    game->condition = snowWeather;
                    game->snow = 160;
                }
            } else {
                if (GameRandom(10) < 3) {
                    game->condition = downpour;
                    game->rain = 80;
                } else {
                    game->condition = rainWeather;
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
    if (game->totalSnow > 0 && (game->temperature >= 3 || game->condition == downpour)) {
        /* A thaw always adds 50. Only a thin snowpack is cleared. */
        game->totalRain += 50;
        if (game->totalSnow < 500)
            game->totalSnow = 0;
    }

    if (!(game->flags & 12))
        paceRisk = (game->pace + 1) * 2;
    else
        paceRisk = 0;
    if (game->condition >= rainWeather) {
        ++paceRisk;
        if (game->condition >= snowWeather)
            ++paceRisk;
    }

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
            if (party->illnessRisk > 139)
                party->illnessRisk = 139;
            for (member = 0; member < party->members; ++member) {
                if (party->condition[member] != 255 && party->condition[member] != dead) {
                    sick++;
                    --party->recovery[member];
                    if (party->recovery[member] == 0) {
                        party->condition[member] = 255;
                        BroadcastPartyEvent(36, slot, member, true);
                    }
                }
            }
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
            party->exposure = (party->exposure - 1) / 2;
            if (clothingRisk >= 1 || party->supplies[food] + party->supplies[freshFood] <= 0)
                ++party->exposure;
            party->illnessRisk = party->illnessRisk * 9 / 10 + temperatureRisk + clothingRisk
                               + foodRisk + paceRisk + party->exposure + sick + party->penalty;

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
            if (party->illnessRisk > 139) {
                Illness(party, slot);
                party->illnessRisk = 139;
            }
            party->penalty = 0;
        }
    }

    /* Empty slots still count toward the divisor. */
    weight /= game->slotCount;
    if (!(game->flags & 8) && game->flags & 2 && !(game->flags & 4)) {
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
        if (miles * 11 / 10 > game->milesLeft)
            miles = game->milesLeft;
        game->totalMiles += miles;
        game->milesLeft -= miles;
        game->milesToday = miles;
        if (game->milesLeft == 0) {
            game->flags &= ~2;
            if (game->landmark == 16) {
                SendPartyEvent(broadcast, 0, 6, 0, 0, 0);
                game->flags = 32;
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

/* A stop with no miles remaining advances the date only while
   resting. Delays and rests suppress random incidents. */
void AdvanceGame(void)
{
    if (!MinimumOxen())
        game->flags &= ~2;
    if (game->milesLeft == 0) {
        game->flags &= ~2;
        if (!(game->flags & 4))
            return;
    }
    NextDay();
    if (!(game->flags & 12))
        RandomEvents();
    TravelDay();
}

unsigned char ticksPerDay;
unsigned char option580, option581, option582, option583, option584;

/* Copy the departure settings into the model. Initialize all
   32 records, including unused ones. Month and day come from setup. */
void InitTravel(void)
{
    short member, slot;
    Record *party;

    game->ticksPerDay = ticksPerDay;
    game->option580 = option580;
    game->option581 = option581;
    game->option582 = option582;
    game->option583 = option583;
    game->option584 = option584;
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
    game->riverWidth = 0;
    game->riverDepth = 0;
    game->weatherZone = 0;
    game->condition = GameRandom(3);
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
        party->flags = party->extraFlags = 0;
        party->rations = 0;
        party->members = party->living;
        party->illnessRisk = party->exposure = 0;
        party->penalty = 0;
        for (member = 0; member < 5; ++member) {
            party->condition[member] = 255;
            party->recovery[member] = 0;
        }
        party->requestedItem = 255;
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
            else if (party->flags != 0) {
                if (party->flags & 32)
                    reason = 6;
                else if (party->flags & 16)
                    reason = 5;
                if (party->flags & 1) {
                    if (!party->supplies[oxen])
                        reason = 1;
                    else
                        party->flags &= ~1;
                }
                if (party->flags & 2) {
                    if (!party->supplies[wheels])
                        reason = 2;
                    else {
                        party->flags &= ~2;
                        --party->supplies[wheels];
                    }
                }
                if (party->flags & 4) {
                    if (!party->supplies[axles])
                        reason = 3;
                    else {
                        party->flags &= ~4;
                        --party->supplies[axles];
                    }
                }
                if (party->flags & 8) {
                    if (!party->supplies[tongues])
                        reason = 4;
                    else {
                        party->flags &= ~8;
                        --party->supplies[tongues];
                    }
                }
            }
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

/* Packet.serial begins the 16-byte wire header. Each fragment's
   length includes that header. Part numbers begin at one. */
typedef struct {
    long serial;
    unsigned short length;
    unsigned char source, fragments, part, flags, kind, reserved;
    short unknown12, sourceRoute;
} Fragment;

/* All three callers pass the source and route. The CD routine
   returns true without inspecting either argument. */
Boolean AcceptSender(unsigned char source, short route)
{
    return true;
}

PartyEvent *pendingEvents;
short pendingCount;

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

Model *incomingGame;
long fragmentSerial[8];
unsigned char receivedParts[8];
long modelUpdates;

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
        if (incomingGame->flags == 32) {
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

typedef struct {
    unsigned char command, slot;
    short items[8];
    long cents;
} Purchase;

typedef struct {
    unsigned char command, slot, otherSlot, offered;
    unsigned long quantity;
    unsigned char wanted;
    unsigned long price;
} Trade;

enum { cash = 8, noItem };
enum { dealReady = 1, missingOffer, missingPayment, noRoomForPayment, noRoomForOffer };

#pragma segment Main3

/* The map uses two parallel tables, one for distance in miles and
   the other for steps between landmarks. The map sees each as a
   forward declaration. MPW computes each selected address separately
   here and knows the table size when it compiles the model below. */
typedef struct {
    unsigned short normal, alternate;
} LegLength;
LegLength legMiles[], mapSteps[];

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

LegLength mapSteps[17] = {
    {4, 0}, {12, 0}, {7, 0}, {22, 0}, {6, 0}, {15, 0},
    {6, 0}, {8, 3}, {4, 0}, {7, 8}, {4, 0}, {14, 0},
    {8, 0}, {11, 0}, {8, 12}, {7, 0}, {10, 7}
};

#pragma segment Model

/* The first leg leads to the Kansas River. Zero denotes no alternate. */
LegLength legMiles[17] = {
    {102, 0}, {83, 0}, {119, 0}, {250, 0}, {86, 0}, {190, 0},
    {102, 0}, {57, 125}, {162, 0}, {144, 0}, {57, 0}, {182, 0},
    {114, 0}, {160, 0}, {55, 125}, {120, 0}, {100, 0}
};

unsigned char dayTicks;
short skipTrade;
unsigned char crossingDeath;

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
        game->flags |= 4;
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
        game->flags &= ~2;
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
            game->flags |= 2;
            dayTicks = 0;
        } else if (game->milesLeft == 0 && (game->landmark == kansasRiver
                   || game->landmark == bigBlueRiver || game->landmark == greenRiver
                   || game->landmark == snakeRiver)) {
            ++game->landmark;
            game->legLength = game->milesLeft = legMiles[game->landmark].normal;
        }
        break;
    case 16:  /* Suspend movement during a hunt. */
        party->flags |= 16;
        game->flags &= ~2;
        break;
    case 6:   /* Bring back fresh meat and charge for ammunition. */
        party->flags &= ~16;
        party->supplies[freshFood] += request->detail;
        party->supplies[bullets] -= request->value;
        if (!CountFlags(game, -1, 16, 0)) {
            ++game->restDays;
            game->flags |= 4;
        }
        break;
    case 7:
        party->flags |= 32;
        break;
    case 8:
        party->flags &= ~32;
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
            game->flags &= ~2;
        }
        break;
    case 11:
        party->extraFlags |= 1;
        break;
    case 12:
        /* The first pause request chooses a slot. Later requests get
           the same answer until the last participant resumes. */
        game->flags &= ~2;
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
        party->flags |= 128;
        break;
    case 14:
        party->flags &= ~128;
        if (!CountFlags(game, -1, 128, 0))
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
        game->flags &= ~16;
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
            if (loss->drowned[i] && party->condition[i] != dead) {
                party->condition[i] = dead;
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
                game->flags |= 2;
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
            if (loss->drowned[i] && party->condition[i] != dead)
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

#pragma segment Main

/* Main stores one callback per message kind. The 12 slots are
   packed, so removing an entry moves the last one into its place. */
typedef struct {
    void (*receive)(Ptr);
    unsigned char kind;
} MessageHandler;

MessageHandler handlers[12];
short handlerCount;
Boolean deliveryActive;

void ResetHandlers(void)
{
    handlerCount = 0;
}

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

#pragma segment Startup

/* The startup broadcast has room for one game name and five
   traveler names, each stored as a Pascal string of at most 15 bytes. */
typedef struct {
    unsigned char status, kind, living, unknown3;
    long cents;
    short supplies[8];
    unsigned char gameName[16], names[5][16];
} LobbyMessage;

typedef struct {
    unsigned char sender, status;
    short route;
    long lastSeen;
    unsigned char name[16], gameName[16];
} LobbyEntry;

LobbyMessage lobby;
long playerSeen[maxPlayers];
long lobbyTime;
unsigned char lobbyCount;
LobbyEntry listings[60];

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

#pragma segment Model

/* Init allocates an 18-byte block. The four bytes before the
   VBLTask hold the application's A5 value for the callback. */
typedef struct {
    long savedA5;
    VBLTask task;
} ModelClock;

ModelClock *modelClock;
TEHandle modelText;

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
            if ((!(game->flags & 16) && (game->flags & 2)) || (game->flags & 4)) {
                AdvanceGame();
                dayTicks = 0;
            } else
                --dayTicks;
        }
        SendModel();
        /* The CD stops only if both host identifiers differ. */
        if (game->host != sender && game->hostRoute != senderRoute)
            game->flags = 0;
        if (game->flags == 32)
            game->flags = 0;
    }
}

#pragma segment Display

enum { maxActions = 24, maxTimers = 16 };
typedef struct {
    unsigned long elapsed, interval;
    ItemHandle item;
} ItemTimer;

ItemHandle displayRoot;
ItemAction actionQueue[maxActions];
short actionCount;
ItemTimer timers[maxTimers];
short timerCount;
unsigned long lastTick;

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

/* Notify and release the first top-level item with this action. */
void CloseAction(ItemAction action)
{
    ItemHandle item;
    ItemEvent event;

    item = (**displayRoot).child;
    while (item) {
        if ((**item).action == action) {
            event.kind = 5;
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

    event.kind = 1;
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
        event.kind = 6;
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

/* Main calls these eight empty entries in sequence. Each goes through
   a different jump table slot, bringing its code segment into memory. */

#pragma segment Display

void LoadDisplaySegment(void)
{
}

#pragma segment UnPack

void LoadUnPackSegment(void)
{
}

#pragma segment Model

void LoadModelSegment(void)
{
}

#pragma segment Main2

void LoadMain2Segment(void)
{
}

#pragma segment Main3

void LoadMain3Segment(void)
{
}

#pragma segment Message

void LoadMessageSegment(void)
{
}

#pragma segment Config

void LoadConfigSegment(void)
{
}

#pragma segment Animator

void LoadAnimatorSegment(void)
{
}

#pragma segment Main

/* EndSession and ModelIdle both clear this four-byte value.
   No surviving reference identifies its nonzero meaning. */
long sessionValue;

void SetSessionValue(long value)
{
    sessionValue = value;
}

#pragma segment Main2

unsigned long EventPicture(ItemHandle, ItemEvent *);
short pictureSelection, secondPicture;
Boolean pictureFlag, alternateSound;
long pictureSound, pictureBase, alternateBase;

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

#pragma segment Model

/* Calls into other segments. The CD uses the Pascal calling
   convention for the two string routines and C for the rest. */
pascal void GetIndString(Str255 text, short list, short index);
pascal void CopyString(const unsigned char *source, unsigned char *destination);
void ReportError(short code, const unsigned char *routine);
DialogPtr OpenDialog(short number);
void EndSession(void);
void BeginHunt(void);
void OpenTrail(void);
short SaveJourney(void);
void QuitApplication(void);
void BeginRafting(void);

unsigned long MessageAction(ItemHandle, ItemEvent *);
unsigned long EndingAction(ItemHandle, ItemEvent *);
unsigned long FinalAction(ItemHandle, ItemEvent *);
unsigned long DeathAction(ItemHandle, ItemEvent *);
unsigned long NoticeAction(ItemHandle, ItemEvent *);

short demonstration, sessionState;
Model *savedGame;
Boolean picturesActive;
short crossingActive;
short waterLandmark, grassLandmark, badWaterLandmark, fruitLandmark;
unsigned char readRoutine[12] = "\pModelIdle";
unsigned char releaseRoutine[12] = "\pModelIdle";
unsigned char emptyParameter[2] = "\p";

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
                    game->condition = 0;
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
                    game->flags &= ~2;
                    if (!crossingActive) {
                        QueueAction(DeathAction);
                        QueueAction(NoticeAction);
                    }
                    break;
                case partyNotice:
                    /* The first two tests can be true together. Snowy uses
                       accumulated snow, while wet tests today's weather. */
                    snowy = displayGame->totalSnow > 0;
                    wet = displayGame->condition > 1;
                    raining = displayGame->condition == rainWeather || displayGame->condition == downpour;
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

#pragma segment Main

void ResetConfig(void);
void ServiceSound(void);

Boolean configPending;
unsigned long configTick;

/* Config timestamps the pending change. Main uses an absolute
   deadline, so a tick counter wrap can cause an early reset. */
void CheckConfigTimeout(void)
{
    if (configPending && configTick + 900 <= TickCount())
        ResetConfig();
}

/* Called from the application's event loop between messages. */
void ServiceIdle(void)
{
    ServiceSound();
    CheckConfigTimeout();
    ModelIdle();
}

#pragma segment Display

/* Item text attributes follow the data handle. A null item restores
   the graphics port or text style supplied by an earlier call. */
Boolean colorDisplay;
RGBColor displayColor = {0xff00, 0xf66d, 0x8997};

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
        event.kind = 1;
        event.detail.message = message;
        (**item).handle(item, &event);
        if (!(**item).data)
            (**item).data = (Handle)-1;
        SetItemPort(0, &port);
    }
}

ItemHandle editingItem;
TEHandle activeEdit;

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

#pragma segment River

/* The low word selects the dialog resource. The high word selects
   the display style used for a single wagon or a wagon train. */
enum { riverSingle = 0x010c, riverTrain = 0x030c };
#define DIALOG_RESOURCE(style, id) (((unsigned long)(style) << 16) | (id))

unsigned char crossingCount;
ItemStyle helpStyle = {6322, bold, srcOr, 12, 0};
ItemStyle lossStyle = {6322, normal, srcOr, 12, 0};
unsigned char footText[6] = "\pfoot";
unsigned char feetText[6] = "\pfeet";

pascal void NumToString(long number, Str255 text);
void SetDialogKeys(ItemHandle, short, short, short, short, short, short, short);
void ClearDialogKeys(void);
void AppendSupply(Str255 text, short item, long amount);
void StartCrossing(short choice);

unsigned long RiverDialog(ItemHandle, ItemEvent *);
unsigned long ShowRiver(ItemHandle, ItemEvent *);
unsigned long AnimateRiver(ItemHandle, ItemEvent *);
unsigned long WaitForCrossing(ItemHandle, ItemEvent *);
unsigned long CrossingNotice(ItemHandle, ItemEvent *);
unsigned long DrawCrossingLosses(ItemHandle, ItemEvent *);
unsigned long EndCrossing(ItemHandle, ItemEvent *);

/* Clicking a notice returns to the crossing choices. */
void RiverNotice(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case 1:
        if ((**item).data)
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        break;
    case 2:
        QueueAction(RiverDialog);
        break;
    case 5:
        ClearDialogKeys();
        if (crossingCount != 1)
            StopTimer(item);
        break;
    }
}

unsigned long NoCaulking(ItemHandle item, ItemEvent *event)
{
    RiverNotice(item, event);
    if (event->kind == 1) {
        if (crossingCount == 1)
            return DIALOG_RESOURCE(riverSingle, 8071);
        else
            return DIALOG_RESOURCE(riverTrain, 8071);
    }
    return 1;
}

unsigned long NoFerry(ItemHandle item, ItemEvent *event)
{
    RiverNotice(item, event);
    if (event->kind == 1) {
        if (crossingCount == 1)
            return DIALOG_RESOURCE(riverSingle, 8072);
        else
            return DIALOG_RESOURCE(riverTrain, 8072);
    }
    return 1;
}

unsigned long FerryCost(ItemHandle item, ItemEvent *event)
{
    RiverNotice(item, event);
    if (event->kind == 1) {
        if (crossingCount == 1)
            return DIALOG_RESOURCE(riverSingle, 8073);
        else
            return DIALOG_RESOURCE(riverTrain, 8073);
    }
    return 1;
}

unsigned long GuideCost(ItemHandle item, ItemEvent *event)
{
    RiverNotice(item, event);
    if (event->kind == 1) {
        if (crossingCount == 1)
            return DIALOG_RESOURCE(riverSingle, 8074);
        else
            return DIALOG_RESOURCE(riverTrain, 8074);
    }
    return 1;
}

unsigned long RiverHelp(ItemHandle item, ItemEvent *event)
{
    RiverNotice(item, event);
    if (event->kind == 1) {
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

/* The width text in DITL 8070 contributes a final zero. Depth is
   stored in half feet. Round up only for the singular/plural test. */
unsigned long RiverDialog(ItemHandle item, ItemEvent *event)
{
    short feet;
    Str255 width, depth, units;

    switch (event->kind) {
    case 1:
        if (!(**item).data) {
            crossingActive = 1;
            crossingCount = displayGame->count;
            NumToString(displayGame->riverWidth, width);
            feet = displayGame->riverDepth / 2;
            NumToString(feet, depth);
            depth[++depth[0]] = '.';
            if (displayGame->riverDepth & 1) {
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
    case 2:
        /* Shallow water blocks floating and ferry service. */
        if (event->detail.where.h == caulk && displayGame->riverDepth < 3) {
            QueueAction(NoCaulking);
            return 1;
        }
        if (event->detail.where.h == ferry) {
            if (displayGame->riverDepth < 5) {
                QueueAction(NoFerry);
                return 1;
            }
            if (displayGame->records[displayGame->slots[localSlot]].cents < 500) {
                QueueAction(FerryCost);
                return 1;
            }
        }
        if (event->detail.where.h == guide &&
            displayGame->records[displayGame->slots[localSlot]].supplies[clothing] < 3) {
            QueueAction(GuideCost);
            return 1;
        }
        if (event->detail.where.h == 5) {
            QueueAction(RiverHelp);
            return 1;
        }
        StartCrossing(event->detail.where.h);
        break;
    case 5:
        break;
    }
    return 1;
}

unsigned long ShowRiver(ItemHandle item, ItemEvent *event)
{
    if (event->kind == 1) {
        if ((**item).data) {
            SendModelCommand(10, 0, 0, 0);
            SetItemHandler(item, 1, AnimateRiver, 0);
        }
        return DIALOG_RESOURCE(0x0304, 5310);
    }
    return 0;
}

unsigned long CrossingNotice(ItemHandle item, ItemEvent *event)
{
    Str255 title;

    switch (event->kind) {
    case 1:
        if (!(**item).data) {
            GetIndString(title, 3021, 4);
            ParamText(title, 0, 0, 0);
        } else
            SetItemAlignment(item, 1, 1);
        return DIALOG_RESOURCE(0x0305, 5400);
    }
    return 0;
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
    notice.kind = 130;
    notice.detail = localSlot + ((choice - 1) << 5);
    SendMessage(0, broadcast, 0, &notice, 24, true);

    if (choice == guide || choice == ferry) {
        for (i = 0; i < 8; ++i)
            payment.supplies[i] = 0;
        if (choice == guide) {
            payment.supplies[clothing] = -3;
            payment.cents = 0;
        } else
            payment.cents = -500;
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

unsigned char crossingHost;
short crossingRoute;
unsigned long crossingDeadline;
short readyCount, waitingCount, previousReady, previousWaiting;
Rect readyBounds, waitingBounds;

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

/* In a train, wait for the other wagons. If the host changes or
   the local flag is still clear after 300 ticks, close the wait
   panel and start the animation. */
unsigned long WaitForCrossing(ItemHandle item, ItemEvent *event)
{
    ItemHandle field;

    switch (event->kind) {
    case 1:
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
            DrawWagonCounts(1, displayGame->count - 1, readyBounds, waitingBounds);
            StartTimer(item, 15);
        }
        return DIALOG_RESOURCE(0x030a, 6360);
    case 6:
        previousReady = readyCount;
        previousWaiting = waitingCount;
        readyCount = CountFlags(displayGame, -1, 0, 8);
        waitingCount = displayGame->count - readyCount;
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
    case 4:
        DrawWagonCounts(readyCount, waitingCount, readyBounds, waitingBounds);
        break;
    case 5:
        StopTimer(item);
        QueueAction(ShowRiver);
        QueueAction(CrossingNotice);
        break;
    default:
        return 0;
    }
    return 1;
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
    case 4:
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

/* The river action owns two sets of 20 frame descriptors. Only
   frames 7, 9 and 12 need masks. The scene uses separate scripts
   for the intact and damaged wagon. */
short displayDepth = 1;
GDHandle displayDevice;
Boolean riverActive;
SpriteFrame *riverFrames, *riverMasks;
ImageListHandle riverImages;
Animator riverAnimator;
unsigned long riverTime;
short riverStep;

ImageListHandle OpenImages(short monoID, short colorID, short first, short count, short depth);
void LoadFrames(ImageListHandle, SpriteFrame *, short, short, Boolean);
void InitAnimator(Animator *, const Rect *, short, short, GDHandle);
void StepAnimator(Animator *, const Rect *, Boolean, Boolean);
void MakeMask(SpriteFrame *, SpriteFrame *);
void StopEffect(void);
void PlayEffect(short id);
void StartEffect(short id);
Boolean EffectBusy(void);

unsigned long AnimateRiver(ItemHandle item, ItemEvent *event)
{
    short i, offset;
    Boolean snowy;
    ItemEvent reset;
    Rect bounds;
    MenuHandle menu;

    snowy = displayGame->totalSnow > 0;
    switch (event->kind) {
    case 1:
        if ((**item).data) {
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
    case 6:
        if (riverActive) {
            if (riverAnimator.first) {
                if (!(**item).suspendCount && TickCount() >= riverTime) {
                    riverTime = TickCount() + 3;
                    StepAnimator(&riverAnimator, 0, true, true);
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
    case 4:
        if (riverActive) {
            /* If the drawing surface was lost, rebuild the scene
               and advance the scripts to the previous frame. */
            offset = event->detail.where.h;
            if (offset) {
                reset.kind = 5;
                AnimateRiver(item, &reset);
                i = riverStep;
                reset.kind = 1;
                AnimateRiver(item, &reset);
                riverStep = i;
                while (i--)
                    StepAnimator(&riverAnimator, 0, true, false);
            }
            bounds = (**item).bounds;
            StepAnimator(&riverAnimator, &bounds, false, true);
        }
        break;
    case 5:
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

#pragma segment Main3

short previousLandmark = -2;

/* Returning from the crossing must refresh the landmark view even
   though the model may still be at the same landmark. */
void RefreshLandmark(void)
{
    previousLandmark = displayGame->landmark - 1;
}

#pragma segment Main2

Boolean crossingDamage, crossingReported;
unsigned long reportInterval, reportRemaining;

/* A tipped or swamped wagon gets an itemized loss report. For a
   normal crossing the dialog just shows the outcome string. The
   two timer intervals together span 180 ticks. */
unsigned long EndCrossing(ItemHandle item, ItemEvent *event)
{
    Str255 text;
    short index;

    switch (event->kind) {
    case 1:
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
                SetItemHandler(item, 3, DrawCrossingLosses, 0);
            StartTimer(item, reportInterval);
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        }
        if (crossingDamage)
            return DIALOG_RESOURCE(0x010a, 6330);
        return DIALOG_RESOURCE(0x010a, 6320);
    case 2:
        reportRemaining = 0;
        reportInterval = 180;
        /* A click skips the rest of the delay. */
    case 6:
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
    case 5:
        crossingActive = 0;
        StopTimer(item);
        if (!crossingReported) {
            SendCrossingLosses();
            crossingReported = true;
        }
        if (deathNotice) {
            game->flags &= ~2;
            QueueAction(DeathAction);
            QueueAction(NoticeAction);
        }
        break;
    default:
        return 0;
    }
    return 1;
}

#pragma segment Main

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

#pragma segment Main2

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

void DrawStatusLabel(short index, short baseline)
{
    Str255 text;

    GetIndString(text, 3013, index);
    MoveTo(3, baseline);
    DrawString(text);
}

/* The thermometer has five equal steps. The timer repaints only
   when the saved model's temperature changes. */
short displayedTemperature;
RGBColor thermometerColor = {0xff00, 0, 0x0700};

unsigned long DrawThermometer(ItemHandle item, ItemEvent *event)
{
    short step;
    RGBColor background, foreground;
    Rect area;

    switch (event->kind) {
    case 1:
        if ((**item).data) {
            displayedTemperature = 0;
            StartTimer(item, 15);
        }
        break;
    case 6:
        if (savedGame->temperature == displayedTemperature)
            break;
        displayedTemperature = savedGame->temperature;
        if ((**item).suspendCount)
            break;
        /* Fall through to draw the new level. */
    case 4:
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
    case 5:
        StopTimer(item);
        break;
    default:
        return 0;
    }
    return 1;
}

pascal void AppendString(ConstStr255Param suffix, Str255 text);
unsigned long TrailScene(ItemHandle, ItemEvent *);
unsigned long DisplayPicture(ItemHandle, ItemEvent *);
void SetItemPicture(ItemHandle, short, short, short, short, short, Boolean);

short displayedWeather;
unsigned char statusBlink, statusSerial;
Boolean refreshingScene;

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

    if (savedGame->condition != displayedWeather) {
        scene = FindAction(TrailScene);
        if (scene) {
            refreshingScene = true;
            CloseAction(TrailScene);
            QueueAction(TrailScene);
            refreshingScene = false;
        }
        displayedWeather = savedGame->condition;
    }
    GetIndString(text, 3012, savedGame->condition * 2 + 1);
    DrawStatusHeading(text, 90, 53);
    GetIndString(text, 3012, savedGame->condition * 2 + 2);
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

    supplies = savedGame->records[slot].supplies;
    amount = supplies[food] + supplies[freshFood];
    FormatAmount(amount, text);
    GetIndString(suffix, 3013, 8);
    AppendString(suffix, text);
    if (amount <= 100 && statusBlink >= 1)
        TextFace(bold);
    DrawAmount(text, 56, 213);
    TextFace(normal);
    GetIndString(text, 3007, savedGame->records[slot].illnessRisk / 35 + 1);
    if (savedGame->records[slot].illnessRisk / 35 + 1 >= 4 && statusBlink >= 1)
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
    else if (savedGame->flags & 4)
        state = 4;
    else if (!(savedGame->flags & 2))
        state = 10;
    else if (savedGame->flags & 8)
        state = 5;
    else if (savedGame->flags & 2)
        state = 9;
    GetIndString(text, 3009, state);
    if ((state == 8 || state == 4 || state == 5 || state == 13) && statusBlink < 1)
        TextFace(bold);
    DrawAmount(text, 40, 248);
    TextFace(normal);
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
    case 1:
        if ((**item).data) {
            StartTimer(item, 15);
            if (displayGame->slots[localSlot] != 255)
                CopyModel(displayGame, savedGame);
            SetItemPicture((**item).parent, 2, 5600, 15600, savedGame->condition, displayDepth, true);
        }
        break;
    case 6:
        if (statusSerial != modelUpdates) {
            statusSerial = modelUpdates;
            if (displayGame->condition != savedGame->condition) {
                if (displayGame->condition == dustWeather)
                    SetItemPicture((**item).parent, 2, 20300, 20300, 0, displayDepth, true);
                else
                    SetItemPicture((**item).parent, 2, 5600, 15600, displayGame->condition, displayDepth, true);
            }
            if (displayGame->slots[localSlot] != 255 && displayGame->flags != 0)
                CopyModel(displayGame, savedGame);
            else
                break;
            if (!(**item).suspendCount)
                DrawStatus(item, false);
        }
        break;
    case 4:
        DrawStatus(item, true);
        break;
    case 5:
        StopTimer(item);
        break;
    default:
        handled = 0;
    }
    return handled;
}

unsigned long ShowStatus(ItemHandle item, ItemEvent *event)
{
    if (event->kind == 1) {
        if ((**item).data) {
            SetItemHandler(item, 1, MonitorStatus, 0);
            SetItemHandler(item, 2, DisplayPicture, 0);
            SetItemPicture(item, 2, 5600, 15600, displayGame->condition, displayDepth, false);
            SetItemHandler(item, 3, DisplayPicture, 0);
            SetItemPicture(item, 3, 5600, 15600, 10, displayDepth, false);
            SetItemHandler(item, 4, DrawThermometer, 0);
        } else {
            (**item).attributes.face = normal;
            (**item).attributes.size = 12;
        }
        return DIALOG_RESOURCE(0x0107, 5600);
    }
    return 0;
}

/* The death display waits for the effect to finish. With effects
   disabled it uses two consecutive timer intervals instead. */
Boolean effectsEnabled = true;
short deathSilent, deathDelay;

unsigned long DeathAction(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case 1:
        deathNotice = 0;
        if ((**item).data) {
            StartEffect(9001);
            SetItemHandler(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 9150, 19150, 0, displayDepth, false);
            deathSilent = !effectsEnabled;
            StartTimer(item, 60);
            deathDelay = 0;
        }
        return DIALOG_RESOURCE(0x0104, 5300);
    case 6:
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
    case 2:
        CloseAction(DeathAction);
        OpenTrail();
        break;
    case 5:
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

#pragma segment Display

/* The error string at A5 minus 232e preserves this routine name. */
void ImagToBitMap(short resource, short index, SpriteFrame *frame, short depth, Boolean useHandle);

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

void KeepImages(ImageListHandle list, short start, short count)
{
    if ((**list).depth)
        while (count--) {
            PrepareImage(list, start);
            HNoPurge((**list).images[start].data);
            start++;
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

Boolean PictureClick(ItemHandle item, short index);

unsigned long DisplayPicture(ItemHandle item, ItemEvent *event)
{
    ImageListHandle images;
    ImageList *spec;

    images = (ImageListHandle)(**item).data;
    switch (event->kind) {
    case 1:
        if (!images) {
            spec = (ImageList *)event->detail.message;
            if (spec) {
                images = OpenImages(spec->monoID, spec->colorID, spec->first, spec->count, spec->depth);
                (**item).data = (Handle)images;
                KeepImages(images, 0, 1);
            }
        }
        break;
    case 2:
        return PictureClick(item, 0);
    case 4:
        if (images) {
            if (event->detail.where.h)
                SetImageDepth(images, event->detail.where.h);
            DrawImageAt(images, 0, (**item).bounds.left, (**item).bounds.top, srcCopy);
        }
        break;
    case 5:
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

/* Each Imag or Ima4 resource starts with a count and a run of variable-size records.
   A color record with no table offset supplies a palette for those
   that follow. */
typedef struct {
    long size;
    PixMap map;
} ImageRecord;

ImageRecord *paletteSource;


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

#pragma segment Main3

/* The trail is drawn with eight HVof resources. Each pair of signed
   bytes moves a two-pixel square one step from its previous position.
   The alternate counts include the legs on either side of a shortcut. */
typedef struct {
    signed char h, v;
} MapStep;
typedef MapStep **MapPath;

enum {
    firstStretch, greenRiverCutoff, fortBridgerRoute, middleStretch,
    dallesCutoff, fortWallaWallaRoute, finalAlternate, finalNormal
};

MapPath mapPaths[8];
short mapMiles;
short arrivedLandmark = -1;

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

void OpenMapPaths(void)
{
    short path;

    for (path = 0; path < 8; ++path)
        mapPaths[path] = (MapPath)GetResource('HVof', 128 + path);
}

void CloseMapPaths(void)
{
    short path;

    for (path = 0; path < 8; ++path)
        ReleaseResource((Handle)mapPaths[path]);
}

/* The timer watches the saved mileage. A redraw event always repaints,
   including the first draw after a suspended map becomes visible. */
unsigned long UpdateMap(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case 1:
        if ((**item).data) {
            mapMiles = 0;
            StartTimer(item, 15);
            OpenMapPaths();
        }
        break;
    case 6:
        if (mapMiles == (unsigned short)savedGame->totalMiles)
            break;
        mapMiles = savedGame->totalMiles;
        if ((**item).suspendCount)
            break;
        /* Fall through to repaint after a change in mileage. */
    case 4:
        DrawMap();
        break;
    case 5:
        CloseMapPaths();
        StopTimer(item);
        break;
    default:
        return 0;
    }
    return 1;
}

/* Overlay the route on picture 5200 and reopen the trail display
   once per new arrival before the final landmark. */
unsigned long MapPanel(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case 1:
        if ((**item).data) {
            StartTimer(item, 15);
            SetItemHandler(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 5200, 15200, 0, displayDepth, false);
            SetItemHandler(item, 2, UpdateMap, 0);
        }
        return DIALOG_RESOURCE(0x0103, 5200);
    case 6:
        if (displayGame->landmark != arrivedLandmark && displayGame->milesLeft == 0
            && displayGame->landmark < 16 && displayGame->landmark != previousLandmark) {
            arrivedLandmark = displayGame->landmark;
            OpenTrail();
        }
        break;
    case 5:
        StopTimer(item);
        break;
    default:
        return 0;
    }
    return 1;
}

#pragma segment Main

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

/* This notice returns to the trail without paying for the toll road. */
unsigned long NoTollMoney(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case 1:
        if ((**item).data)
            SetDialogKeys(item, 1, 1, -1, -1, -1, -1, 1);
        return DIALOG_RESOURCE(0x010a, 6191);
    case 2:
        ClearDialogKeys();
        OpenTrail();
        break;
    }
    return 1;
}

unsigned long TravelBlocked(ItemHandle, ItemEvent *);
unsigned long ChooseRoute(ItemHandle, ItemEvent *);
unsigned long TimeOutAction(ItemHandle, ItemEvent *);
unsigned long TrailAnimation(ItemHandle, ItemEvent *);
void ResumeTravel(long action, long detail);
void PauseTravel(long action, long detail);

/* A click checks all the wagons before starting travel. A timer
   switches the button to Time Out when the model starts moving. */
unsigned long ContinueAction(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case 1:
        if ((**item).data)
            StartTimer(item, 6);
        return DIALOG_RESOURCE(0x0108, 5710);
    case 2:
        StopEffect();
        if (CheckPartySupplies())
            QueueAction(TravelBlocked);
        else
            ResumeTravel(2, 0);
        break;
    case 6:
        if (displayGame->flags & 2)
            QueueAction(TimeOutAction);
        break;
    case 5:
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
    case 1:
        if (displayGame->landmark == 6)
            return DIALOG_RESOURCE(0x010a, 6270);
        else if (displayGame->landmark == 13)
            return DIALOG_RESOURCE(0x010a, 6280);
        else
            return DIALOG_RESOURCE(0x010a, 6281);
    case 2:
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
            if (displayGame->records[displayGame->slots[localSlot]].cents < 500) {
                QueueAction(NoTollMoney);
                return 1;
            }
            game->records[game->slots[localSlot]].cents -= 500;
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
    case 1:
        if (!(**item).data) {
            for (slot = 0; slot < displayGame->slotCount; ++slot) {
                index = displayGame->slots[slot];
                if (index != 255) {
                    party = &displayGame->records[index];
                    if (party->flags != 0 || !party->supplies[oxen]) {
                        if (!party->supplies[oxen])
                            message = 1;
                        else if (party->flags & 1)
                            message = 1;
                        else if (party->flags & 2)
                            message = 2;
                        else if (party->flags & 4)
                            message = 3;
                        else if (party->flags & 8)
                            message = 4;
                        else if (party->flags & 16)
                            message = 5;
                        else if (party->flags & 32)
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
        return DIALOG_RESOURCE(0x010a, 6190);
    case 2:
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
    case 1:
        if ((**item).data)
            StartTimer(item, 6);
        return DIALOG_RESOURCE(0x0108, 5700);
    case 2:
        PauseTravel(2, 0);
        break;
    case 6:
        if (!(displayGame->flags & 2))
            QueueAction(ContinueAction);
        break;
    case 5:
        StopTimer(item);
        break;
    }
    return 1;
}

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
    if (event->kind == 1) {
        if ((**item).data)
            SetItemHandler(item, 1, TrailAnimation, 0);
        return DIALOG_RESOURCE(0x0102, 5100);
    }
    return 0;
}

#pragma segment Main3

unsigned long RationsPanel(ItemHandle, ItemEvent *);
unsigned long PacePanel(ItemHandle, ItemEvent *);
unsigned long LandmarkCaption(ItemHandle, ItemEvent *);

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
    if (displayGame->flags & 2)
        QueueAction(TimeOutAction);
    else
        QueueAction(ContinueAction);
    QueueAction(PacePanel);
    ClearDialogKeys();
}

#pragma segment Main2

unsigned long SamePace(ItemHandle, ItemEvent *);
unsigned long PaceHelp(ItemHandle, ItemEvent *);
unsigned long SameRations(ItemHandle, ItemEvent *);
unsigned long RationsHelp(ItemHandle, ItemEvent *);
void ChangePace(long action, long pace);
void ChangeRations(unsigned char rations);

/* Buttons one through three correspond to the three model values
   starting at zero. Button four explains the choice. */
unsigned long ChoosePace(ItemHandle item, ItemEvent *event)
{
#pragma unused(item)
    short pace;

    switch (event->kind) {
    case 1:
        return DIALOG_RESOURCE(0x010a, 6050);
    case 2:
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
    case 1:
        if (!(**item).data) {
            GetIndString(text, 3009, displayGame->pace + 1);
            text[1] += 'a' - 'A';
            ParamText(text, 0, 0, 0);
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        }
        return DIALOG_RESOURCE(0x010a, 6051);
    case 2:
        ClearDialogKeys();
        OpenTrail();
        break;
    }
    return 1;
}

unsigned long PaceHelp(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case 1:
        if (!(**item).data)
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        (**item).attributes = helpStyle;
        return DIALOG_RESOURCE(0x010a, 6060);
    case 2:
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

/* Each wagon chooses its own rations. A repeated choice only
   opens the notice and leaves the model alone. */
unsigned long ChooseRations(ItemHandle item, ItemEvent *event)
{
#pragma unused(item)
    /* Dialog buttons begin at one. A signed offset converts the
       selection to the model's zero-based ration number. */
    enum { rationButtonOffset = -1 };

    switch (event->kind) {
    case 1:
        return DIALOG_RESOURCE(0x010a, 6030);
    case 2:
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
    case 1:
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
        return DIALOG_RESOURCE(0x010a, 6031);
    case 2:
        ClearDialogKeys();
        OpenTrail();
        break;
    }
    return 1;
}

unsigned long RationsHelp(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case 1:
        if (!(**item).data)
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        (**item).attributes = helpStyle;
        return DIALOG_RESOURCE(0x010a, 6040);
    case 2:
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

#pragma segment Main3

short displayedRations, storeMode;
unsigned long BuySupplies(ItemHandle, ItemEvent *);
unsigned long StoreUnavailable(ItemHandle, ItemEvent *);
unsigned long TrailDialog(ItemHandle, ItemEvent *);
unsigned long WagonStatus(ItemHandle, ItemEvent *);
void SetButtonIcon(ItemHandle, short, short, Boolean);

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

unsigned long StoreUnavailable(ItemHandle item, ItemEvent *event)
{
    Str255 text;

    switch (event->kind) {
    case 1:
        if (!(**item).data) {
            GetIndString(text, 3024, 1);
            ParamText(text, 0, 0, 0);
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        }
        return DIALOG_RESOURCE(0x010a, 6320);
    case 2:
        ClearDialogKeys();
        CloseAction(StoreUnavailable);
        OpenTrail();
        return 1;
    }
    return 0;
}

/* The left panel tracks the local wagon's ration icon. The timer
   requests a repaint only after the displayed model changes. */
unsigned long RationsPanel(ItemHandle item, ItemEvent *event)
{
    short rations;

    switch (event->kind) {
    case 1:
        if ((**item).data) {
            SetItemHandler(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 5000, 15000, 0, displayDepth, false);
            displayedRations = displayGame->records[displayGame->slots[localSlot]].rations;
            SetButtonIcon(item, 5, 6030 + displayedRations, false);
            StartTimer(item, 8);
        }
        return DIALOG_RESOURCE(0x0101, 5000);
    case 6:
        rations = displayGame->records[displayGame->slots[localSlot]].rations;
        if (rations != displayedRations) {
            displayedRations = rations;
            SetButtonIcon(item, 5, 6030 + displayedRations, true);
        }
        break;
    case 2:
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
    case 5:
        StopTimer(item);
        break;
    }
    return 1;
}

#pragma segment Main2

short speaker = 1;
Str31 talkPrompt, talkLine1, talkLine2;

/* These are two views of the same CD addresses. The fifth status
   name begins at the " to " string. Its bytes can also reach the
   empty string and part of the last dialog parameter. */
union {
    struct {
        Str15 firstFour[4];
        unsigned char to[6], empty[2];
        Str31 lastLine;
    } talk;
    Str15 names[5];
} wagonText = {{{"\p", "\p", "\p", "\p"}, "\p to ", "\p", "\p"}};

/* Address the five Str15 entries at the base of the union. MPW
   scales a short subscript in a word for this view, but uses a
   long offset when subscripting the nested array directly. */
#define statusNames ((Str15 *)&wagonText)
unsigned long TalkOptions(ItemHandle, ItemEvent *);
unsigned long TalkToWagon(ItemHandle, ItemEvent *);

/* Each landmark has three pairs of strings. The even entry is
   the traveler's remark. The odd entry is a portrait letter. */
unsigned long TalkToTraveler(ItemHandle item, ItemEvent *event)
{
    Str255 text;
    short portrait, voice;

    switch (event->kind) {
    case 1:
        if (!(**item).data) {
            (**item).attributes.face = normal;
            (**item).attributes.size = 12;
            GetIndString(text, 3101 + displayGame->landmark, speaker * 2);
            ParamText(text, 0, 0, 0);
        } else {
            GetIndString(text, 3101 + displayGame->landmark, speaker * 2 - 1);
            portrait = text[1] - 'A' + 1;
            SetItemHandler(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 6180 + portrait, 16180 + portrait, 1, displayDepth, false);
            SetItemHandler(item, 2, DisplayPicture, 0);
            SetItemPicture(item, 2, 6180, 16180, 1, displayDepth, false);
            voice = 3100 + displayGame->landmark * 10 + speaker + 10;
            StartEffect(voice);
        }
        return DIALOG_RESOURCE(0x010a, 6080);
    case 5:
        StopEffect();
        return 1;
    }
    return 0;
}

/* With multiple wagons, the model may allow a conversation with
   another player. Otherwise cycle through the local travelers. */
void BeginTalk(void)
{
    if (displayGame->count > 1 && displayGame->option584)
        QueueAction(TalkOptions);
    else {
        if (++speaker > 3)
            speaker = 1;
        CloseAction(TalkToTraveler);
        QueueAction(TalkToTraveler);
    }
}

unsigned long TalkOptions(ItemHandle item, ItemEvent *event)
{
#pragma unused(item)
    Str255 text;

    switch (event->kind) {
    case 1:
        return DIALOG_RESOURCE(0x010a, 6070);
    case 2:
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

#pragma segment Main

/* Format cents as a decimal amount. Callers supply the dollar sign. */
void FormatMoney(long cents, Str255 text)
{
    FormatAmount(cents / 100, text);
    text[++text[0]] = '.';
    text[++text[0]] = cents % 100 / 10 + '0';
    text[++text[0]] = cents % 10 + '0';
}

#pragma segment Main2

/* Cached values for the selected wagon in the status dialog. */
unsigned short statusSlot, statusHealth, statusMembers;
unsigned short memberConditions[5];
unsigned char nameDash[4] = "\p \320";
short refreshWagon, statusOccupation;
long statusMoney;
unsigned short statusSupplies[8];
unsigned char supplySpaces[6] = "\p    ";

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

unsigned long ShowOccupation(ItemHandle item, ItemEvent *event)
{
    unsigned char index;
    Record *party;
    unsigned long handled = true;

    switch (event->kind) {
    case 1:
        if ((**item).data) {
            index = displayGame->slots[statusSlot];
            party = &displayGame->records[index];
            statusOccupation = party->kind + 1;
        }
        break;
    case 4:
        DrawOccupation(item);
        break;
    default:
        handled = false;
    }
    return handled;
}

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
        if (memberConditions[i] != 255)
            GetIndString(text, 3008, memberConditions[i] + 1);
        else
            GetIndString(text, 3007, statusHealth / 35 + 1);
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
    case 1:
        if ((**item).data) {
            StartTimer(item, 60);
            index = displayGame->slots[statusSlot];
            party = &displayGame->records[index];
            statusHealth = party->illnessRisk;
            statusMembers = party->members;
            CopyString(displayGame->leaderNames[statusSlot], statusNames[0]);
            for (i = 0; i < statusMembers; ++i) {
                memberConditions[i] = party->condition[i];
                if (i > 0)
                    CopyString(party->names[i - 1], statusNames[i]);
            }
        }
        break;
    case 6:
        changed = false;
        index = displayGame->slots[statusSlot];
        party = &displayGame->records[index];
        previous = statusHealth;
        statusHealth = party->illnessRisk;
        if (statusHealth != previous)
            changed = true;
        for (i = 0; i < statusMembers; ++i) {
            previous = memberConditions[i];
            memberConditions[i] = party->condition[i];
            if (memberConditions[i] != previous)
                changed = true;
        }
        if (changed && !(**item).suspendCount)
            DrawPartyHealth(item);
        break;
    case 4:
        DrawPartyHealth(item);
        break;
    case 5:
        StopTimer(item);
        break;
    default:
        handled = false;
    }
    return handled;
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
    case 1:
        if ((**item).data) {
            StartTimer(item, 60);
            index = displayGame->slots[statusSlot];
            party = &displayGame->records[index];
            for (i = 0; i < 8; ++i)
                statusSupplies[i] = party->supplies[i];
            statusMoney = party->cents;
        }
        break;
    case 6:
        changed = false;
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
    case 4:
        DrawSupplies(item);
        break;
    case 5:
        StopTimer(item);
        break;
    default:
        handled = false;
    }
    return handled;
}

/* Install the three readouts and invalidate the cached money and
   health when the model resumes with a pending refresh. */
unsigned long WagonStatus(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case 1:
        if ((**item).data) {
            statusSlot = localSlot;
            StartTimer(item, 60);
            SetItemHandler(item, 3, ShowOccupation, 0);
            SetItemHandler(item, 1, ShowSupplies, 0);
            SetItemHandler(item, 2, ShowPartyHealth, 0);
        } else
            (**item).attributes = lossStyle;
        return DIALOG_RESOURCE(0x010a, 6183);
    case 6:
        if (refreshWagon && displayGame->flags != 0) {
            refreshWagon = 0;
            statusMoney = -1;
            statusHealth = -1;
        }
        return 1;
    case 5:
        StopTimer(item);
        return 1;
    }
    return 0;
}

/* A dialog with a list of wagons selects recipients by slot, then
   passes the chosen names to a separate message dialog. */
unsigned char recipients[maxRecords], recipientCount;
short talkSlots[], talkRows;
ListHandle talkList;

unsigned long WagonList(ItemHandle, ItemEvent *);
short FillWagonList(ListHandle, short, short *);
unsigned long WriteToWagons(ItemHandle, ItemEvent *);
void SetItemText(ItemHandle, short, Str255);
void SelectItemText(ItemHandle, short, short, short);

unsigned long TalkToWagon(ItemHandle item, ItemEvent *event)
{
    ItemHandle field;
    Cell cell;
    short i;

    switch (event->kind) {
    case 1:
        if ((**item).data) {
            SetItemSize(item, 3, 12);
            SetItemFace(item, 3, normal);
            SetItemSize(item, 4, 14);
            SetItemFace(item, 4, normal);
            SetItemHandler(item, 3, WagonList, 0);
            field = FindItem(item, 3);
            talkList = (ListHandle)(**field).data;
            talkRows = FillWagonList(talkList, 2, talkSlots);
            SetDialogKeys(item, 3, 3, 2, 0, 31, 0, 1);
        } else
            ParamText(talkPrompt, talkLine1, talkLine2, wagonText.talk.lastLine);
        return DIALOG_RESOURCE(0x010a, 6090);
    case 2:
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
    case 1:
        if ((**item).data)
            SetDialogKeys(item, 2, 2, 1, 0, 31, 0, 0);
        else
            ParamText(talkPrompt, talkLine1, talkLine2, wagonText.talk.lastLine);
        return DIALOG_RESOURCE(0x010a, 6100);
    case 2:
        switch (event->detail.where.h) {
        case 1:
            ItemText(item, 4, message.text);
            if (message.text[0] != 0) {
                message.header.year = displayGame->year;
                message.header.month = displayGame->month;
                message.header.day = displayGame->day;
                message.header.detail = localSlot;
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
    case 5:
        ClearDialogKeys();
        break;
    default:
        return 0;
    }
    return 1;
}

short talkSlots[maxRecords];

#pragma segment Startup

ItemStyle welcomeStyle = {6322, bold, srcOr, 14, 0};

unsigned long SignUp(ItemHandle, ItemEvent *);
unsigned long ChooseDeparture(ItemHandle, ItemEvent *);

/* The welcome panel opens the registration form on Continue. */
unsigned long Welcome(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case 1:
        if ((**item).data) {
            SetDialogKeys(item, 1, 1, 0, 0, 1, 0, 0);
            StartEffect(10001);
        } else
            (**item).attributes = welcomeStyle;
        return DIALOG_RESOURCE(0x010d, 9220);
    case 2:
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

unsigned long NameRequired(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case 1:
        if ((**item).data) {
            SetItemAlignment(item, 2, 1);
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        }
        return DIALOG_RESOURCE(0x020d, 9019);
    case 2:
        ClearDialogKeys();
        CloseAction(NameRequired);
        break;
    }
    return 1;
}

unsigned long OccupationHelp(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case 1:
        (**item).attributes = helpStyle;
        if ((**item).data)
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, 1);
        return DIALOG_RESOURCE(0x020d, 9021);
    case 2:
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
    game->flags = 1;
    displayGame->flags = 1;
    QueueAction(ChooseDeparture);
}

/* The buttons run from March through August. Only March seeds
   accumulated snow. The initial rainfall declines each month. */
unsigned long ChooseDeparture(ItemHandle item, ItemEvent *event)
{
    enum { monthButtonOffset = 1 - 3 };
    MenuHandle menu;

    switch (event->kind) {
    case 1:
        if ((**item).data)
            StartEffect(10002);
        return DIALOG_RESOURCE(0x010d, 9080);
    case 2:
        StopEffect();
        game->month = event->detail.where.h - monthButtonOffset;
        if (game->month == 3)
            game->totalSnow = GameRandom(1200);
        game->totalRain = (8 - game->month) * 100 + GameRandom(100);
        game->condition = 0;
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

void LoadConfiguration(void);
unsigned long PatternItem(ItemHandle, ItemEvent *);
unsigned long ChoiceList(ItemHandle, ItemEvent *);

short limitEditWidth, editWidth;
short journeyIndex;
Boolean journeyEnabled[8];
struct {
    Str15 bySlot[8];
} journeyNames;
long startingCash[8] = {
    160000, 80000, 80000, 120000, 40000, 120000, 80000, 40000
};

/* Item 2 is the wagon leader. Items 3 to 6 hold optional companions.
   Compact the accepted names so a blank field never creates a gap. */
unsigned long SignUp(ItemHandle item, ItemEvent *event)
{
    short i, j, swap;
    short order[10];
    Str255 text;
    Record *party;

    switch (event->kind) {
    case 1:
        if ((**item).data) {
            LoadConfiguration();
            SetItemHandler(item, 7, PatternItem, (unsigned long)&qd.gray);
            SetItemHandler(item, 8, ChoiceList, DIALOG_RESOURCE(0x010d, 9022));
            for (i = 0, j = 0; i < 4; ++i) {
                if (i > 0)
                    j = i + 1;
                SetItemHandler(item, i + 13, DisplayPicture, 0);
                SetItemPicture(item, i + 13, 9010, 19010, j, displayDepth, false);
            }
            /* The CD counts the enabled journeys here, but only
               uses the separate slot search on confirmation. */
            j = 0;
            for (i = 0; i < 8; ++i)
                if (journeyEnabled[i])
                    ++j;
            lobby.kind = 0;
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
                GetIndString(text, 3006, order[i] + 1);
                SetItemText(item, i + 2, text);
            }
        }
        ClearDialogKeys();
        limitEditWidth = 1;
        editWidth = 117;
        return DIALOG_RESOURCE(0x010d, 9020);
    case 2:
        switch (event->detail.where.h) {
        case 9:
            QueueAction(OccupationHelp);
            break;
        case 8:
            lobby.kind = event->detail.where.v - 1;
            break;
        case 1:
            /* The journey supplies a name. The selected occupation
               in lobby.kind independently sets the starting cash. */
            for (i = 0; i < 8; ++i) {
                if (journeyEnabled[i])
                    --journeyIndex;
                if (journeyIndex < 0)
                    break;
            }
            journeyIndex = i;
            ItemText(item, 2, text);
            if (text[0] >= 1 && text[0] <= 15) {
                game->count = 1;
                CopyString(text, lobby.names[0]);
                CopyString(text, game->leaderNames[0]);
                lobby.living = 1;
                party = game->records;
                for (i = 0, j = 1; i < 4; ++i) {
                    ItemText(item, i + 3, text);
                    if (text[0] >= 1 && text[0] <= 15) {
                        CopyString(text, party->names[j - 1]);
                        CopyString(text, lobby.names[j++]);
                        ++lobby.living;
                    }
                }
                party->living = lobby.living;
                party->kind = lobby.kind;
                for (j = 0; j < 8; ++j)
                    party->supplies[j] = lobby.supplies[j];
                party->recipient = sender;
                party->route = senderRoute;
                lobby.cents = startingCash[lobby.kind];
                party->cents = lobby.cents;
                CopyString(journeyNames.bySlot[journeyIndex], lobby.gameName);
                CopyString(journeyNames.bySlot[journeyIndex], game->gameName);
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

#pragma segment Main

/* The original name survives in the error parameter. */
unsigned char filterRoutine[14] = "\pPktAddFilter";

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

#pragma segment Export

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

#pragma segment Startup

Boolean FindService(void);
void ReceiveLobby(Ptr);
/* The store increments this on entry and decrements it on exit. */
short activityDepth;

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
        party->kind = update->kind;
        party->cents = update->cents;
        for (i = 0; i < 8; ++i)
            party->supplies[i] = update->supplies[i];
        party->living = update->living;
        party->recipient = header->source;
        party->route = header->sourceRoute;
        break;
    }
}

#pragma segment Message

typedef struct {
    unsigned char kind, slot;
    Str255 text;
} WagonNote;

/* These MPW headers do not define offsetof. The text starts immediately
   after the kind and sender bytes. */
#define noteTextOffset ((long)&((WagonNote *)0)->text)

unsigned char nextRoutine[10] = "\pNextMsg";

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

#pragma segment Export

/* With the definition below the functions, MPW takes this
   address only on the bad file path. */
unsigned char closeRoutine[];
/* MPW translates the newline escape to a carriage return. */
unsigned char lineBreak[4] = "\p\n";
short exportVolume;
/* The original clears these adjacent counters in pairs. The
   middle four record how much was removed by TrimJournal. */
struct {
    short indexCount, discardedBytes, discardedEntries;
    short discardedLines, previousLine, messageCount;
} changes;
unsigned char *firstMessage;

void ShowWarning(Str255);
void ReportFileError(short, Boolean);
Boolean SkipMessage(unsigned char *);
void FormatMessage(ItemHandle, unsigned char *, short, short *, Message *);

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

void AppendResourceText(short list, short index, TEHandle edit, Boolean newLine)
{
    Str255 text;

    GetIndString(text, list, index);
    AppendJournal(edit, text, newLine);
}

/* Hidden messages advance the record pointer but contribute no text. */
void ExportMessages(TEHandle edit)
{
    unsigned char *entry;
    Message message;
    short i, line;

    entry = firstMessage;
    line = 0;
    for (i = 0; i < changes.messageCount; ++i) {
        if (!SkipMessage(entry)) {
            FormatMessage(0, entry, i, &line, &message);
            AppendJournal(edit, message.text, true);
        }
        entry = NextMsg(entry);
    }
}

void CloseFile(short *file)
{
    if (*file == -1)
        ReportError(-51, closeRoutine);
    FSClose(*file);
    FlushVol(0, exportVolume);
    *file = -1;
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

unsigned char closeRoutine[12] = "\pCloseFile";

#pragma segment Message

unsigned char *endMessages;

typedef struct {
    unsigned char kind, first, second;
} WagonPair;

/* Keep a date heading only when the day has a visible event.
   For a private note the sender and each listed recipient see
   the entry. Other wagons skip it. */
Boolean SkipMessage(unsigned char *entry)
{
    WagonPair *pair;
    short remaining;

    if (*entry == 120) {
        entry = NextMsg(entry);
        while (entry < endMessages) {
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

#pragma segment Main

pascal void EditString(Str255 text, unsigned char start, unsigned char length,
                       ConstStr255Param replacement);

pascal void AppendString(ConstStr255Param suffix, Str255 text)
{
    EditString(text, text[0], 0, suffix);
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

/* Prefix the captain's name with the title from the trail labels. */
void LeaderName(Str255 text, unsigned char slot)
{
    text[0] = 0;
    if (slot == displayGame->captain)
        GetIndString(text, 3018, 10);
    AppendString(displayGame->leaderNames[slot], text);
}

#pragma segment Message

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

unsigned char dateBullet[4] = "\p\245 ";
unsigned char dateComma[4] = "\p, ";
unsigned char dateEnd[4] = "\p \245";

typedef struct {
    unsigned char kind, detail;
    short year;
    unsigned char month, day;
} DateHeading;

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

/* The CD retains a separate Pascal string for each use of ^0.
   An event names a member of this party directly. For other parties
   it identifies someone in the named wagon. */
unsigned char leaderKey[4] = "\p^0", companionKey[4] = "\p^0";
unsigned char wagonKey[4] = "\p^0", personKey[4] = "\p^0";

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

unsigned char localKey[4] = "\p^6", otherKey[4] = "\p^6";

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

unsigned char recipientKey[4] = "\p^5", numberKey[4] = "\p^5";
unsigned char noteKey[4] = "\p^1";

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

typedef struct {
    unsigned char kind, slot, oxen, clothes, wheels, axles;
    short stock, food, fresh;
    long cents;
    unsigned char tongues;
} SupplyNotice;

unsigned char itemsKey[4] = "\p^2";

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

typedef struct {
    unsigned char kind, first, second, items;
    long requested, payment;
} TradeNotice;

unsigned char emptyTradeLabel[2] = "\p";
unsigned char firstKey[4] = "\p^0", secondKey[4] = "\p^3";
unsigned char requestedKey[4] = "\p^2", paymentKey[4] = "\p^4";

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

typedef struct {
    unsigned char kind, slot, choice, reserved;
} Proposal;

unsigned char daysKey[4] = "\p^5", paceKey[4] = "\p^5";
unsigned char groupKey[4] = "\p^5", leaveKey[4] = "\p^6", ruleKey[4] = "\p^5";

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

void JournalEvent(Str255, unsigned char *);
void JournalDecision(Str255, unsigned char *);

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
                game->flags &= ~2;
                message->face = bold;
                break;
            }
        }
    } else if (*entry >= 63 && *entry <= 69) {
        JournalSupplies(text, entry);
        if ((entry[1] & 31) == localSlot) {
            switch (*entry) {
            case 64: case 65: case 66:
                game->flags &= ~2;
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

unsigned char weightKey[4] = "\p^5", trainKey[4] = "\p^0";
unsigned char crossingKey[4] = "\p^5", durationKey[4] = "\p^5";
unsigned char speedKey[4] = "\p^5", captainKey[4] = "\p^6", governmentKey[4] = "\p^5";

typedef struct {
    unsigned char kind, action, choice, reserved;
} Decision;

/* The first byte selects the result or the vote's opening phrase.
   For votes the next two bytes describe the decision and its value. */
void JournalDecision(Str255 text, unsigned char *entry)
{
    Decision *decision;
    Str255 value;

    decision = (Decision *)entry;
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
        case 66:
            if (decision->choice < 17) {
                GetIndString(value, 1507, 9);
                AppendString(value, text);
            }
            GetIndString(value, 3002, decision->choice + 1);
            AppendString(value, text);
            break;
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

unsigned char lossCountKey[4] = "\p^7", membersEnding[4] = "\ps ";
unsigned char oneEnding[4] = "\p ", pluralKey[4] = "\p^5";
unsigned char yourWagon[6] = "\pyour", possessiveEnding[4] = "\p\325s";
unsigned char ownerKey[4] = "\p^6", partKey[4] = "\p^2", rationKey[4] = "\p^5";
unsigned char stopKey[4] = "\p^5", resumeKey[4] = "\p^6", resumedCountKey[4] = "\p^5";
unsigned char startKey[4] = "\p^6", startingCountKey[4] = "\p^5", vanishedKey[4] = "\p^6";

/* Most event records pack the wagon into the low five bits of
   detail and a member, item or count into the high three. Journey
   milestones instead use the whole byte for a slot or landmark. */
void JournalEvent(Str255 text, unsigned char *entry)
{
    short number;
    Str255 value;

    text[0] = 0;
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
        GetIndString(value, 3011, ((entry[1] >> 5) & 7) + 9);
        ReplaceString(partKey, text, value);
    } else if (*entry == 43) {
        GetIndString(text, 1502, *entry - 19);
        GetIndString(value, 3010, ((entry[1] >> 5) & 7) + 1);
        Lowercase(value);
        ReplaceString(rationKey, text, value);
    } else if (*entry == partyGone) {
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

#pragma segment Message

/* Keep a byte offset and a line number for every eighth journal
   record. The panel displays eight lines and caches nearby entries. */
enum { journalBytes = 10240, pageLines = 8, cacheEntries = 18 };

short openedJournal, resumedJournal;
ItemHandle journalPanel, journalItem;
FontInfo journalFont;
short lineHeight;
Message *visibleEntries;
short visibleCount;
unsigned char *pendingHeading;
short pendingIndex;
unsigned long scrollTick;
struct {
    short firstLine, lastPage;
} journalPage;
ControlHandle journalBar;
short *recordOffsets, *lineOffsets;
unsigned char *journalData;
short *entryOffsets;
short totalLines;
short *entryLines;
long lastDate;
GrafPtr trailPort;

/* New records can enter the second queue while the first is drained. */
typedef struct {
    unsigned char *start, *next, *limit;
    short dropped;
} JournalQueue;

JournalQueue *activeJournal, secondQueue, firstQueue;

void ScrollJournal(ItemHandle, short, short);
void AppendEntries(ItemHandle, short, unsigned char *);
void TrimJournal(void);
unsigned long JournalPanel(ItemHandle, ItemEvent *);
unsigned long ScrollAction(ItemHandle, ItemEvent *);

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

    stop = stop < totalLines ? stop : totalLines;
    *count = 0;
    block = changes.indexCount - 1;
    while (block >= 0) {
        if (first >= entryLines[block])
            break;
        --block;
    }
    entry = firstMessage + entryOffsets[block];
    index = block * 8;
    line = entryLines[block];
    while (stop > line) {
        if (ReadEntry(item, true, &entry, &index, &line, destination)) {
            ++*count;
            ++destination;
        }
    }
}

void ReadFollowing(ItemHandle item, short stop, Message *last, Message *destination, short *count)
{
    unsigned char *entry;
    short index, line;

    *count = 0;
    entry = NextMsg(last->data);
    index = last->entryIndex + 1;
    line = last->firstLine + last->lineCount;
    while (stop > line && entry < endMessages) {
        if (ReadEntry(item, false, &entry, &index, &line, destination)) {
            ++destination;
            ++*count;
        }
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

/* Discard the old index and any waiting packets on leaving the panel. */
void ClearJournal(void)
{
    endMessages = firstMessage;
    changes.indexCount = changes.discardedBytes = 0;
    changes.discardedEntries = changes.discardedLines = 0;
    changes.previousLine = changes.messageCount = 0;
    totalLines = 0;
    lastDate = 0;
    firstQueue.next = firstQueue.start;
    secondQueue.next = secondQueue.start;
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
    if (endMessages + length >= firstMessage + journalBytes)
        TrimJournal();
    if (length == 2)
        *(short *)endMessages = *(short *)packet;
    else if (length == 4)
        *(long *)endMessages = *(long *)packet;
    else
        BlockMove((Ptr)packet, (Ptr)endMessages, length);
    if ((changes.messageCount & 7) == 0) {
        entryOffsets[changes.indexCount] = endMessages - firstMessage;
        ++changes.indexCount;
    }
    endMessages += length;
    ++changes.messageCount;
    return packet + payload;
}

typedef struct {
    short length;
    long date;
    unsigned char kind, detail;
    long headingDate;
} JournalHeading;

void AddHeading(long date)
{
    JournalHeading heading;

    heading.date = date;
    heading.length = 10;
    heading.kind = 120;
    heading.detail = 0;
    heading.headingDate = date;
    SaveEntry((unsigned char *)&heading);
    lastDate = date;
}

void ProcessJournal(JournalQueue *queue)
{
    long date;
    unsigned char *packet;

    if (queue->dropped > 0)
        queue->dropped = 0;
    packet = queue->start;
    while (packet < queue->next) {
        date = *(long *)(packet + 2);
        if (date > lastDate)
            AddHeading(date);
        packet = SaveEntry(packet);
    }
    queue->next = queue->start;
}

/* Save arrivals while the other queue is being read. Include any
   records received during that pass before updating the display. */
void UpdateJournal(ItemHandle item)
{
    short oldCount;
    unsigned char *oldEnd;

    if (firstQueue.start != firstQueue.next) {
        oldCount = changes.messageCount;
        oldEnd = endMessages;
        activeJournal = &secondQueue;
        ProcessJournal(&firstQueue);
        activeJournal = &firstQueue;
        if (secondQueue.start != secondQueue.next)
            ProcessJournal(&secondQueue);
        if (item)
            AppendEntries(item, changes.messageCount - (oldCount - changes.discardedEntries),
                          oldEnd - changes.discardedBytes);
    }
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

/* Free about a quarter of the buffer at an eight-record boundary.
   Shift all byte offsets, line numbers and cached records together. */
void TrimJournal(void)
{
    short blocks, i, lines, bytes, records;
    long size;
    unsigned char *start;
    short *offset, *line;
    Message *message;

    blocks = changes.indexCount / 4;
    if (1 > blocks)
        blocks = 1;
    bytes = entryOffsets[blocks];
    lines = entryLines[blocks];
    records = blocks * 8;
    start = firstMessage + bytes;
    size = endMessages - start;
    BlockMove((Ptr)start, (Ptr)firstMessage, size);
    size = (Ptr)&entryLines[changes.indexCount] - (Ptr)&entryLines[blocks];
    BlockMove((Ptr)&entryLines[blocks], (Ptr)entryLines, size);
    BlockMove((Ptr)&entryOffsets[blocks], (Ptr)entryOffsets, size);
    offset = entryOffsets;
    line = entryLines;
    i = changes.indexCount - blocks;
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
    i = 0;
    while (visibleEntries[i].firstLine < 0 && i < visibleCount)
        ++i;
    if (i) {
        size = (visibleCount - i) * sizeof(Message);
        BlockMove((Ptr)&visibleEntries[i], (Ptr)visibleEntries, size);
        visibleCount -= i;
    }
    endMessages -= bytes;
    changes.messageCount -= records;
    totalLines -= lines;
    changes.indexCount -= blocks;
    changes.discardedBytes += bytes;
    changes.discardedEntries += records;
    changes.discardedLines += lines;
    if (!changes.previousLine)
        changes.previousLine = journalPage.firstLine - lines;
    else
        changes.previousLine -= lines;
    journalPage.firstLine -= lines;
    journalPage.lastPage -= lines;
    if (!(**journalItem).suspendCount) {
        SetCtlMax(journalBar, journalPage.lastPage);
        SetCtlValue(journalBar, journalPage.firstLine);
    }
    if (pendingHeading) {
        pendingIndex -= lines;
        if (pendingIndex < 0)
            pendingHeading = 0;
        else
            pendingHeading -= bytes;
    }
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
        endMessages = journalData + (endMessages - firstMessage);
        firstMessage = journalData;
        entryOffsets = recordOffsets;
        entryLines = lineOffsets;
        entry = firstMessage;
        totalLines = 0;
        changes.indexCount = 0;
        changes.messageCount = 0;
        while (entry < endMessages) {
            if ((changes.messageCount & 7) == 0) {
                entryOffsets[changes.indexCount] = entry - firstMessage;
                entryLines[changes.indexCount] = totalLines;
                ++changes.indexCount;
            }
            ReadEntry(journalPanel, false, &entry, &changes.messageCount, &totalLines, &message);
        }
        /* The CD copies the bounds at 0a1a before switching ports. */
        bounds = (**journalItem).bounds;
        GetPort(&saved);
        SetPort(trailPort);
        bottom = totalLines - pageLines < 0 ? 0 : totalLines - pageLines;
        if (!(**journalItem).suspendCount)
            SetCtlMax(journalBar, bottom);
        journalPage.lastPage = bottom;
        ScrollJournal(journalItem, -1, bottom);
        SetPort(saved);
    }
}

/* A page button advances seven lines, leaving one line in common. */
unsigned long ScrollAction(ItemHandle item, ItemEvent *event)
{
    short next;
    ControlHandle control;

    if (event->kind == 2 && event->detail.where.v == event->detail.where.h) {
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

unsigned long MessageAction(ItemHandle item, ItemEvent *event)
{
    short old;
    ItemHandle bar;

    switch (event->kind) {
    case 1:
        if (!(**item).data)
            return DIALOG_RESOURCE(6, 5500);
        SetItemSize(item, 1, 12);
        SetItemHandler(item, 1, JournalPanel, 0);
        bar = FindItem(item, 2);
        if (!(**item).suspendCount)
            ResumeIndexedItem(item, 2);
        (**bar).action = ScrollAction;
        break;
    case 2:
        if (event->detail.where.h == 2 && event->detail.where.v == 129) {
            old = journalPage.firstLine;
            journalPage.firstLine = GetCtlValue(journalBar);
            ScrollJournal(FindItem(item, 1), old, journalPage.firstLine);
        }
        break;
    case 5:
        break;
    default:
        return 0;
    }
    return 1;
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
    index = changes.messageCount - added;
    while (entry < endMessages) {
        if (count == cacheEntries + 1) {
            BlockMove((Ptr)&incoming[1], (Ptr)incoming, cacheEntries * sizeof(Message));
            --count;
        }
        if ((index & 7) == 0)
            entryLines[index / 8] = totalLines;
        if (ReadEntry(item, false, &entry, &index, &totalLines, &incoming[count]))
            ++count;
    }
    oldBottom = journalPage.lastPage;
    journalPage.lastPage = totalLines - pageLines > 0 ? totalLines - pageLines : 0;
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
    } else if (changes.discardedLines && changes.discardedLines > changes.previousLine) {
        ScrollJournal(item, changes.previousLine, journalPage.lastPage);
    } else if (count > 0) {
        if (scrollTick + 900 < TickCount())
            ScrollJournal(item, journalPage.firstLine, journalPage.lastPage);
    }
    changes.discardedBytes = changes.discardedEntries = 0;
    changes.discardedLines = changes.previousLine = 0;
    DisposePtr((Ptr)incoming);
}

typedef struct {
    unsigned short year;
    unsigned char month, day;
    SupplyNotice supplies;
} DatedSupplies;

/* Journal events use kind zero. A new party posts its opening
   inventory on the first timer tick. On closing export the text
   after processing the last arrivals. */
unsigned long JournalPanel(ItemHandle item, ItemEvent *event)
{
    DatedEvent resumed;
    DatedSupplies opening;
    Record *party;

    switch (event->kind) {
    case 1:
        if ((**item).data) {
            journalPanel = item;
            if (firstMessage == endMessages) {
                InitJournalPanel(item);
                openedJournal = 1;
            } else
                RebuildJournal();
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
    case 6:
        UpdateJournal(item);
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
    case 2:
        return 0;
    case 3:
        return 0;
    case 4:
        if (journalPage.lastPage != GetCtlMax(journalBar))
            SetCtlMax(journalBar, journalPage.lastPage);
        if (journalPage.firstLine != GetCtlValue(journalBar))
            SetCtlValue(journalBar, journalPage.firstLine);
        DrawJournal(item, journalPage.firstLine, journalPage.firstLine + pageLines);
        break;
    case 5:
        RemoveHandler(0);
        StopTimer(item);
        UpdateJournal(0);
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

#pragma segment Init

/* All six error parameters preserve the original function name.
   The CD keeps a separate Pascal string for each allocation. */
unsigned char firstQueueError[];
unsigned char secondQueueError[];
unsigned char dataError[];
unsigned char offsetError[];
unsigned char lineError[];
unsigned char cacheError[];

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
    journalData = firstMessage = (unsigned char *)NewPtr(journalBytes + extraBytes);
    if (!firstMessage)
        ReportError(3, dataError);
    recordOffsets = entryOffsets = (short *)NewPtr(indexBytes);
    if (!entryOffsets)
        ReportError(4, offsetError);
    lineOffsets = entryLines = (short *)NewPtr(indexBytes);
    if (!entryLines)
        ReportError(5, lineError);
    visibleEntries = (Message *)NewPtr(cacheEntries * sizeof(Message) + extraBytes);
    if (!visibleEntries)
        ReportError(6, cacheError);
    ClearJournal();
}

unsigned char firstQueueError[18] = "\pInitMessagePanel";
unsigned char secondQueueError[18] = "\pInitMessagePanel";
unsigned char dataError[18] = "\pInitMessagePanel";
unsigned char offsetError[18] = "\pInitMessagePanel";
unsigned char lineError[18] = "\pInitMessagePanel";
unsigned char cacheError[18] = "\pInitMessagePanel";

#pragma segment Game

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

unsigned char pictureRoutine[10] = "\pPictProc";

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

#pragma segment Display

/* Keep one level of saved dialog bindings. The shorter digit limit
   for an edit field can change without disturbing the other fields. */
short activeButton;
ItemHandle activeDialog;
short activeDigits, activeRestrictEntry, activeFields, activeCancel, activeAccept;
short savedButton;
ItemHandle savedDialog;
short savedDigits, savedRestrictEntry, savedFields, savedCancel, savedAccept;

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

#pragma segment Buy

/* DITL 9032 and 9035 report distinct reasons a purchase cannot
   complete. The single OK button restores the store's bindings. */
unsigned long NeedFunds(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case 1:
        if ((**item).data) {
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, -1);
        }
        return DIALOG_RESOURCE(0x020d, 9032);
    case 2:
        RestoreDialogKeys();
        CloseAction(NeedFunds);
        break;
    }
    return 1;
}

unsigned long NeedOxenOrFood(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case 1:
        if ((**item).data) {
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, -1);
        }
        return DIALOG_RESOURCE(0x020d, 9035);
    case 2:
        RestoreDialogKeys();
        CloseAction(NeedOxenOrFood);
        break;
    }
    return 1;
}

unsigned long StoreHelp(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case 1:
        if ((**item).data) {
            SetDialogKeys(item, 1, 1, 0, -1, -1, -1, -1);
            StartEffect(10003);
        }
        return DIALOG_RESOURCE(0x020d, 9031);
    case 2:
        StopEffect();
        RestoreDialogKeys();
        CloseAction(StoreHelp);
        break;
    }
    return 1;
}

short orderAmount;
unsigned char orderItem;
unsigned char noMore[2] = "\p";

/* On a later purchase, insert the word "more" before the supply.
   Item zero is the special oxen message about grazing space. */
unsigned long TooMuch(ItemHandle item, ItemEvent *event)
{
    Str255 quantity, more, name;

    switch (event->kind) {
    case 1:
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
            return DIALOG_RESOURCE(0x020d, 9034);
        return DIALOG_RESOURCE(0x020d, 9033);
    case 2:
        RestoreDialogKeys();
        CloseAction(TooMuch);
        break;
    }
    return 1;
}

/* The first three quantities accept two digits, replacement parts
   one digit and food four. FieldNumber counts only editable items. */
long FieldNumber(ItemHandle item);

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

#pragma segment Display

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
        event.kind = 2;
        bounds = GetItemBounds(dialog, index);
        point.h = bounds.left + 1;
        point.v = bounds.top + 1;
        event.detail.where = point;
        event.modifiers = 0;
        DispatchAtPoint((**dialog).parent, &event);
    }
}

/* Save the sibling link before calling the close handler and
   removing the current child from the list. */
void CloseChildren(ItemHandle item)
{
    ItemEvent event;
    ItemHandle previous;

    if (item) {
        event.kind = 5;
        item = (**item).child;
        while (item) {
            previous = (**item).previous;
            (**item).handle(item, &event);
            DisposeItem(item);
            item = previous;
        }
    }
}

unsigned long EditField(ItemHandle, ItemEvent *);

void SelectField(ItemHandle item, short start, short end)
{
    ItemEvent event;

    event.kind = 7;
    if (EditField(item, &event))
        TESetSelect(start, end, activeEdit);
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

#pragma segment Buy

/* Cents per selling unit. The first percentage applies to the
   starting location, before the first landmark is reached. */
unsigned short basePrices[] = {2000, 1000, 200, 1000, 1000, 1000, 20};
unsigned char storePercent[] = {
    100, 100, 100, 125, 125, 150, 150, 150, 175,
    175, 175, 200, 200, 225, 250, 250, 250, 250
};
short order[7];

unsigned long DrawPrices(ItemHandle item, ItemEvent *event)
{
    ItemStyle saved;
    Str255 text, amount;
    short i, left;

    if (event->kind == 4) {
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

    if (event->kind == 4) {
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

pascal void StringToNum(ConstStr255Param text, long *number);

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
    case 1:
        if ((**item).data) {
            StartTimer(item, 15);
            for (i = 0; i < 7; ++i)
                order[i] = 0;
        }
        break;
    case 6:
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
    case 4:
        DrawOrder(item);
        break;
    case 5:
        StopTimer(item);
        break;
    default:
        handled = 0;
    }
    return handled;
}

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
    case 1:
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
            for (i = 0; i < 7; ++i)
                SetItemAction(item, i + 17, StoreField);
            style.face = bold;
            style.alignment = 1;
            style.size = 14;
            ApplyItemStyle(item, 2, &style);
            SetItemHandler(item, 27, DrawStock, 0);
            SetItemHandler(item, 13, OrderPanel, 0);
            SetItemHandler(item, 24, DrawPrices, 0);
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
            SetItemHandler(item, 1, DisplayPicture, 0);
            SetItemPicture(item, 1, 9030 + picture, 19030 + picture, 0, displayDepth, false);
            if (storeMode)
                SuspendIndexedItem(item, 25);
            else
                SuspendIndexedItem(item, 16);
        } else {
            style.face = normal;
            (**item).attributes = style;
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
        return DIALOG_RESOURCE(0x010d, 9030);
    case 2:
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
    case 5:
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

#pragma segment Display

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

/* Draw the outline with the supplied pen pattern and then restore
   the caller's pen. This item does not own the pattern. */
unsigned long PatternItem(ItemHandle item, ItemEvent *event)
{
    Rect bounds;
    PenState saved;

    switch (event->kind) {
    case 1:
        if (!(**item).data)
            (**item).data = (Handle)event->detail.message;
        break;
    case 2:
        return PictureClick(item, 0);
    case 3:
        return 0;
    case 4:
        bounds = (**item).bounds;
        GetPenState(&saved);
        PenNormal();
        PenPat(&((Pattern *)(**item).data)[0]);
        FrameRect(&bounds);
        SetPenState(&saved);
        break;
    case 5:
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
    case 1:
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
    case 2:
        return PictureClick(item, 0);
    case 3:
        return 0;
    case 4:
        bounds = (**item).bounds;
        if (image) {
            size = GetHandleSize(image);
            if (size > 0) {
                if (size == 128)
                    PlotIcon(&bounds, image);
                else
                    PlotCIcon(&bounds, (CIconHandle)image);
            }
        }
        break;
    case 5:
        if (image) {
            size = GetHandleSize(image);
            if (size != 128)
                DisposeCIcon((CIconHandle)image);
        }
        (**item).data = 0;
        break;
    case 6:
        break;
    default:
        return 0;
    }
    return 1;
}

/* A PICT handle can be purged between draws. Reload it before
   drawing into the item's rectangle. */
unsigned long PictureItem(ItemHandle item, ItemEvent *event)
{
    Rect bounds;
    PicHandle picture;

    switch (event->kind) {
    case 1:
        if (!(**item).data) {
            picture = GetPicture(event->detail.where.h);
            (**item).data = (Handle)picture;
        }
        break;
    case 2:
        return PictureClick(item, 0);
    case 3:
        return 0;
    case 4:
        bounds = (**item).bounds;
        picture = (PicHandle)(**item).data;
        if (picture) {
            LoadResource((Handle)picture);
            DrawPicture(picture, &bounds);
        }
        break;
    case 5:
        (**item).data = 0;
        break;
    case 6:
        break;
    default:
        return 0;
    }
    return 1;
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
                event.kind = 8;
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

void SetItemText(ItemHandle item, short index, Str255 text)
{
    SetItemCharacters(item, index, (Ptr)text + 1, text[0]);
}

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

/* Static text is copied out of the DITL and has its ^0 through ^3
   substitutions applied once when installed. */
unsigned long LabelItem(ItemHandle item, ItemEvent *event)
{
    Handle text;
    Rect bounds;
    ItemStyle saved;

    text = (**item).data;
    switch (event->kind) {
    case 1:
        if (!(**item).data) {
            HLock((Handle)item);
            PtrToHand((Ptr)event->detail.message + 1, &text,
                      *(Ptr)event->detail.message & 255);
            ReplaceParameters(text);
            (**item).data = text;
            HUnlock((Handle)item);
        }
        break;
    case 2:
        return PictureClick(item, 0);
    case 3:
        return 0;
    case 4:
        bounds = (**item).bounds;
        if (text) {
            HLock(text);
            TextBox(*text, GetHandleSize(text), &bounds, UseItemStyle(item, &saved));
            UseItemStyle(0, &saved);
            HUnlock(text);
        }
        break;
    case 5:
        if (text)
            DisposeHandle(text);
        (**item).data = 0;
        break;
    case 6:
        break;
    default:
        return 0;
    }
    return 1;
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
    case 1:
        if (!(**item).data) {
            HLock((Handle)item);
            PtrToHand((Ptr)event->detail.message + 1, &text,
                      *(Ptr)event->detail.message & 255);
            (**item).data = text;
            HUnlock((Handle)item);
        }
        break;
    case 2:
        edit.kind = 7;
        EditField(item, &edit);
        EditField(item, event);
        break;
    case 3:
        if ((**item).action && !(**item).action(item, event))
            return 0;
        return EditField(item, event);
    case 4:
        bounds = (**item).bounds;
        InsetRect(&bounds, -4, -3);
        GetPenState(&pen);
        PenNormal();
        FrameRect(&bounds);
        InsetRect(&bounds, 4, 3);
        EraseRect(&bounds);
        edit.kind = 4;
        if (!EditField(item, &edit) && text) {
            HLock(text);
            TextBox(*text, GetHandleSize(text), &bounds, UseItemStyle(item, &saved));
            UseItemStyle(0, &saved);
            HUnlock(text);
        }
        SetPenState(&pen);
        break;
    case 5:
        edit.kind = 8;
        EditField(item, &edit);
        if (text)
            DisposeHandle(text);
        (**item).data = 0;
        break;
    case 6:
        break;
    default:
        return 0;
    }
    return 1;
}

short trackedPart;
ItemHandle trackedItem;

/* A scrollbar may repeat its action while the mouse is held. Pass
   the part first pressed and the current part to the item action. */
pascal void ControlAction(ControlHandle control, short part)
{
#pragma unused(control)
    ItemEvent event;

    CheckTimers();
    if ((**trackedItem).action) {
        event.kind = 2;
        event.detail.where.v = trackedPart;
        event.detail.where.h = part;
        (**trackedItem).action(trackedItem, &event);
    }
}

unsigned long ControlItem(ItemHandle item, ItemEvent *event)
{
    ControlHandle control;
    long result;
    ItemStyle saved;

    control = (ControlHandle)(**item).data;
    switch (event->kind) {
    case 1:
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
    case 2:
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
    case 3:
        return 0;
    case 4:
        UseItemStyle(item, &saved);
        if (!(**item).suspendCount)
            Draw1Control(control);
        UseItemStyle(0, &saved);
        break;
    case 5:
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
    case 6:
        break;
    default:
        return 0;
    }
    return 1;
}

unsigned long UserItem(ItemHandle item, ItemEvent *event);
unsigned long CustomControl(ItemHandle item, ItemEvent *event);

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
                data += sizeof(Handle);
                bounds = *(Rect *)data;
                OffsetRect(&bounds, (**parent).bounds.left, (**parent).bounds.top);
                (**item).bounds = bounds;
                data += sizeof(Rect);
                kind = *data;
                (**item).kind = kind;
                data += sizeof(char);
                length = *data;
                event.kind = 1;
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

/* A group starts with its first button selected. Walk the children
   in dialog order so only the clicked button retains a check. */
unsigned long ChoiceList(ItemHandle item, ItemEvent *event)
{
    ItemHandle button;
    long i;
    short selected;
    Rect area;

    switch (event->kind) {
    case 1:
        if (!(**item).data) {
            if (event->detail.where.h)
                ReadDialog(item, event->detail.where.h);
        } else {
            BroadcastToChildren(item, event);
            button = FindItem(item, 1);
            SetCtlValue((ControlHandle)(**button).data, 1);
        }
        break;
    case 2:
        selected = DispatchAtPoint(item, event);
        if (selected) {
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
    case 3:
        return 0;
    case 4:
        area = (**qd.thePort->visRgn).rgnBBox;
        UpdateChildren(item, event, &area);
        break;
    case 5:
        CloseChildren(item);
        break;
    case 9:
        SuspendChildren(item);
        break;
    case 10:
        ResumeChildren(item);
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
    case 1:
        if (!(**item).data) {
            cells.left = cells.bottom = 0;
            cells.top = 0;
            cells.right = 1;
            GetFontInfo(&font);
            size.v = font.ascent + font.descent + font.leading;
            view = (**item).bounds;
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
    case 2:
        result = -1;
        if (list) {
            if (LClick(event->detail.where, event->modifiers, list))
                result = 1;
            clicked = LLastClick(list);
            result *= clicked.v + 1;
        }
        break;
    case 3:
        result = 0;
        break;
    case 4:
        bounds = (**item).bounds;
        FrameRect(&bounds);
        bounds.right -= 16;
        MoveTo(bounds.right, bounds.top);
        LineTo(bounds.right, bounds.bottom - 1);
        if (list)
            LUpdate(qd.thePort->visRgn, list);
        break;
    case 5:
        if (list)
            LDispose(list);
        break;
    case 7:
        if (list)
            LActivate(true, list);
        break;
    case 8:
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

Boolean preferColor, hasColorQD;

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

/* The two strip buffers are shared with UnPack. Monochrome
   reflection uses the first buffer alone. */
Handle imageBuffer, secondBuffer;
Boolean reflectImage;

void FreeImageBuffers(void)
{
    if (imageBuffer)
        DisposeHandle(imageBuffer);
    if (secondBuffer)
        DisposeHandle(secondBuffer);
}

void ReflectRows(unsigned char *pixels, long stride, long height, long depth, long width);

unsigned char imageError[];
unsigned char convertError[14] = "\pPMap256To16";

short ReducePixels(unsigned char *source, short height, short stride);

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

Ptr UnpackImage(Ptr source, Ptr pixels);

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

unsigned char imageError[14] = "\pImagToBitMap";

#pragma segment Animator

Boolean colorQuickDraw;
short systemVersion;
short OpenSurface(Animator *animator, short depth, GDHandle device);

/* Preserve the list when changing depth or moving between displays.
   Only a new animator starts with no sprites. */
void InitAnimator(Animator *animator, const Rect *bounds, short purgeable,
                  short depth, GDHandle device)
{
    animator->hasColorQuickDraw = colorQuickDraw;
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

/* Older systems expose the pixel map through the color port. */
PixMapHandle SurfaceMap(GWorldPtr world)
{
    if (systemVersion >= 0x700)
        return GetGWorldPixMap(world);
    return world->portPixMap;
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

void Scriptor(Animator *animator, SpriteState *sprite);
void DrawSprites(Animator *animator, SpriteState *sprite, const Rect *bounds,
                 Boolean drawCurrent);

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

/* Scpt records have a one-byte length and opcode. Only movement
   and loop commands use both of the final two words. */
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
    short unknown;
    unsigned short target;
} ScriptLoop;

/* Both error sites carry a separate copy of this routine's name. */
unsigned char scriptError[10] = "\pScriptor";
unsigned char commandError[10] = "\pScriptor";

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

CGrafPtr savedWorld;
GDHandle savedScreen;
RGBColor surfaceColor = {0xff00, 0xf66d, 0x8997};

pascal void ClearBackground(Rect *clip);
pascal void TransferBits(BitMap *, BitMap *, Rect *, Rect *, short, RgnHandle);
void MaskPixels(PixMapPtr, BitMap *, PixMapPtr, Rect *, Rect *, Rect *, Rect *);
void CopyPixels(PixMapPtr, PixMapPtr, Rect *, Rect *, short, RgnHandle, Rect *);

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
                if (systemVersion >= 0x700) \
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
    if (animator->color) {
        CopyBits((BitMap *)*target, &animator->savedPort->portBits, &clip, &clip, srcCopy, 0);
        UnlockPixels(target);
    } else
        CopyBits(&animator->port.portBits, &animator->savedPort->portBits, &clip, &clip, srcCopy, 0);
    if (systemVersion >= 0x700)
        while (!QDDone(animator->savedPort))
            ;
    if (animator->hasColorQuickDraw) {
        RGBBackColor(&background);
        RGBForeColor(&foreground);
    }
}

#undef DRAW_POSE

pascal void MaskRows(Ptr, Ptr, short, short, short, short);
pascal void CopyRows(Ptr, Ptr, short, short, short, short);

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

#pragma segment UnPack

/* The sample width selects the row, with row zero unused. At three
   bits per sample, for example, eight values fill three bytes. */
short fieldShift[8][8] = {
    {0},
    {0, 1, 2, 3, 4, 5, 6, 7},
    {0, 2, 4, 6},
    {0, 3, 6, 1, 4, 7, 2, 5},
    {0, 4},
    {0, 5, 2, 7, 4, 1, 6, 3},
    {0, 6, 4, 2},
    {0, 7, 6, 5, 4, 3, 2, 1}
};
short fieldByte[8][8] = {
    {0}, {0}, {0},
    {0, 0, 0, 1, 1, 1, 2, 2},
    {0},
    {0, 0, 1, 1, 2, 3, 3, 4},
    {0, 0, 1, 2},
    {0, 0, 1, 2, 3, 4, 5, 6}
};
short fieldsPerGroup[8] = {0, 8, 4, 8, 2, 8, 4, 8};
short bytesPerGroup[8] = {0, 1, 1, 3, 1, 5, 3, 7};
short fieldMask[8] = {0, 1, 3, 7, 15, 31, 63, 127};
unsigned char paletteCount;
unsigned char paletteIndex[256];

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

/* The Main segment supplies the unsigned bit extractor, fixed-
   width run decoder and palette decoder used by the other modes. */
pascal void UnpackFields(const unsigned char *input, unsigned char *output,
                         unsigned short count, unsigned short bits);
pascal unsigned short UnpackRuns(const unsigned char *input, unsigned char *output,
                                 unsigned short count, unsigned short run,
                                 unsigned short previous);
pascal unsigned short IndexDeltas(const unsigned char *input, unsigned char *output,
                                  unsigned short count, unsigned short bits,
                                  const unsigned char *palette);

unsigned char *paletteRows[350];
Boolean swapColors;
unsigned char replaceOne, replaceTwo;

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
        case 1:     /* unsigned palette deltas */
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
            consumed = IndexDeltas(values, dest, width, bits, paletteIndex);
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
        case 3:     /* whole rows and changes to the palette */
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

#undef PACKED_BYTES
#undef READ_PALETTE

#pragma segment Raft

Record raftParty;
Crossing raftDamage;
Boolean raftDrowned[5];
Animator raftAnimator;
SpriteFrame *raftFrames, *raftMasks, *leftBank, *rightBank;
short raftWidth, raftLeft, raftDirection;
Boolean paintSky;
RGBColor raftSky = {0x2600, 0xc900, 0xff00};
RGBColor raftWater = {0, 0, 0xff00};
RGBColor raftBorder = {0xff00, 0xf66d, 0x8997};

unsigned long RaftIntro(ItemHandle item, ItemEvent *event);
void UpdateRaftMarker(SpriteState *sprite);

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
        if (raftParty.condition[i] != dead && GameRandom(100) < chance) {
            raftDamage.drowned[i] = true;
            raftParty.condition[i] = dead;
            raftDrowned[i] = true;
            --raftParty.living;
        }
    }
    if (raftParty.living == 1 && raftParty.condition[0] != dead &&
        GameRandom(100) < chance) {
        raftDamage.drowned[0] = true;
        raftParty.condition[0] = dead;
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

unsigned long RaftDialog(ItemHandle item, ItemEvent *event);

/* The intro loads the resource for a collision before the
   timed handoff to the play area. */
unsigned long RaftIntro(ItemHandle item, ItemEvent *event)
{
    Handle effect;

    switch (event->kind) {
    case 1:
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
        return DIALOG_RESOURCE(0x030d, 9201);
    case 6:
        StopTimer(item);
        QueueAction(RaftDialog);
        break;
    }
    return 1;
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

short rockCount, rockY[3], raftPause;
float rockDrift[3], rockSlope[3];
Boolean rockActive[3];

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

RGBColor raftPanel = {0xff00, 0xf66d, 0x8997};
unsigned char leaderSpace[4] = "\p ";
unsigned char memberSpace[4] = "\p ";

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

#pragma segment Main2

unsigned long RaftLanding(ItemHandle item, ItemEvent *event);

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

#pragma segment Raft

ImageListHandle raftImages, rightImages, leftImages;
short raftTicks, rockCooldown, rockLimit, probeX = -999;
Boolean detailedRaft, raftPaused;
unsigned long raftNextTick;

void CreateRock(void);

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
    case 1:
        if (!(**item).data)
            break;
        StartTimer(item, 0);
        raftImages = OpenImages(10000, 20000, 0, 11, displayDepth);
        rightImages = OpenImages(10001, 20001, 0, 11, displayDepth);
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
    case 6:
        if (!raftPause && !EffectBusy())
            StartEffect(4006);
        if (raftPause == 1 || raftPause == 100) {
            raftPause--;
            reset.kind = 4;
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
    case 4:
        (**item).attributes = lossStyle;
        if ((i = event->detail.where.h) != 0) {
            reset.kind = 5;
            RaftAction(item, &reset);
            i = raftTicks;
            reset.kind = 1;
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
    case 5:
        CloseAnimator(&raftAnimator);
        DisposeImages(raftImages);
        DisposePtr((Ptr)raftFrames);
        DisposeImages(rightImages);
        DisposePtr((Ptr)rightBank);
        DisposeImages(leftImages);
        DisposePtr((Ptr)leftBank);
        StopTimer(item);
        break;
    case 2:
        if (raftPause)
            raftPause = 1;
        break;
    default:
        return 0;
    }
    return 1;
}

#pragma segment Main3

Boolean raftReported;

/* Send the accumulated losses once. After the last wagon finishes,
   the host broadcasts the arrival and the dialog clears the clip. */
unsigned long RaftLanding(ItemHandle item, ItemEvent *event)
{
    Str255 text;
    short waiting;

    switch (event->kind) {
    case 1:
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
        return DIALOG_RESOURCE(0x030d, 9202);
    case 6:
        if (raftReported) {
            waiting = CountFlags(displayGame, -1, 0, 1);
            if (!waiting) {
                Handle effect;
                RgnHandle empty;

                StopTimer(item);
                if (displayGame->host == sender && displayGame->hostRoute == senderRoute) {
                    SendPartyEvent(broadcast, 0, 6, 0, 0, 0);
                    game->flags = 32;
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

#pragma segment Ending

enum { divisionSign = -42 }; /* Signed MacRoman character 0xd6 */

/* STR# 3005 lists the eight occupations in this order. Store twice
   the bonus so that half points can be rounded up using integers. */
short occupationBonus[8] = {2, 4, 4, 2, 6, 3, 5, 7};
long endingScore;
short firstLeader;

void ReadScores(short train);
short QualifyingRank(long score);
short InsertScore(long score, Str255 text);
void OpenScoreFile(short train);
void SaveScores(void);
unsigned long IndividualScorePanel(ItemHandle, ItemEvent *);
unsigned long TrainScorePanel(ItemHandle, ItemEvent *);
unsigned long DrawIndividualScore(ItemHandle, ItemEvent *);
long WagonScore(short slot);

/* When all travelers have died, show the final picture and
   start the timer. Both dismissal and cleanup end the session. */
unsigned long FinalAction(ItemHandle item, ItemEvent *event)
{
    switch (event->kind) {
    case 1:
        deathNotice = 0;
        if (!(**item).data) {
            StopEffect();
            StartEffect(9001);
            DisableItem(GetMHandle(1001), 6);
            DisableItem(GetMHandle(1001), 2);
        } else {
            SetItemHandler(item, 4, PatternItem, (unsigned long)&qd.black);
            SetItemHandler(item, 3, DisplayPicture, 0);
            SetItemPicture(item, 3, 9150, 19150, 0, displayDepth, false);
            StartTimer(item, 60);
        }
        return DIALOG_RESOURCE(0x030d, 9150);
    case 2:
        CloseAction(FinalAction);
        StopEffect();
        EndSession();
        break;
    case 5:
        deathNotice = 0;
        EndSession();
        StopTimer(item);
        break;
    case 6:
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
    case 1:
        if ((**item).data) {
            CloseAction(RaftLanding);
            SetItemHandler(item, 1, DisplayPicture, 0);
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
        return DIALOG_RESOURCE(0x010d, 9090);
    case 2:
        if (event->detail.where.h == 2) {
            displayGame->flags = 0;
            QueueAction(IndividualScorePanel);
        }
        break;
    case 5:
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
        total = party->living * (500 - party->illnessRisk / 35 * 100);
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
        total = (total * occupationBonus[party->kind] + 1) / 2;
    }
    return total;
}

/* STR# 3004 uses one substitution for health and one for each
   point value. Each occurrence below owns a distinct Pascal string. */
unsigned char healthKey[4] = "\p^0";
unsigned char survivorPointsKey[4] = "\p^1";
unsigned char oneWagon[4] = "\p1";
unsigned char wagonPointsKey[4] = "\p^1";
unsigned char oxenPointsKey[4] = "\p^1";
unsigned char partPointsKey[4] = "\p^1";
unsigned char clothingPointsKey[4] = "\p^1";
unsigned char bulletPointsKey[4] = "\p^1";
unsigned char foodPointsKey[4] = "\p^1";
unsigned char freshPointsKey[4] = "\p^1";
unsigned char moneyPointsKey[4] = "\p^1";
unsigned char halfBonus[4] = "\p.5";
unsigned char healthNoteKey[4] = "\p^0";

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

    if (event->kind == 4) {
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

        points = party->living * (500 - party->illnessRisk / 35 * 100);
        total = points;
        FormatAmount(points, text);
        DrawRightAligned(text, right, y);
        FormatAmount(party->living, text);
        GetIndString(label, 3004, 11 + (party->living == 1 ? 8 : 0));
        AppendString(label, text);
        GetIndString(health, 3007, party->illnessRisk / 35 + 1);
        for (i = 1; i <= health[0]; ++i)
            health[i] = (health[i] >= 'A' && health[i] <= 'Z')
                ? health[i] + ('a' - 'A') : health[i];
        ReplaceString(healthKey, text, health);
        FormatAmount(500 - party->illnessRisk / 35 * 100, label);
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
        FormatAmount(occupationBonus[party->kind] / 2, text);
        if (party->kind == 5 || party->kind == 6 || party->kind == 7)
            AppendString(halfBonus, text);
        DrawRightAligned(text, right, y);
        GetIndString(text, 3005, party->kind + 1);
        GetIndString(label, 3004, 6);
        AppendString(label, text);
        DrawRightAligned(text, left, y);
        MoveTo(left + digit, y);
        DrawChar('x');
        MoveTo(left + digit, y + font.descent);
        LineTo(right, y + font.descent);

        total = (total * occupationBonus[party->kind] + 1) / 2;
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

    if (event->kind == 4) {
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

    if (event->kind == 4) {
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
    case 1:
        if ((**item).data) {
            if (displayGame->count <= 8)
                SetItemHandler(item, 2, DrawTrainScore, 0);
            else
                SetItemHandler(item, 2, DrawTrainSummary, 0);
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
                    return DIALOG_RESOURCE(0x010d, 9120);
                endingScore = 0;
                return DIALOG_RESOURCE(0x010d, 9110);
            }
            endingScore = -1;
            return DIALOG_RESOURCE(0x010d, 9140);
        }
    case 2:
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
    case 1:
        if ((**item).data) {
            SetItemHandler(item, 2, DrawIndividualScore, 0);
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
            if (QualifyingRank(endingScore) >= 0)
                return DIALOG_RESOURCE(0x010d, 9100);
            endingScore = 0;
            return DIALOG_RESOURCE(0x010d, 9130);
        }
    case 2:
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

#pragma segment Main2

/* Each configuration stores two 326-byte tables, one for individual
   scores and one for trains. Each record reserves 27 name characters
   after the length byte, followed by a signed long score. */
typedef struct {
    unsigned char name[28];
    long points;
} ScoreEntry;

typedef struct {
    short count, capacity, unknown4;
    ScoreEntry entries[10];
} ScoreList;

ScoreList legends;
short scoreCategory;

void LoadScores(short category, ScoreList *list);
void LockScores(void);
void RefreshScores(short category, ScoreList *list);
void WriteScores(short category, ScoreList *list);
void UnlockScores(void);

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

#pragma segment Attract

/* The title and the list of legends are two dialogs that hand control
   to each other on a timer. Both have an empty substitution string. */
unsigned char legendParameter[2] = "\p";
unsigned char titleParameter[2] = "\p";
ImageListHandle titleImages;
Animator titleAnimator;
SpriteFrame *titleFrames;
/* The CD saves these two values on creation. Neither has a known reader. */
unsigned long titleTime;
Boolean titleFlag;

void RestoreJourney(void);
void InitLegends(ItemHandle item);
unsigned long TitleDialog(ItemHandle item, ItemEvent *event);
unsigned long TitlePicture(ItemHandle item, ItemEvent *event);

/* DITL 9010 puts Load Game and Travel the Trail at items 2 and 3.
   Clicking elsewhere returns to the title. */
unsigned long LegendsDialog(ItemHandle item, ItemEvent *event)
{
    MenuHandle gameMenu;

    switch (event->kind) {
    case 1:
        if (!(**item).data)
            ParamText(legendParameter, 0, 0, 0);
        else {
            ReadScores(0);
            InitLegends(item);
        }
        return DIALOG_RESOURCE(0x010d, 9010);
    case 6:
        if (effectsEnabled) {
            if (!EffectBusy()) {
                StopEffect();
                QueueAction(TitleDialog);
            }
        } else
            QueueAction(TitleDialog);
        break;
    case 2:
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
    case 5:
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
    case 1:
        break;
    case 2:
        return PictureClick(item, 0);
    case 3:
        return 0;
    case 4:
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
    case 5:
    case 6:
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
    SetItemHandler(item, 4, DrawLegends, 0);
    for (i = 0; i < 5; ++i) {
        SetItemHandler(item, 5 + i, DisplayPicture, 0);
        SetItemPicture(item, 5 + i, 9010, 19010, i, displayDepth, false);
    }
    SetItemAlignment(item, 10, 1);
}

/* The title enables Export Trail Log only when the journal has text.
   With sound off the title waits a full minute before showing scores. */
unsigned long TitleDialog(ItemHandle item, ItemEvent *event)
{
    MenuHandle gameMenu, fileMenu;
    Handle text;

    switch (event->kind) {
    case 1:
        if (!(**item).data)
            ParamText(titleParameter, 0, 0, 0);
        else {
            ClearDialogKeys();
            if (effectsEnabled)
                StartTimer(item, 300);
            else
                StartTimer(item, 3600);
            swapColors = false;
            SetItemHandler(item, 1, TitlePicture, 0);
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
        return DIALOG_RESOURCE(0x010d, 9000);
    case 6:
        if (effectsEnabled) {
            if (!EffectBusy()) {
                StopEffect();
                QueueAction(LegendsDialog);
            }
        } else
            QueueAction(LegendsDialog);
        break;
    case 2:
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
    case 5:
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
    case 1:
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
    case 6:
        ServiceSound();
        break;
    case 4:
        reset = event->detail.where.h;
        if (reset) {
            change.kind = 5;
            TitlePicture(item, &change);
            change.kind = 1;
            TitlePicture(item, &change);
        }
        bounds = (**qd.thePort->visRgn).rgnBBox;
        StepAnimator(&titleAnimator, &bounds, false, true);
        break;
    case 5:
        CloseAnimator(&titleAnimator);
        DisposeImages(titleImages);
        DisposePtr((Ptr)titleFrames);
        StopTimer(item);
        break;
    case 2:
        break;
    default:
        return 0;
    }
    return 1;
}

#pragma segment Raft

/* DITL 9200 hosts the playfield in item one. Closing the parent
   clears the QuickDraw clipping region. */
unsigned long RaftDialog(ItemHandle item, ItemEvent *event)
{
    RgnHandle clip;

    switch (event->kind) {
    case 1:
        StopEffect();
        if ((**item).data)
            SetItemHandler(item, 1, RaftAction, 0);
        return DIALOG_RESOURCE(0x030d, 9200);
    case 5:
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

short rockX[3];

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

#pragma segment About

/* About panel and the single-pixel strips used to scroll the credits. */
unsigned char setupDialogGetError[28] = "\pSetupDialog - Get Resource";
unsigned char setupDialogReleaseError[32] = "\pSetupDialog - Release Resource";
long creditTick;
short creditHeight;
Rect creditDestination;
Rect creditSource;
OffscreenPort creditSurface;
Str255 applicationName;
short diskLocked;
short applicationLocked;
short applicationVolume;
short applicationFile;
short showSystemInfo;
Rect creditArea;
Boolean alternateCredits;
short registrationState;
short machineType;
short processorType;
short appleTalkVersion;

void CenterDialog(DialogPtr dialog);
Boolean OpenOffscreenPort(OffscreenPort *surface, Rect *bounds, Boolean clear);
void UnlockDialog(void);
pascal Boolean FilterAboutDialog(DialogPtr dialog, EventRecord *event, short *item);
short PrepareCredits(void);
void DrawAboutDialog(DialogPtr dialog);
void DrawCreditPanel(DialogPtr dialog);
void DrawSystemInfo(void);
void SetAboutRegistration(DialogPtr dialog);
void SetupDialog(DialogPtr dialog);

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
            /* The CD saves the item handle here and never reads this copy. */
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
        SetRect(&creditSource, 0, 0, 190, 1);
        creditDestination = creditArea;
        creditDestination.top = creditDestination.bottom - 1;
    }
    SetPort(saved);
    creditTick = TickCount();
    return error;
}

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
    type = machineType;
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
        NumToString(machineType, text);
        DrawString(text);
    }

    DrawSystemLabel(x, &y, index++, height, gap);
    type = processorType;
    GetIndString(text, 2111, type + 1);
    if (text[0] == 0) {
        type = 0;
        GetIndString(text, 2111, 1);
    }
    MoveTo(x, y);
    DrawString(text);
    if (!type) {
        NumToString(processorType, text);
        DrawString(text);
    }

    DrawSystemLabel(x, &y, index++, height, gap);
    MoveTo(x, y);
    DrawChar((systemVersion >> 8) + '0');
    DrawChar('.');
    DrawChar(((systemVersion >> 4) & 15) + '0');
    if ((systemVersion & 15) != 0) {
        DrawChar('.');
        DrawChar((systemVersion & 15) + '0');
    }

    DrawSystemLabel(x, &y, index++, height, gap);
    NumToString(appleTalkVersion, text);
    MoveTo(x, y);
    DrawString(text);

    DrawSystemLabel(x, &y, index++, height, gap);
    DrawKilobytes(GetApplLimit() - (Ptr)ApplicationZone(), x, y);
    DrawSystemLabel(x, &y, index++, height, gap);
    PurgeSpace(&total, &largest);
    DrawKilobytes(largest, x, y);
    DrawSystemLabel(x, &y, index++, height, gap);
    DrawKilobytes(total, x, y);
    TextFont(savedFont);
    TextSize(savedSize);
    TextFace(savedFace);
}

typedef struct {
    Str31 fields[4];
} Registration;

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
