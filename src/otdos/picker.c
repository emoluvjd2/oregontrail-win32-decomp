/* File dialogs for saved games and journal exports. */
#include <bios.h>
#include <ctype.h>
/* The game calls the library routines for both character tests. */
#undef isalpha
#undef isdigit
#include <dir.h>
#include <dos.h>
#include <string.h>
#include "dialog.h"
#include "otalloc.h"
#include "screen.h"
#include "startup.h"

enum { OPEN_DIR = 1, CHANGE_DRIVE, ACCEPT_FILE, CANCEL_FILE, FILES = 99, FILE_NAME };
enum { FOLDER = 0, FILE_SELECTED = 4, LIST_BYTES = 30000, CLICK_TIME = 1000 };
enum { BIOS_FLOPPY_COUNT = 0xc0, GET_LOGICAL_DRIVE = 0x440e, DOS_CALL = 0x21 };
#define EXTRA_CHARS "_^$~!#%&-{}()@'`"

static char **files;
static int count;
static struct Dialog *panel;
static int buttonState;

char *ChooseOpenPath(char *extension);
int ReadDirectory(char *extension);
char *ChooseSavePath(char *extension);
int AcceptFile(int key, struct Control *field);
int AcceptName(int key, struct Control *field);
int ValidName(char *name);

/* Both dialogs keep these fields together on the stack. Grouping
   them in one record is inferred from the matching field offsets. */
struct FileSelection {
    long lastClick;
    int lastRow, row, original;
    char *directory, *saved, *path;
    int done, choice;
};

/* The two file dialogs use the same actions. A directory entry has
   a leading space and angle brackets. A file has two leading spaces. */
#define IS_FILE(index) (files[index][1] == ' ')
#define ENTER_DIRECTORY() \
    do { \
        files[file.row][strlen(files[file.row] + 1)] = 0; \
        chdir(files[file.row] + 2); \
        ReadDirectory(extension); \
    } while (0)

/* Cycle through drives without putting up the DOS disk error dialog.
   With one floppy drive, ask DOS whether it is acting as A or B. */
#define NEXT_DRIVE() \
    do { \
        showDiskErrors = 0; \
        chdir(file.saved); \
        FreeMemory(file.saved); \
        drive = getdisk(); \
        found = 0; \
        do { \
            do { \
                if (++drive == 26) \
                    drive = 0; \
                if (drive == 1 && !(biosequip() & BIOS_FLOPPY_COUNT)) \
                    drive++; \
                if (!drive && !(biosequip() & BIOS_FLOPPY_COUNT)) { \
                    _AX = GET_LOGICAL_DRIVE; \
                    _BL = 1; \
                    geninterrupt(DOS_CALL); \
                    if (!(_FLAGS & 1) && _AL > 1) \
                        drive = 1; \
                } \
                setdisk(drive); \
                if (getdisk() == drive) \
                    found = 1; \
            } while (!found); \
            driveNotReady = 0; \
            file.saved = getcwd(NULL, MAXPATH); \
        } while (driveNotReady); \
        ReadDirectory(extension); \
    } while (0)

#define OPEN_BUTTONS() \
    do { \
        file.row = GetList(FILES, panel); \
        if (IS_FILE(file.row)) { \
            if (buttonState != FILE_SELECTED) { \
                SetButton(OPEN_DIR, 4, panel); \
                SetButton(ACCEPT_FILE, 2, panel); \
                buttonState = FILE_SELECTED; \
            } \
        } else if (buttonState != FOLDER) { \
            SetButton(OPEN_DIR, 0, panel); \
            SetButton(ACCEPT_FILE, 5, panel); \
            buttonState = FOLDER; \
        } \
    } while (0)

#define SELECT_FILE() \
    do { \
        file.directory = getcwd(NULL, MAXPATH); \
        file.path = AllocateMemory(strlen(file.directory) + strlen(files[file.row] + 2) + 5); \
        strcpy(file.path, file.directory); \
        if (file.path[strlen(file.path) - 1] != '\\') \
            strcat(file.path, "\\"); \
        strcat(file.path, files[file.row] + 2); \
        FreeMemory(file.directory); \
        file.done = 1; \
    } while (0)

