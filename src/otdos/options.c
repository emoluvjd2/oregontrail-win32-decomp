/* The Options panel can open at the title screen or during a journey.
   Keep edits to the high scores local until the player accepts them. */
#include <stdio.h>
#include <string.h>
#include <ottext.h>
#include "dialog.h"
#include "game.h"
#include "legends.h"
#include "options.h"
#include "otalloc.h"
#include "screen.h"
#include "sound.h"

#ifdef CD
#include <share.h>
#include "startup.h"
FILE *OpenWithRetry(char *path, char *mode, int sharing);
#endif

enum { travelSpeed = 1, huntDuration, legendList };
enum { exportButton = 10, saveButton, creditsButton, exitButton, quitButton,
       doneButton, removeButton, resetButton, cancelButton, helpButton = 5000 };
enum { saveBeforeExit = 101, cancelExit = 103 };
enum { BACK_TO_MENU = -1, RESUME, RETURN_TO_DOS };

int JournalCount(void);
int ExportJournal(void);
char *ChooseSavePath(char *extension);
int SaveGame(struct Game *game, char *path);

int Options(int atTitle, struct Game *game)
{
    int result = RESUME;
    int count;
    struct Dialog *panel, *message;
    int cancel = 0;
    struct Input input;
    struct Legends list;
    char *names[MAX_LEGENDS];
    int i, done, choice;

    grSetMouseStyle(grCTIME, colors[WHITE]);
    panel = LoadDialog("OPTIONS.CTR");
    if (!ReadLegends(&list))
        DefaultLegends(&list);
    for (i = 0; i < MAX_LEGENDS; i++)
        names[i] = list.name[i];
    count = list.count;
    SetList(legendList, panel, list.count, names, 0);
    grDisplayMouse(grSHOW);
    done = 0;
    ShowDialog(panel);
    SelectRadio(travelSpeed, settings.travelSpeed, panel);
    SelectRadio(huntDuration, settings.huntingSeconds, panel);
    grSetEventMask(PRESS_EVENTS);
    grSetMouseStyle(grCARROW, colors[WHITE]);

    do {
        grWaitEvent(&input);
        if ((choice = DialogChoice(&input, panel)) > 0) {
            switch (choice) {
            case exportButton:
                if (JournalCount()) {
                    ExportJournal();
                    ShowDialog(panel);
                } else {
                    message = LoadDialog("NOEXPORT.CTR");
                    RunDialog(message);
                    CloseDialog(message);
                    ShowDialog(panel);
                }
                break;

            case saveButton:
#ifndef DEMO
                if (!atTitle) {
                    SaveJourney(game);
                    ShowDialog(panel);
                } else {
                    message = LoadDialog("NOSAVE.CTR");
                    RunDialog(message);
                    CloseDialog(message);
                    ShowDialog(panel);
                }
#else
                SaveJourney(game);
                ShowDialog(panel);
#endif
                break;

            case creditsButton:
                choice = ShowCredits();
                if (choice == EXIT_GAME) {
                    if (!atTitle)
                        result = BACK_TO_MENU;
                    done = 1;
                } else if (choice == QUIT_TO_DOS) {
                    result = RETURN_TO_DOS;
                    done = 1;
                } else
                    ShowDialog(panel);
                break;

            /* Leaving the current game returns to the opening menu.
               Quitting from the opening menu needs no save prompt. */
            case exitButton:
            case EXIT_GAME:
                if (!atTitle) {
                    if (ConfirmExit(game)) {
                        result = BACK_TO_MENU;
                        done = 1;
                    } else
                        ShowDialog(panel);
                } else {
                    message = LoadDialog("NOEXIT.CTR");
                    RunDialog(message);
                    CloseDialog(message);
                    ShowDialog(panel);
                }
                break;
            case quitButton:
            case QUIT_TO_DOS:
                if (!atTitle) {
                    if (ConfirmExit(game)) {
                        result = RETURN_TO_DOS;
                        done = 1;
                    } else
                        ShowDialog(panel);
                } else {
                    result = RETURN_TO_DOS;
                    done = 1;
                }
                break;

            case doneButton:
                done = 1;
                result = RESUME;
                break;

            case removeButton:
                choice = GetList(legendList, panel);
                RemoveLegend(choice, &list);
                for (i = 0; i < MAX_LEGENDS; i++)
                    names[i] = list.name[i];
                SetList(legendList, panel, count > 0 ? --count : 0, names, 0);
                RefreshList(legendList, panel);
                break;

            case resetButton:
                DefaultLegends(&list);
                for (i = 0; i < MAX_LEGENDS; i++)
                    names[i] = list.name[i];
                count = MAX_LEGENDS;
                SetList(legendList, panel, MAX_LEGENDS, names, 0);
                RefreshList(legendList, panel);
                break;

            case cancelButton:
                done = 1;
                cancel = 1;
                break;

            case helpButton:
                message = LoadDialog("OPTHELP.CTR");
                ShowDialog(message);
                do {
                    grWaitEvent(&input);
                    choice = DialogChoice(&input, message);
                } while (choice <= 0 || choice == QUIT_TO_DOS || choice == EXIT_GAME);
                CloseDialog(message);
                ShowDialog(panel);
                break;
            default:
                break;
            }
        }
    } while (!done);

    if (!cancel) {
        settings.travelSpeed = GetRadio(travelSpeed, panel);
        settings.huntingSeconds = GetRadio(huntDuration, panel);
        WriteSettings();
        WriteLegends(&list);
    }
    CloseDialog(panel);
    grSetEventMask(grENOEVENTS);
    return result;
}

