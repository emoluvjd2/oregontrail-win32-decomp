#ifndef ITEMS_H
#define ITEMS_H

/* The window translates Macintosh events to these item messages.
   The open and close messages also manage each item's storage. */
enum { openItem = 1, clickItem, keyItem, drawItem, closeItem, tickItem, activateItem, deactivateItem, suspendEvent, resumeEvent };

/* A panel returns its style in the high word and dialog ID in the low
   word. The low byte of the style indexes displayPanels. The high byte
   is the stacking level. An overlapping panel at the same level closes,
   while one at a lower level waits until the new panel closes. */
#define DIALOG_RESOURCE(style, id) (((unsigned long)(style) << 16) | (id))

enum {
    journalStyle = 0x0006,
    rationsStyle = 0x0101,
    trailStyle = 0x0102,
    mapStyle = 0x0103,
    sceneStyle = 0x0104,
    captionStyle = 0x0105,
    statusStyle = 0x0107,
    continueStyle = 0x0108,
    paceStyle = 0x0109,
    centerStyle = 0x010a,
    riverSingle = 0x010c,
    fullWindowStyle = 0x010d,
    overlayStyle = 0x020d,
    crossingSceneStyle = 0x0304,
    crossingCaptionStyle = 0x0305,
    crossingWaitStyle = 0x030a,
    riverTrain = 0x030c,
    foregroundStyle = 0x030d
};

/* Display sends the same event to a dialog and its children. Each
   child has a handler for drawing and an action for user input. */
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

#endif
