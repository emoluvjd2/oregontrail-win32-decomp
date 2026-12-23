/* Resident entry point for the DOS game. The drivers and overlays use
   the same graphics archive and the same saved drive and directory. */
#include <dir.h>
#include <direct.h>
#include <dos.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ottext.h>
#include "dialog.h"
#include "game.h"
#include "otalloc.h"

/* Borland's startup code reads this word before calling main.
   All three originals request a 16 KiB stack. */
unsigned _stklen = 16 * 1024;

/* These definitions precede the headers that declare the shared names.
   Borland allocates uninitialized data in reverse order of first
   declaration. Startup loads three of the four apparent font slots. */
struct Archive archive;
int screenDepth;
char palette256[256][3], palette16[16][3];
int imageMemory;
void *xmsBuffer, *musicDriver, *instrumentBank;
struct Settings settings;
int white, black, brown;
int colors[16];
struct Font *fonts[4];
struct Sample beep;
int soundEnabled, musicEnabled;
char originalDirectory[MAXPATH];
int originalDrive;
#if defined(CD) || defined(DEMO)
char SaveDirectory[128];
struct Product product;
#endif

#include "product.h"
#include "screen.h"
#include "sound.h"
#include "startup.h"

enum { intro = 1, options, quit, play };
enum { backToMenu = -1, leaveGame = 1, arrived, died, rafting };
enum { BEEP_RATE = 9000 };
#define CD_DELUXE 900L

void ShowSplash(void);
int OpenJournal(void);
int CloseJournal(void);
int ShowTitle(void);
int ShowIntro(void);
/* The title screen passes only the menu flag. There is no active game
   to save or abandon in that branch of Options. */
int Options();
int PlayGame(struct Game *game);
int RaftRiver(struct Game *game);
int ShowValley(void);
int ShowDeath(void);
int ShowScore(struct Game *game);
int Configure(void);

int main(int argc, char **argv)
{
    int bytes, done = 0;
#ifdef DEMO
    int force16;
#else
    int force16 = 0;
#endif
    int configure = 0;
#ifdef DEMO
    struct Dialog *panel;
#endif
    struct Game *game;
    int i, choice;
    char drive[_MAX_DRIVE], file[_MAX_FNAME], extension[_MAX_EXT];
    struct ArchiveEntry entry;
    char directory[_MAX_DIR];

    originalDrive = getdisk();
    getcwd(originalDirectory, MAXPATH);

#if defined(CD) || defined(DEMO)
    strcpy(SaveDirectory, "");
    _splitpath(argv[0], drive, directory, file, extension);
    setdisk(drive[0] - 'A');
    directory[strlen(directory) - 1] = 0;
    chdir(directory);
#ifdef DEMO
    CheckProduct(CD_DELUXE, 0, &product);
    force16 = 1;
#else
    if (!CheckProduct(CD_DELUXE, 1, &product)) {
        ReleaseProduct();
        setdisk(originalDrive);
        chdir(originalDirectory);
        exit(-1);
    }
#endif
#endif

#ifndef DEMO
    if (argc > 1) {
        for (i = 1; i < argc; i++) {
            if (!strcmp("/CONFIGURE", strupr(argv[i])) || !strcmp("-CONFIGURE", strupr(argv[i]))) {
                configure = 1;
#ifdef CD
                force16 = 1;
#endif
            } else if (!strcmp("/16", argv[i]) || !strcmp("-16", argv[i]))
                force16 = 1;
#ifdef CD
            else if (!product.singleUser) {
                /* A network installation accepts a separate save
                   directory or drive, such as a student's diskette. */
                strcpy(SaveDirectory, argv[i]);
                if (chdir(SaveDirectory) == -1) {
                    if (SaveDirectory[1] == ':' && strlen(SaveDirectory) == 2) {
                        if (_chdrive(SaveDirectory[0] - 'A' + 1) == -1)
                            strcpy(SaveDirectory, "");
                    } else
                        strcpy(SaveDirectory, "");
                } else if (SaveDirectory[strlen(SaveDirectory) - 1] != '\\')
                    strcat(SaveDirectory, "\\");
            }
#endif
        }
    }
#endif

#if defined(CD) || defined(DEMO)
    /* The save directory may have changed the current drive. */
    setdisk(drive[0] - 'A');
#else
    _splitpath(argv[0], drive, directory, file, extension);
    setdisk(drive[0] - 'A');
    directory[strlen(directory) - 1] = 0;
    chdir(directory);
#endif
    Startup(force16, configure);

#ifndef DEMO
    if (!configure) {
#endif
        if (CheckIn() && !gxFindFile(&archive, "BEEP.SND", &entry, gxFIRST)) {
            beep.data = AllocateMemory(entry.size + 10);
            bytes = gxLibBuffer(&archive, "BEEP.SND", 0L, entry.size, beep.data);
            beep.length = bytes;
            beep.rate = BEEP_RATE;
            MassageAudio(&beep);
        }
        soundEnabled = 1;
        musicEnabled = 1;
        ShowSplash();
        OpenJournal();
        while (!done) {
            choice = ShowTitle();
            switch (choice) {
            case intro:
                if (ShowIntro() == QUIT_TO_DOS)
                    done = 1;
                break;
            case options:
                done = Options(1);
                break;
            case quit:
            case QUIT_TO_DOS:
                done = 1;
                break;
            case play:
                /* Start a fresh journal before the player chooses
                   a new journey or loads an existing one. */
                game = AllocateMemory(sizeof(*game));
                CloseJournal();
                OpenJournal();
                done = PlayGame(game);
#ifdef DEMO
                panel = LoadDialog("END.CTR");
                RunDialog(panel);
                CloseDialog(panel);
#endif
                /* Only a request to leave the program survives this
                   block. Completed journeys return to the title. */
                if (done > leaveGame) {
#ifndef DEMO
                    switch (done) {
                    case rafting:
                        if (RaftRiver(game)) {
                            grDisplayMouse(grHIDE);
                            grSetFillStyle(grFSOLID, colors[BROWN],
                                           grOPAQUE);
                            grDrawRect(32, 32, 606, 447, grFILL);
                            txSetFont(fonts[2]);
                            txSetColor(colors[BLACK], colors[BROWN]);
                            txSetAlign(txCENTER, txTOP);
                            txPutString(OT_PULLING_IN, 320, 220);
                            txSetAlign(txLEFT, txTOP);
                            gxDelay(2500L);
                            grDisplayMouse(grSHOW);
                            ShowValley();
                            ShowScore(game);
                        } else
                            ShowDeath();
                        break;
                    case arrived:
                        ShowValley();
                        ShowScore(game);
                        break;
                    case died:
                        ShowDeath();
                        break;
                    }
#endif
                    done = 0;
                } else if (done == backToMenu)
                    done = 0;
                FreeMemory(game);
                break;
            }
        }
        CloseJournal();
        if (CheckIn())
            FreeMemory(beep.data);
#ifndef DEMO
    } else {
        soundEnabled = 0;
        musicEnabled = 0;
        ShowSplash();
        Configure();
    }
#endif
    Shutdown();
    return 0;
}

#if defined(CD) || defined(DEMO)
/* A second player may have the scores open on a shared drive. */
FILE *OpenWithRetry(char *path, char *mode, int sharing)
{
    FILE *file;
    int opened = 0, attempts = 10;

    do {
        file = _fsopen(path, mode, sharing);
        if (file)
            opened = 1;
        else {
            attempts--;
            gxDelay(gxGetRandom(20) + 1);
        }
    } while (!opened && attempts > 0);
    return file;
}
#endif