/* The diskettes write the local configuration in place. The CD uses
   the writable game directory and takes an exclusive lock. */
int WriteSettings(void)
{
#ifndef DEMO
    FILE *file;
#ifdef CD
    char path[128];
#endif

    grSetMouseStyle(grCTIME, colors[WHITE]);
#ifdef CD
    strcpy(path, SaveDirectory);
    strcat(path, "OT.CNF");
    file = OpenWithRetry(path, "wb", SH_DENYRW);
    if (file == NULL)
        return -1;
#else
    file = fopen("OT.CNF", "w");
#endif
    fwrite(settings.soundDriver, sizeof(settings.soundDriver), 1, file);
    fwrite(settings.musicDriver, sizeof(settings.musicDriver), 1, file);
    fwrite(&settings.travelSpeed, sizeof(int), 1, file);
    fwrite(&settings.huntingSeconds, sizeof(int), 1, file);
#ifdef CD
    fwrite(&settings.force16, sizeof(int), 1, file);
#endif
    fclose(file);
    grSetMouseStyle(grCARROW, colors[WHITE]);
#endif
    return 0;
}

int ShowCredits(void)
{
    struct GXImage *image;
    struct Dialog *panel;
    struct Input input;
    int choice;

    panel = LoadDialog("CREDITS.CTR");
    ShowDialog(panel);
    LoadImage(&image, "MECC.PCC");
    grDisplayMouse(grHIDE);
    gxVirtualDisplay(image, 0, 0, 245, 300, 394, 336, gxSET);
    gxDestroyVirtual(image);
    FreeMemory(image);
    LoadImage(&image, "BANNER.PCC");
    gxVirtualDisplay(image, 0, 0, 63, 43, 576, 109, gxSET);
    gxDestroyVirtual(image);
    FreeMemory(image);
    grDisplayMouse(grSHOW);

    /* The original waits through the two exit shortcuts even though
       Options also checks for them on return. */
    do {
        grWaitEvent(&input);
        choice = DialogChoice(&input, panel);
    } while (choice <= 0 || choice == QUIT_TO_DOS || choice == EXIT_GAME);
    CloseDialog(panel);
    return choice;
}

/* Offer a last chance to save before closing the journey. */
int ConfirmExit(struct Game *game)
{
    struct Dialog *panel;
    struct Input input;
    int choice;

    panel = LoadDialog("OPTEXT.CTR");
    ShowDialog(panel);
    do {
        choice = 0;
        if (!grGetEvent(&input))
            choice = DialogChoice(&input, panel);
    } while (choice <= 0);
    CloseDialog(panel);

    if (choice == saveBeforeExit)
        SaveJourney(game);
    return choice != cancelExit ? 1 : 0;
}

int SaveJourney(struct Game *game)
{
#ifdef DEMO
    struct Dialog *message;

    message = LoadDialog("NOTIMP.CTR");
    RunDialog(message);
    CloseDialog(message);
#else
    char *path;

    path = ChooseSavePath("GAM");
    if (path != NULL) {
        grSetMouseStyle(grCTIME, colors[WHITE]);
        if (SaveGame(game, path)) {
            /* The original tests the error code but reports no error. */
        }
        grSetMouseStyle(grCARROW, colors[WHITE]);
        FreeMemory(path);
    }
#endif
    return 0;
}

/* Close the gap in both tables. Only names below count are displayed.
   Version 3.0.1 clears the last name directly. Its data still contains
   the same empty string as 3.0, where the code copies it with strcpy. */
int RemoveLegend(int row, struct Legends *list)
{
    char *blank = "";
    int i;

    if (!list->count)
        return 0;
    for (i = row; i < MAX_LEGENDS - 1; i++) {
        strcpy(list->name[i], list->name[i + 1]);
        list->score[i] = list->score[i + 1];
    }
#if defined(CD) || defined(DEMO)
    list->name[MAX_LEGENDS - 1][0] = '\0';
#else
    strcpy(list->name[MAX_LEGENDS - 1], blank);
#endif
    list->count--;
    return 0;
}

/* Copy the original ten scores into an editable list. */
int DefaultLegends(struct Legends *list)
{
    int i;
    char *names[] = { OT_LEGEND_NAMES };
    int scores[] = { OT_LEGEND_SCORES };

    for (i = 0; i < MAX_LEGENDS; i++) {
        strcpy(list->name[i], names[i]);
        list->score[i] = scores[i];
    }
    list->count = MAX_LEGENDS;
    return 0;
}
