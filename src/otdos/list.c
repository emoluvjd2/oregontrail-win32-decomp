/* Scrolling lists used by the journal, guide and saved-game dialogs. */

#include <string.h>
#include "dialog.h"
#include "screen.h"

/* The five tiles run left to right across one scroll bar image. */
enum { UP_TILE, UP_PRESSED_TILE, DOWN_TILE, DOWN_PRESSED_TILE, THUMB_TILE };
#define TILE_X(tile) ((tile) * BAR_WIDTH)

enum {
    UP_ARROW, DOWN_ARROW,
    ARROW_HEIGHT = 14, BAR_WIDTH = 15, THUMB_HEIGHT = 15,
    FIXED_BAR_HEIGHT = 2 * ARROW_HEIGHT + THUMB_HEIGHT,
    TRACK_COLOR = 14, MARGIN = 2
};
enum { SELECTABLE = 1, ROW_COLORS = 2 };

#define LINE_HEIGHT(list) (fonts[(list)->font]->height)
#define VISIBLE_ROWS(list) ((list)->height / LINE_HEIGHT(list))
#define BAR_LEFT(list) ((list)->x + (list)->width)
#define BAR_BOTTOM(list) ((list)->y + (list)->height)
#define TRACK_TOP(list) ((list)->y + ARROW_HEIGHT)
#define TRACK_BOTTOM(list) (BAR_BOTTOM(list) - ARROW_HEIGHT)
#define THUMB_TRAVEL(list) ((list)->height - FIXED_BAR_HEIGHT)

/* Dragging places the thumb one pixel above the mouse. Stop moving
   it when its lower edge reaches the down arrow. */
#define LAST_DRAG_Y(list) (TRACK_BOTTOM(list) - THUMB_HEIGHT + 1)

#define ON_UP_ARROW(list, xPos, yPos) \
    (BAR_LEFT(list) < (xPos) && BAR_LEFT(list) + BAR_WIDTH > (xPos) && \
     (list)->y < (yPos) && TRACK_TOP(list) > (yPos))
#define ON_DOWN_ARROW(list, xPos, yPos) \
    (BAR_LEFT(list) < (xPos) && BAR_LEFT(list) + BAR_WIDTH > (xPos) && \
     TRACK_BOTTOM(list) < (yPos) && BAR_BOTTOM(list) > (yPos))

static int clearTrack;

/* Draw a blank track when every item already fits on the screen. */
int DrawList(struct Control *list, struct GXImage **images)
{
    grDisplayMouse(grHIDE);
    grSetFillStyle(grFSOLID, colors[list->paper], grOPAQUE);
    grSetColor(colors[list->ink]);
    grDrawRect(list->x - 1, list->y - 1, BAR_LEFT(list) + BAR_WIDTH,
          BAR_BOTTOM(list), grFILL | grOUTLINE);
    grDrawRect(list->x - 1, list->y - 1, BAR_LEFT(list), BAR_BOTTOM(list),
          grFILL | grOUTLINE);

    if (list->limit <= VISIBLE_ROWS(list)) {
        grSetFillStyle(grFSOLID, colors[list->paper], grOPAQUE);
        grDrawRect(BAR_LEFT(list), TRACK_TOP(list),
              BAR_LEFT(list) + BAR_WIDTH, TRACK_BOTTOM(list),
              grFILL | grOUTLINE);
    } else
        PositionThumb(list, images);
    ReleaseArrow(list, images, DOWN_ARROW);
    ReleaseArrow(list, images, UP_ARROW);
    DrawRows(list);
    grDisplayMouse(grSHOW);
    return 0;
}

int UpdateList(struct Control *list, struct GXImage **images)
{
    DrawRows(list);
    if (list->limit > VISIBLE_ROWS(list))
        PositionThumb(list, images);
    return 0;
}

/* Only a scrolling list accepts clicks in the extra strip to its right. */
int InsideList(struct Control *list)
{
    int x, y;

    grGetMousePos(&x, &y);
    if (list->limit <= VISIBLE_ROWS(list)) {
        if (list->x > x || BAR_LEFT(list) < x ||
            list->y > y || BAR_BOTTOM(list) < y)
            return 0;
    } else {
        if (list->x > x || BAR_LEFT(list) + BAR_WIDTH < x ||
            list->y > y || BAR_BOTTOM(list) < y)
            return 0;
    }
    return 1;
}

/* A click on a row returns the control number, while scrolling alone
   leaves the dialog open. The selected row is stored in cursor. */
