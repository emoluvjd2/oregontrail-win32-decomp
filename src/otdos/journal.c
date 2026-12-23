/* The journal is a circular text buffer. The list keeps pointers to
   entries in chronological order even when the text wraps around. */
#include <stdio.h>
#include <string.h>
#include "dialog.h"
#include "screen.h"
#include "otalloc.h"

#ifdef CD
#include <share.h>
FILE *OpenWithRetry(char *path, char *mode, int sharing);
#endif

char *ChooseSavePath(char *extension);

#define JOURNAL_BYTES 36000U
enum { MAX_LINES = 600 };
static char *buffer;
/* Save files include one more offset than the 600 visible lines. */
static char *line[MAX_LINES + 1];
static char *next;
static int count;

int OpenJournal(void)
{
    buffer = AllocateMemory(JOURNAL_BYTES);
    count = 0;
    next = buffer;
    return 0;
}

int CloseJournal(void)
{
    FreeMemory(buffer);
    return 0;
}

void ShowJournal(struct Dialog *panel, int number)
{
    int row = 0;

    if (count)
        row = count - 1;
    SetList(number, panel, count, line, row);
}

int AddLine(struct Dialog *panel, int number, char *text, int style);
void AppendLine(char *text, int style);

/* Follow the latest entry if the list already shows the bottom.
   A player reading earlier entries keeps the current scroll position. */
int AddLine(struct Dialog *panel, int number, char *text, int style)
{
    int first, rows, end;

    ListRows(number, panel, &first, &rows);
    end = first + rows;
    if (end == count) {
        AppendLine(text, style);
        if (end >= count)
            end = count - 1;
        SetList(number, panel, count, line, end);
        RefreshList(number, panel);
    } else {
        AppendLine(text, style);
        SetList(number, panel, count, line, first + rows - 1);
        RefreshList(number, panel);
    }
    return 0;
}

/* Each line has a style byte before its text and a NUL at the end.
   Discard old pointers if their text will be overwritten. */
void AppendLine(char *text, int style)
{
    int i;

    if (count) {
        if (next + strlen(text) + 2 >= buffer + JOURNAL_BYTES)
            next = buffer;
        while (next + strlen(text) + 2 >= line[0] && next <= line[0]) {
            for (i = 0; i < count - 1; i++)
                line[i] = line[i + 1];
            count--;
        }
    }
    if (count == MAX_LINES) {
        for (i = 0; i < count - 1; i++)
            line[i] = line[i + 1];
    } else
        count++;

    line[count - 1] = next;
    *next++ = style;
    strcpy(next, text);
    next += strlen(text) + 1;
}

/* Save offsets relative to the buffer so the game can restore the
   pointers after loading the journal at a different address. */
int WriteJournal(FILE *file)
{
#ifndef DEMO
    long offset;
    int i;

    fwrite(buffer, 1, JOURNAL_BYTES, file);
    for (i = 0; i <= MAX_LINES; i++) {
        offset = (long)line[i] - (long)buffer;
        fwrite(&offset, sizeof(offset), 1, file);
    }
    offset = (long)next - (long)buffer;
    fwrite(&offset, sizeof(offset), 1, file);
    fwrite(&count, sizeof(count), 1, file);
#endif
    return 0;
}

/* Rebuild the in-memory pointers from the saved byte offsets. */
int ReadJournal(FILE *file)
{
#ifndef DEMO
    long offset;
    int i;

    fread(buffer, 1, JOURNAL_BYTES, file);
    for (i = 0; i <= MAX_LINES; i++) {
        fread(&offset, sizeof(offset), 1, file);
        line[i] = buffer + offset;
    }
    fread(&offset, sizeof(offset), 1, file);
    next = buffer + offset;
    fread(&count, sizeof(count), 1, file);
#endif
    return 0;
}

int ExportJournal(void)
{
#ifdef DEMO
    struct Dialog *panel;

    panel = LoadDialog("NOTIMP.CTR");
    RunDialog(panel);
    CloseDialog(panel);
#else
    FILE *file;
    char *path;
    int i;

    if ((path = ChooseSavePath("TXT")) != NULL) {
        grSetMouseStyle(grCTIME, colors[WHITE]);
#ifdef CD
        if ((file = OpenWithRetry(path, "wt", SH_DENYRW)) != NULL) {
#else
        if ((file = fopen(path, "wt")) != NULL) {
#endif
            /* Omit the style byte in a plain text export. */
            for (i = 0; i < count; i++)
                fprintf(file, "%s\n", line[i] + 1);
            fclose(file);
        }
        grSetMouseStyle(grCARROW, colors[WHITE]);
        FreeMemory(path);
    }
#endif
    return 0;
}

int JournalCount(void)
{
    return count;
}
