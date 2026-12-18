#ifndef ITEMS_H
#define ITEMS_H

/* The window translates Macintosh events to these item messages.
   The open and close messages also manage each item's storage. */
enum {
    openItem = 1, clickItem, keyItem, drawItem, closeItem, tickItem,
    activateItem, deactivateItem, suspendEvent, resumeEvent
};

/* An action that opens a dialog returns its style in the high word
   and the dialog resource number in the low word. */
#define DIALOG_RESOURCE(style, id) (((unsigned long)(style) << 16) | (id))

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