char *ChooseOpenPath(char *extension)
{
    struct FileSelection file;
    int drive, found;
    struct Input input;

    file.lastRow = -1;
    file.lastClick = 0;
    grSetMouseStyle(grCTIME, colors[WHITE]);
    buttonState = 1;
    file.original = getdisk();
    file.saved = getcwd(NULL, MAXPATH);
#ifdef CD
    if (SaveDirectory[0]) {
        if (SaveDirectory[1] == ':')
            setdisk(SaveDirectory[0] - 'A');
        chdir(SaveDirectory);
    }
#endif
    files = AllocateMemory(LIST_BYTES);
    panel = LoadDialog("GETFILE.CTR");
    SetList(FILES, panel, 0, files, 0);
    ShowDialog(panel);
    ReadDirectory(extension);
    OPEN_BUTTONS();
    file.done = 0;
    do {
        if (!grGetEvent(&input)) {
            file.choice = DialogChoice(&input, panel);
            file.row = GetList(FILES, panel);
            switch (file.choice) {
            case -1:
            case 0:
            case EXIT_GAME:
            case QUIT_TO_DOS:
                break;
            case OPEN_DIR:
                if (!IS_FILE(file.row)) {
                    ENTER_DIRECTORY();
                    file.lastRow = -1;
                }
                break;
            case CHANGE_DRIVE:
                NEXT_DRIVE();
                file.lastRow = -1;
                showDiskErrors = 1;
                break;
            case ACCEPT_FILE:
                if (IS_FILE(file.row))
                    SELECT_FILE();
                break;
            case CANCEL_FILE:
                file.path = NULL;
                file.done = 1;
                break;
            case FILES:
                /* A second click within one second opens the selected row. */
                if (gxElapsedTime(file.lastClick) < CLICK_TIME && file.lastRow == file.row) {
                    if (!IS_FILE(file.row)) {
                        ENTER_DIRECTORY();
                        file.lastRow = -1;
                    } else
                        SELECT_FILE();
                } else {
                    file.lastClick = gxGetTime();
                    file.lastRow = file.row;
                }
                break;
            default:
                break;
            }
            OPEN_BUTTONS();
        }
        BlinkCursor(panel);
    } while (!file.done);
    chdir(file.saved);
    FreeMemory(file.saved);
    setdisk(file.original);
    CloseDialog(panel);
    FreeMemory(files);
    return file.path;
}

/* Saving requires text in the filename field, even with a row selected. */
#define SAVE_BUTTONS() \
    do { \
        file.row = GetList(FILES, panel); \
        if (IS_FILE(file.row)) { \
            if (buttonState != FILE_SELECTED) { \
                SetButton(OPEN_DIR, 4, panel); \
                buttonState = FILE_SELECTED; \
            } \
        } else if (buttonState != FOLDER) { \
            SetButton(OPEN_DIR, 0, panel); \
            buttonState = FOLDER; \
        } \
        if (strlen(FieldText(FILE_NAME, panel))) \
            SetButton(ACCEPT_FILE, 6, panel); \
        else \
            SetButton(ACCEPT_FILE, 7, panel); \
    } while (0)