int TrackList(struct Control *list, struct GXImage **images)
{
    int lastVisibleRow, x, y, choice;
    int done, rows, row, arrow;
    struct Input input;

    done = 0;
    choice = 0;
    grSetEventMask(grEALLMOUSE);
    rows = VISIBLE_ROWS(list);
    if (list->limit <= rows) {
        /* With no scroll bar, dragging can only select an existing row. */
        rows = list->limit;
        lastVisibleRow = rows - 1;
        grGetMousePos(&x, &y);
        if ((y - list->y) / LINE_HEIGHT(list) < rows &&
            (list->active & SELECTABLE)) {
            list->cursor = (y - list->y) / LINE_HEIGHT(list) + list->firstRow;
            DrawRows(list);
            choice = list->number;
        }
        while (!done && (list->active & SELECTABLE)) {
            grWaitEvent(&input);
            if ((input.mask & (grELRELEASE | grERRELEASE)) &&
                !(input.state & MOUSE_BUTTONS))
                done = 1;
            if (!(input.state & MOUSE_BUTTONS))
                done = 1;
            if ((input.mask & grEMOUSEMOVE) && !done && list->y <= input.cury) {
                row = (input.cury - list->y) / LINE_HEIGHT(list);
                if (row < list->limit) {
                    if (row + list->firstRow != list->cursor) {
                        list->cursor = row + list->firstRow;
                        DrawRows(list);
                    }
                }
            }
        }
    } else {
        /* The longer list also scrolls when the pointer leaves the box.
           Keep the index of the bottom row in step with firstRow. */
        lastVisibleRow = list->firstRow + rows - 1;
        arrow = ListArrow(list);
        if (arrow >= 0) {
            TrackArrow(list, images, &lastVisibleRow, arrow);
            return 0;
        }
        if (InsideTrack(list)) {
            TrackThumb(list, images);
            return 0;
        }
        grGetMousePos(&x, &y);
        if ((y - list->y) / LINE_HEIGHT(list) < rows) {
            list->cursor = (y - list->y) / LINE_HEIGHT(list) + list->firstRow;
            DrawRows(list);
            choice = list->number;
        }
        while (!done && (list->active & SELECTABLE)) {
            grWaitEvent(&input);
            if (input.mask & grEMOUSEMOVE) {
                /* Dragging above or below the box walks the selection
                   to the edge, then scrolls one row at a time. */
                if (list->y <= input.cury) {
                    row = (input.cury - list->y) / LINE_HEIGHT(list);
                    if (row < rows) {
                        if (row + list->firstRow != list->cursor) {
                            list->cursor = row + list->firstRow;
                            DrawRows(list);
                        }
                    } else if (list->cursor - list->firstRow < rows - 1) {
                        list->cursor++;
                        DrawRows(list);
                    } else if (list->cursor - list->firstRow >= rows - 1 &&
                               list->limit - 1 > lastVisibleRow) {
                        list->firstRow++;
                        list->cursor++;
                        lastVisibleRow++;
                        PositionThumb(list, images);
                        DrawRows(list);
                    }
                } else if (list->cursor > list->firstRow) {
                    list->cursor--;
                    DrawRows(list);
                } else if (list->cursor <= list->firstRow && list->firstRow > 0) {
                    list->firstRow--;
                    list->cursor--;
                    lastVisibleRow--;
                    PositionThumb(list, images);
                    DrawRows(list);
                }
            }
            if ((input.mask & (grELRELEASE | grERRELEASE)) &&
                !(input.state & MOUSE_BUTTONS))
                done = 1;
            if (!(input.state & MOUSE_BUTTONS))
                done = 1;
        }
    }
    grSetEventMask(PRESS_EVENTS);
    grClearEvents();
    return choice;
}

/* A miss here can still be a click on the track or a list row. */
int ListArrow(struct Control *list)
{
    int x, y;

    grGetMousePos(&x, &y);
    if (ON_DOWN_ARROW(list, x, y))
        return DOWN_ARROW;
    if (ON_UP_ARROW(list, x, y))
        return UP_ARROW;
    return -1;
}

/* While the pointer stays over the pressed arrow, repeat the scroll.
   Moving off the arrow restores its normal image without ending the drag. */
