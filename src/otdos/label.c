/* Static text and panels in .CTR dialogs. */

#include "dialog.h"
#include "screen.h"

enum { FILLED, OUTLINED };

int DrawLabel(struct Control *label)
{
    int width, left;

    grDisplayMouse(grHIDE);
    txSetFont(fonts[label->font]);
    txSetAlign(txLEFT, txTOP);
    txSetColor(colors[label->ink], colors[label->paper]);

    /* The file gives an anchor point. Genus always draws from the left. */
    width = txStrWidth(label->content.text);
    if (label->frame == ALIGN_LEFT)
        left = label->x;
    else if (label->frame == ALIGN_CENTER)
        left = label->x - width / 2;
    else
        left = label->x - width;
    txPutString(label->content.text, left, label->y);
    grDisplayMouse(grSHOW);
    return 0;
}

/* A panel uses either its solid fill or just its border. */
int DrawRectangle(struct Control *rectangle)
{
    int style;

    switch (rectangle->scan) {
    case FILLED:
        style = grFILL;
        break;
    case OUTLINED:
        style = grOUTLINE;
        break;
    }

    grDisplayMouse(grHIDE);
    grSetColor(colors[rectangle->ink]);
    grSetFillStyle(grFSOLID, colors[rectangle->ink], grOPAQUE);
    grDrawRect(rectangle->x, rectangle->y,
          rectangle->x + rectangle->width, rectangle->y + rectangle->height,
          style);
    grDisplayMouse(grSHOW);
    return 0;
}