char *ChooseSavePath(char *extension)
{
    struct FileSelection file;
    int drive, found;
    struct {
        struct Dialog *badName, *readOnly, *overwrite;
    } notice;
    struct ffblk entry;
    struct Input input;
    /* The 14-byte buffer must also hold two spaces and a
       terminator. A full 8.3 name can overrun it by one byte. */
    char selected[14];

    file.lastRow = -1;
    file.lastClick = 0;
    grSetMouseStyle(grCTIME, colors[WHITE]);
    buttonState = 1;
    file.original = getdisk();
    file.saved = getcwd(NULL, MAXPATH);
#ifdef CD
    if (SaveDirectory[0]) {
        if (SaveDirectory[1] == ':')
            setdisk(SaveDirectory[0] - 'A');
        chdir(SaveDirectory);
    }
#endif
    files = AllocateMemory(LIST_BYTES);
    if (strlen(extension)) {
        panel = LoadDialog("PUTFILE2.CTR");
        SetFieldFilter(FILE_NAME, panel, AcceptName);
    } else {
        panel = LoadDialog("PUTFILE1.CTR");
        SetFieldFilter(FILE_NAME, panel, AcceptFile);
    }
    /* The warning dialogs borrow the file panel's images. */
    notice.overwrite = LoadDialog("OVERWRTE.CTR");
    notice.overwrite->images = panel->images;
    notice.readOnly = LoadDialog("READONLY.CTR");
    notice.readOnly->images = panel->images;
    notice.badName = LoadDialog("BADFNAME.CTR");
    notice.badName->images = panel->images;
    SetList(FILES, panel, 0, files, 0);
    ShowDialog(panel);
    ReadDirectory(extension);
    SAVE_BUTTONS();
    file.done = 0;
    do {
        if (!grGetEvent(&input)) {
            file.choice = DialogChoice(&input, panel);
            file.row = GetList(FILES, panel);
            switch (file.choice) {
            case -1:
            case 0:
            case EXIT_GAME:
            case QUIT_TO_DOS:
                break;
            case OPEN_DIR:
                if (!IS_FILE(file.row))
                    ENTER_DIRECTORY();
                break;
            case CHANGE_DRIVE:
                NEXT_DRIVE();
                showDiskErrors = 1;
                break;
            case ACCEPT_FILE:
                if (strlen(FieldText(FILE_NAME, panel))) {
                    if (strlen(extension) || ValidName(FieldText(FILE_NAME, panel))) {
                        file.directory = getcwd(NULL, MAXPATH);
                        file.path = AllocateMemory(strlen(file.directory) + strlen(FieldText(FILE_NAME, panel)) + strlen(extension) + 5);
                        strcpy(file.path, file.directory);
                        if (file.path[strlen(file.path) - 1] != '\\')
                            strcat(file.path, "\\");
                        strcat(file.path, FieldText(FILE_NAME, panel));
                        if (strlen(extension)) {
                            strcat(file.path, ".");
                            strcat(file.path, extension);
                        }
                        FreeMemory(file.directory);

                        /* DOS may find a directory with the requested
                           name even when no regular file matches. */
                        if (!findfirst(file.path, &entry, 0)) {
                            if (RunDialog(notice.overwrite) == 1) {
                                ShowDialog(panel);
                                FreeMemory(file.path);
                                file.path = NULL;
                            } else
                                file.done = 1;
                        } else if (!findfirst(file.path, &entry, FA_DIREC)) {
                            RunDialog(notice.readOnly);
                            ShowDialog(panel);
                            FreeMemory(file.path);
                            file.path = NULL;
                        } else
                            file.done = 1;
                    } else {
                        RunDialog(notice.badName);
                        ShowDialog(panel);
                    }
                }
                break;
            case CANCEL_FILE:
                file.path = NULL;
                file.done = 1;
                break;
            case FILES:
                /* Double-clicking a file copies its name into the field. */
                if (gxElapsedTime(file.lastClick) < CLICK_TIME && file.lastRow == file.row) {
                    if (!IS_FILE(file.row)) {
                        ENTER_DIRECTORY();
                        file.lastRow = -1;
                    } else {
                        strcpy(selected, files[file.row]);
                        if (strlen(extension))
                            *strchr(selected, '.') = 0;
                        SetFieldText(FILE_NAME, panel, selected + 2);
                        ShowField(FILE_NAME, panel);
                    }
                } else {
                    file.lastClick = gxGetTime();
                    file.lastRow = file.row;
                }
                break;
            default:
                break;
            }
            if (!file.done)
                SAVE_BUTTONS();
        }
        BlinkCursor(panel);
    } while (!file.done);
    chdir(file.saved);
    FreeMemory(file.saved);
    setdisk(file.original);
    CloseDialog(panel);
    CloseDialog(notice.overwrite);
    CloseDialog(notice.readOnly);
    CloseDialog(notice.badName);
    FreeMemory(files);
    return file.path;
}