int TrackArrow(struct Control *list, struct GXImage **images,
               int *lastVisibleRow, int arrow)
{
    int done;
    long status;
    int x, y, rows, upPressed, downPressed;
    struct Input input;

    done = 0;
    rows = VISIBLE_ROWS(list);
    upPressed = 0;
    downPressed = 0;
    do {
        status = grGetMousePos(&x, &y);
        if (arrow == DOWN_ARROW && ON_DOWN_ARROW(list, x, y)) {
            if (!downPressed) {
                PressArrow(list, images, arrow);
                downPressed = 1;
            }
            if (list->firstRow < list->limit - rows) {
                list->firstRow++;
                (*lastVisibleRow)++;
                PositionThumb(list, images);
                DrawRows(list);
            }
        }
        if (arrow == UP_ARROW && ON_UP_ARROW(list, x, y)) {
            if (!upPressed) {
                PressArrow(list, images, arrow);
                upPressed = 1;
            }
            if (list->firstRow > 0) {
                list->firstRow--;
                (*lastVisibleRow)--;
                PositionThumb(list, images);
                DrawRows(list);
            }
        }
        /* With no queued event, poll the mouse again so a held arrow
           continues to scroll even while the pointer stays still. */
        status = grGetEvent(&input);
        if (status)
            continue;
        if ((input.mask & grEMOUSEMOVE) && !done) {
            if (arrow == DOWN_ARROW) {
                if (ON_DOWN_ARROW(list, x, y)) {
                    if (!downPressed) {
                        PressArrow(list, images, arrow);
                        downPressed = 1;
                    }
                } else if (downPressed) {
                    ReleaseArrow(list, images, arrow);
                    downPressed = 0;
                }
            }
            if (arrow == UP_ARROW) {
                if (ON_UP_ARROW(list, x, y)) {
                    if (!upPressed) {
                        PressArrow(list, images, arrow);
                        upPressed = 1;
                    }
                } else if (upPressed) {
                    ReleaseArrow(list, images, arrow);
                    upPressed = 0;
                }
            }
        }
        if ((input.mask & (grELRELEASE | grERRELEASE)) &&
            !(input.state & MOUSE_BUTTONS))
            done = 1;
        if (!(input.state & MOUSE_BUTTONS))
            done = 1;
    } while (!done);
    ReleaseArrow(list, images, arrow);
    grSetEventMask(PRESS_EVENTS);
    grClearEvents();
    return 0;
}

/* Exclude the arrow at each end of the bar. */
int InsideTrack(struct Control *list)
{
    int mouseX, mouseY;

    grGetMousePos(&mouseX, &mouseY);
    if (BAR_LEFT(list) > mouseX || BAR_LEFT(list) + BAR_WIDTH < mouseX ||
        TRACK_TOP(list) > mouseY || TRACK_BOTTOM(list) < mouseY)
        return 0;
    return 1;
}

/* Redraw just the thumb during the drag. The rows change on release. */
int TrackThumb(struct Control *list, struct GXImage **images)
{
    int done, rows;
    int mouseX, mouseY;
    long status;
    struct Input input;

    done = 0;
    /* Never used, so this line is a best guess. TrackArrow starts the
       same way but needs the count. Borland drops the division yet
       still clears DX for it, as the original game does. */
    rows = VISIBLE_ROWS(list);
    grDisplayMouse(grHIDE);
    do {
        grGetMousePos(&mouseX, &mouseY);
        /* Position zero starts one pixel below the upper arrow.
           On the boundary itself the thumb stays put. */
        if (LAST_DRAG_Y(list) > mouseY && TRACK_TOP(list) < mouseY) {
            int position = mouseY - (TRACK_TOP(list) + 1);
            if (position != list->scrollPosition) {
                list->scrollPosition = position;
                DrawThumb(list, images);
            }
        } else {
            if (LAST_DRAG_Y(list) <= mouseY &&
                list->scrollPosition != THUMB_TRAVEL(list)) {
                list->scrollPosition = THUMB_TRAVEL(list);
                DrawThumb(list, images);
            }
            if (TRACK_TOP(list) > mouseY && list->scrollPosition > 0) {
                list->scrollPosition = 0;
                DrawThumb(list, images);
            }
        }
        /* An empty queue leaves the drag in progress. The game checks
           for a release first, then accepts any event with no buttons
           down, even if it missed the release itself. */
        status = grGetEvent(&input);
        if (status)
            continue;
        if ((input.mask & (grELRELEASE | grERRELEASE)) &&
            !(input.state & MOUSE_BUTTONS))
            done = 1;
        if (!(input.state & MOUSE_BUTTONS))
            done = 1;
    } while (!done);
    grDisplayMouse(grSHOW);
    ScrollToThumb(list, images);
    grSetEventMask(PRESS_EVENTS);
    grClearEvents();
    return 0;
}

