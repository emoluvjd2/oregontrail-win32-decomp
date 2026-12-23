#ifndef DIALOG_H
#define DIALOG_H

#include "genus.h"

/* The .CTR files in OREGON.GXL describe panels, labels and controls.
   DialogChoice returns a positive control number when an input is handled. */
enum {
    BUTTON = 8, RADIO_BUTTON = 9, LABEL = 10, EDIT_FIELD = 11,
    RECTANGLE = 12, LIST_BOX = 14
};

/* The .CTR command numbers double as the control types in memory.
   Only the fields read by the corresponding drawing and input routines
   are meaningful. An image contains one or more frames stacked vertically. */
struct Control {
    int height, width;
    int x, y;
    int frame;              /* Text uses this slot for justification. */
    int image;
    int kind;
    int number;
    int group;              /* Radio buttons within a group share a choice. */
    int scan;               /* Button shortcut, edit mode or rectangle style. */
    int font;
    int limit;              /* Character limit or number of list items. */
    int cursor;             /* Character position or selected list row. */
    int firstRow;           /* Index of the first visible list item. */
    int scrollPosition;     /* Distance in pixels from the top of the track. */
    int active;             /* Input focus for a field, display mode for a list. */
    int ink, paper;
    union {
        char *text;        /* The dialog owns the label or edit buffer. */
        char **items;      /* The caller owns the list of row strings. */
    } content;
    int (*accept)(int key, struct Control *field);
};

/* The loader creates an array only when its count is nonzero.
   A negative button number selects a nested dialog by name. */
struct Dialog {
    int controlCount;
    struct Control **controls;
    int imageCount;
    struct GXImage **images;
    int nameCount;
    char **names;
};

enum { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT };
enum { EXIT_GAME = 30000, QUIT_TO_DOS = 30001 };

struct Dialog *LoadDialog(char *name);
int CloseDialog(struct Dialog *dialog);
int ShowDialog(struct Dialog *dialog);
int DialogChoice(struct Input *input, struct Dialog *dialog);
int RunDialog(struct Dialog *dialog);

/* TLINK assigns each overlay's entry points in declaration order. */
void SelectRadio(int group, int number, struct Dialog *dialog);
int GetRadio(int group, struct Dialog *dialog);
int TrackButton(struct Control *button, struct GXImage **images);
int DrawButton(struct Control *button, struct GXImage **images);
int PressButton(struct Control *button, struct GXImage **images);
int FlashButton(struct Control *button, struct GXImage **images);
int SetButton(int number, int frame, struct Dialog *dialog);

int DrawList(struct Control *list, struct GXImage **images);
int InsideList(struct Control *list);
int TrackList(struct Control *list, struct GXImage **images);
int ListArrow(struct Control *list);
int TrackArrow(struct Control *list, struct GXImage **images,
               int *lastVisibleRow, int arrow);
int PressArrow(struct Control *list, struct GXImage **images, int arrow);
int ReleaseArrow(struct Control *list, struct GXImage **images, int arrow);
int DrawRows(struct Control *list);
int UpdateList(struct Control *list, struct GXImage **images);
void SetList(int number, struct Dialog *panel, int count, char **items, int row);
int GetList(int number, struct Dialog *panel);
int PositionThumb(struct Control *list, struct GXImage **images);
int InsideTrack(struct Control *list);
int TrackThumb(struct Control *list, struct GXImage **images);
int DrawThumb(struct Control *list, struct GXImage **images);
int ScrollToThumb(struct Control *list, struct GXImage **images);
int RefreshList(int number, struct Dialog *panel);
int ListRows(int number, struct Dialog *panel, int *first, int *rows);

int DrawField(struct Control *field);
int SelectField(int number, struct Dialog *dialog);
int NextField(struct Dialog *dialog);
int CursorRight(struct Control *field);
int Backspace(struct Control *field);
int DeleteChar(struct Control *field);
int InsertChar(struct Control *field, char key);
char *FieldText(int number, struct Dialog *dialog);
int SetFieldText(int number, struct Dialog *dialog, char *text);
int BlinkCursor(struct Dialog *dialog);
int PreviousField(struct Dialog *dialog);
int CursorLeft(struct Control *field);
int ShowField(int number, struct Dialog *dialog);
int SetFieldFilter(int number, struct Dialog *dialog,
                   int (*accept)(int key, struct Control *field));

int DrawLabel(struct Control *label);
int DrawRectangle(struct Control *rectangle);

#endif