/* The table grows up from the beginning of the allocation. The strings
   grow down from its end. Two leading spaces distinguish a file from
   a directory, which the dialog displays in angle brackets. */
int ReadDirectory(char *extension)
{
    char *next = (char *)files + LIST_BYTES - 5;
    char *directory;
    int skip;
    struct ffblk entry;
    char label[128];

    grSetMouseStyle(grCTIME, colors[WHITE]);
    directory = getcwd(NULL, MAXPATH);
    count = 0;
    if (strlen(directory) > 3) {
        next -= strlen("..") + 4;
        files[count++] = next;
        strcpy(next, " <..>");
    }
    grDisplayMouse(grHIDE);
    if (!findfirst("*.*", &entry, FA_DIREC)) {
        do {
            if (entry.ff_attrib & FA_DIREC) {
                if (strcmp(entry.ff_name, ".") && strcmp(entry.ff_name, "..")) {
                    next -= strlen(entry.ff_name) + 4;
                    files[count++] = next;
                    strcpy(next, " <");
                    strcat(next, entry.ff_name);
                    strcat(next, ">");
                }
            } else {
                if (strlen(extension)) {
                    /* The original assumes a dot when filtering files. */
                    if (!strcmp(strchr(entry.ff_name, '.') + 1, extension)) {
                        next -= strlen(entry.ff_name) + 3;
                        files[count++] = next;
                        strcpy(next, "  ");
                        strcat(next, entry.ff_name);
                    }
                } else {
                    next -= strlen(entry.ff_name) + 3;
                    files[count++] = next;
                    strcpy(next, "  ");
                    strcat(next, entry.ff_name);
                }
            }
        } while (next - (char *)&files[count] > 20 && !findnext(&entry));
    }

    /* Show as much of the end of the current path as fits in the box. */
    grSetFillStyle(grFSOLID, brown, grOPAQUE);
    grDrawRect(150, 170, 450, 185, grFILL);
    txSetFont(fonts[0]);
    txSetAlign(txLEFT, txTOP);
    txSetColor(black, brown);
    strcpy(label, directory);
    skip = 1;
    while (txStrWidth(label) > 300) {
        strcpy(label, "...");
        strcat(label, directory + skip++);
    }
    txPutString(label, 150, 170);
    FreeMemory(directory);
    SetList(FILES, panel, count, files, 0);
    RefreshList(FILES, panel);
    grSetMouseStyle(grCARROW, colors[WHITE]);
    grDisplayMouse(grSHOW);
    return 0;
}

/* The dialog supplies the extension, so the user types only the base. */
int AcceptName(int key, struct Control *field)
{
    if (isalpha((char)key) || isdigit((char)key) || strchr(EXTRA_CHARS, (char)key))
        return 1;
    return 0;
}

/* A name with a user-supplied extension can include a period. */
int AcceptFile(int key, struct Control *field)
{
    if (isalpha((char)key) || isdigit((char)key) || strchr(EXTRA_CHARS ".", (char)key))
        return 1;
    return 0;
}

/* Reject the device names checked by the original, then enforce DOS
   limits of eight characters for the name and three for the extension. */
int ValidName(char *name)
{
    int base;

    if (!stricmp(name, "CLOCK$"))
        return 0;
    if (!stricmp(name, "CON"))
        return 0;
    if (!stricmp(name, "AUX"))
        return 0;
    if (!stricmp(name, "COM1"))
        return 0;
    if (!stricmp(name, "COM2"))
        return 0;
    if (!stricmp(name, "COM3"))
        return 0;
    if (!stricmp(name, "COM4"))
        return 0;
    if (!stricmp(name, "LPT1"))
        return 0;
    if (!stricmp(name, "LPT2"))
        return 0;
    if (!stricmp(name, "NUL"))
        return 0;
    if (!stricmp(name, "PRN"))
        return 0;

    if (strchr(name, '.')) {
        base = strchr(name, '.') - name;
        if (strchr(strchr(name, '.') + 1, '.'))
            return 0;
        if (!base || base + 1 == strlen(name) || base > 8 || strlen(name) - base > 4)
            return 0;
    } else if (strlen(name) > 8)
        return 0;
    return 1;
}