/* First truncate the thumb position to a whole percent. Multiplying by
   the row range gives hundredths of a row, so 50 rounds to the nearest row. */
int ScrollToThumb(struct Control *list, struct GXImage **images)
{
    long travel = THUMB_TRAVEL(list);
    long range = list->limit - VISIBLE_ROWS(list);

    list->firstRow = ((list->scrollPosition * 100L / travel) * range + 50) / 100;
    DrawRows(list);
    PositionThumb(list, images);
    return 0;
}

/* Moving by rows truncates both divisions. After a drag the thumb can
   snap back a pixel or more when the game redraws the chosen row. */
int PositionThumb(struct Control *list, struct GXImage **images)
{
    long travel = THUMB_TRAVEL(list);
    long range = list->limit - VISIBLE_ROWS(list);

    list->scrollPosition = (list->firstRow * 100L / range) * travel / 100;
    DrawThumb(list, images);
    return 0;
}

int PressArrow(struct Control *list, struct GXImage **images, int arrow)
{
    if (arrow == DOWN_ARROW) {
        grDisplayMouse(grHIDE);
        gxVirtualDisplay(images[list->image], TILE_X(DOWN_PRESSED_TILE), 0,
                       BAR_LEFT(list) + 1, TRACK_BOTTOM(list) + 1,
                       BAR_LEFT(list) + BAR_WIDTH - 1, BAR_BOTTOM(list) - 1,
                       0);
        grDisplayMouse(grSHOW);
    } else {
        grDisplayMouse(grHIDE);
        gxVirtualDisplay(images[list->image], TILE_X(UP_PRESSED_TILE), 0,
                       BAR_LEFT(list) + 1, list->y,
                       BAR_LEFT(list) + BAR_WIDTH - 1, TRACK_TOP(list) - 1,
                       0);
        grDisplayMouse(grSHOW);
    }
    return 0;
}

/* Restore the normal tile without repainting the whole list. */
int ReleaseArrow(struct Control *list, struct GXImage **images, int arrow)
{
    if (arrow == DOWN_ARROW) {
        grDisplayMouse(grHIDE);
        gxVirtualDisplay(images[list->image], TILE_X(DOWN_TILE), 0,
                       BAR_LEFT(list) + 1, TRACK_BOTTOM(list) + 1,
                       BAR_LEFT(list) + BAR_WIDTH - 1, BAR_BOTTOM(list) - 1,
                       0);
        grDisplayMouse(grSHOW);
    } else {
        grDisplayMouse(grHIDE);
        gxVirtualDisplay(images[list->image], TILE_X(UP_TILE), 0,
                       BAR_LEFT(list) + 1, list->y,
                       BAR_LEFT(list) + BAR_WIDTH - 1, TRACK_TOP(list) - 1,
                       0);
        grDisplayMouse(grSHOW);
    }
    return 0;
}

int DrawRows(struct Control *list)
{
    int i = 0;
    int left, right, top, bottom;
    int rows = VISIBLE_ROWS(list);
    int y = list->y;
    int blank = 0;
    char *text;
    char shortened[128];

    txSetFont(fonts[list->font]);
    txGetViewPort(&left, &top, &right, &bottom);
    txSetViewPort(0, 0, 639, 479);
    if (list->limit < rows) {
        blank = rows - list->limit;
        rows = list->limit;
    }
    grDisplayMouse(grHIDE);
    while (i < rows) {
        /* Lists borrow an array of strings from the caller. A journal
           row begins with the index of its text color. */
        text = list->content.items[list->firstRow + i];
        if (i + list->firstRow == list->cursor && (list->active & SELECTABLE)) {
            txSetColor(colors[list->paper], colors[list->ink]);
            grSetFillStyle(grFSOLID, colors[list->ink], grOPAQUE);
            grDrawRect(list->x, y, BAR_LEFT(list) - 1, y + LINE_HEIGHT(list) - 1,
                  grFILL);
        } else {
            if (list->active & ROW_COLORS) {
                txSetColor(colors[*text], colors[list->paper]);
                text++;
            } else
                txSetColor(colors[list->ink], colors[list->paper]);
            grSetFillStyle(grFSOLID, colors[list->paper], grOPAQUE);
            grDrawRect(list->x, y, BAR_LEFT(list) - 1, y + LINE_HEIGHT(list) - 1,
                  grFILL);
        }

        /* Shorten a copy until the ellipsis fits in the current font. */
        if (txStrWidth(text) + MARGIN >= list->width) {
            strcpy(shortened, text);
            while (txStrWidth(shortened) + MARGIN >= list->width) {
                shortened[strlen(shortened) - 1] = '\0';
                shortened[strlen(shortened) - 1] = '.';
                shortened[strlen(shortened) - 2] = '.';
                shortened[strlen(shortened) - 3] = '.';
            }
            text = shortened;
        }
        txPutString(text, list->x + MARGIN, y);
        y += LINE_HEIGHT(list);
        i++;
    }
    if (blank) {
        grSetFillStyle(grFSOLID, colors[list->paper], grOPAQUE);
        grDrawRect(list->x, y, BAR_LEFT(list) - 1, y + LINE_HEIGHT(list) * blank - 1,
              grFILL);
    }
    txSetViewPort(left, top, right, bottom);
    grDisplayMouse(grSHOW);
    return 0;
}

/* Erase the exposed track above and below the thumb as it moves. */
int DrawThumb(struct Control *list, struct GXImage **images)
{
    int y = list->y + list->scrollPosition + ARROW_HEIGHT;

    grDisplayMouse(grHIDE);
    grSetFillStyle(grFSOLID, colors[TRACK_COLOR], grOPAQUE);
    grSetColor(black);
    if (list->scrollPosition)
        grDrawRect(BAR_LEFT(list), TRACK_TOP(list),
              BAR_LEFT(list) + BAR_WIDTH, y, grFILL | grOUTLINE);
    if (list->scrollPosition + THUMB_HEIGHT + 1 < list->height - ARROW_HEIGHT)
        grDrawRect(BAR_LEFT(list), y + THUMB_HEIGHT,
              BAR_LEFT(list) + BAR_WIDTH, TRACK_BOTTOM(list),
              grFILL | grOUTLINE);
    gxVirtualDisplay(images[list->image], TILE_X(THUMB_TILE), 0,
                   BAR_LEFT(list) + 1, y, BAR_LEFT(list) + BAR_WIDTH - 1,
                   y + THUMB_HEIGHT, 0);
    grDisplayMouse(grSHOW);
    return 0;
}

/* If a shorter list now fits in the box, the next refresh must erase
   the old thumb. Keep the selected row in view when the list is longer. */
void SetList(int number, struct Dialog *panel, int count, char **items, int row)
{
    int i;
    struct Control *list;

    for (i = 0; i < panel->controlCount; i++) {
        if (panel->controls[i]->kind == LIST_BOX &&
            panel->controls[i]->number == number) {
            list = panel->controls[i];
            if (list->limit > VISIBLE_ROWS(list)) {
                if (VISIBLE_ROWS(list) >= count)
                    clearTrack = 1;
                else
                    clearTrack = 0;
            } else
                clearTrack = 0;
            list->limit = count > 0 ? count : 0;
            list->content.items = items;
            if (row + 1 > VISIBLE_ROWS(list)) {
                list->firstRow = row - VISIBLE_ROWS(list) + 1;
                list->cursor = row;
            } else {
                list->firstRow = 0;
                list->cursor = row;
            }
        }
    }
}

/* The cursor is the selected item, even if it has scrolled out of view. */
int GetList(int number, struct Dialog *panel)
{
    int i;

    for (i = 0; i < panel->controlCount; i++)
        if (panel->controls[i]->kind == LIST_BOX &&
            panel->controls[i]->number == number)
            return panel->controls[i]->cursor;
    return -1;
}

/* A shorter replacement list may need its old scroll bar erased. */
int RefreshList(int number, struct Dialog *panel)
{
    int i;

    for (i = 0; i < panel->controlCount; i++) {
        if (panel->controls[i]->kind == LIST_BOX &&
            panel->controls[i]->number == number) {
            if (clearTrack)
                return DrawList(panel->controls[i], panel->images);
            else
                return UpdateList(panel->controls[i], panel->images);
        }
    }
    return -1;
}

/* Report the current window into the list, including its row capacity. */
int ListRows(int number, struct Dialog *panel, int *first, int *rows)
{
    int i;

    for (i = 0; i < panel->controlCount; i++) {
        if (panel->controls[i]->kind == LIST_BOX &&
            panel->controls[i]->number == number) {
            *first = panel->controls[i]->firstRow;
            *rows = VISIBLE_ROWS(panel->controls[i]);
            return panel->controls[i]->firstRow;
        }
    }
    return -1;
}
