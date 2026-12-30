/* DOS startup, driver selection and cleanup. */
/* The formatter is off for this file. It cannot follow the built-in assembler, or braces
   that open in one #if branch and close in another. */
/* clang-format off */
#include <dir.h>
#include <dos.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(CD) || defined(DEMO)
#include <share.h>
#endif
#include <ottext.h>
#include "dialog.h"
#include "screen.h"
#include "sound.h"
#include "product.h"
#include "otalloc.h"
#include "startup.h"

enum { FONT_COUNT = 3 };
#define MEMORY_WITHOUT_SOUND 285000L
#define MEMORY_WITH_SOUND    326000L
#define DOS_DELUXE           461L

static int archiveOpen;

int InstallErrorHandler(void);
int RestoreErrorHandler(void);
int StartVideo(int force16);
void StopVideo(void);

/* Both DOSCALLS loaders allocate memory and optionally return the file
   size. The driver needs a paragraph boundary, the instrument bank does not. */
void *floadpara(char *name, long *size, unsigned *segment);
void *fload(char *name, long *size);

#if defined(CD) || defined(DEMO)
enum { MULTIPLEX = 0x2f, WINDOWS_VERSION = 0x160a, ENHANCED_MODE = 0x1600 };
enum { ENHANCED_VERSION_MASK = 0x2f };
enum { STANDARD_MODE = 0x4680, TASK_SWITCHER = 0x4b02 };
enum { WINDOWS_INIT = 0x1605, WINDOWS_EXIT = 0x1606 };

/* Check for Windows before starting the sound drivers. The first
   probe returns zero on success. In enhanced mode the game tests
   fewer version bits than the SDK example, which uses 0x7f.
   Borland supplies the stack frame and saves DI. The built-in
   assembler reproduces the register operations and the short JCXZ
   test that we could not reproduce with geninterrupt alone. */
int WindowsActive(void)
{
#ifndef DOS_C_COMPARE
    asm {
        mov ax,WINDOWS_VERSION
        int MULTIPLEX
        or ax,ax
        jz running
        mov ax,ENHANCED_MODE
        int MULTIPLEX
        and al,ENHANCED_VERSION_MASK
        jnz running
        mov ax,STANDARD_MODE
        int MULTIPLEX
        or ax,ax
        jnz absent
    }
    /* Pass a null address in ES:DI to the task switcher. */
    asm {
        sub bx,bx
        mov es,bx
        mov di,bx
        mov ax,TASK_SWITCHER
        int MULTIPLEX
        or ax,ax
        jz absent
    }
    /* Save CX after incrementing. A reply of FFFFh wraps to zero. */
    asm {
        mov ax,WINDOWS_INIT
        int MULTIPLEX
        inc cx
        push cx
        mov ax,WINDOWS_EXIT
        int MULTIPLEX
        pop cx
        jcxz running
    }
absent:
    asm {
        sub ax,ax
        jmp short finished
    }
running:
    asm {
        mov ax,1
    }
finished:
    return _AX;                 /* 1 for Windows, 0 for DOS */
#else
    unsigned response;

    _AX = WINDOWS_VERSION;
    geninterrupt(MULTIPLEX);
    if (!_AX)
        goto windows;
    _AX = ENHANCED_MODE;
    geninterrupt(MULTIPLEX);
    /* The game tests fewer version bits than the Windows SDK
       example, which uses 0x7f. */
    if (_AL & ENHANCED_VERSION_MASK)
        goto windows;
    _AX = STANDARD_MODE;
    geninterrupt(MULTIPLEX);
    if (_AX)
        goto dos;
    _BX = 0;
    _ES = _BX;
    _DI = _BX;
    _AX = TASK_SWITCHER;
    geninterrupt(MULTIPLEX);
    if (!_AX)
        goto dos;
    /* A reply of FFFFh wraps to zero when incremented. The game
       passes that incremented value to the exit broadcast and
       keeps a copy for the decision after the interrupt. */
    _AX = WINDOWS_INIT;
    geninterrupt(MULTIPLEX);
    response = ++_CX;
    _AX = WINDOWS_EXIT;
    geninterrupt(MULTIPLEX);
    if (!response)
        goto windows;
dos:
    return 0;
windows:
    return 1;
#endif
}
#endif

/* Restore the shell's drive and directory even if graphics startup failed.
   Only a successful archive open commits to loading the three fonts. */
void Shutdown(void)
{
    int i;

    grSetEventMask(grENOEVENTS);
    grStopMouse();
    StopVideo();
    if (archiveOpen) {
        gxCloseLib(&archive);
        for (i = 0; i < FONT_COUNT; i++) {
            txFreeFont(fonts[i]);
            FreeMemory(fonts[i]);
        }
    }
    /* The original retains this cleanup even though Startup selects
       conventional memory in all three releases. */
    if (imageMemory == gxXMM) {
        gxRemoveXMM();
        FreeMemory(xmsBuffer);
    }
    ReleaseProduct();
    UnloadMusicDriver();
    UnloadSoundDriver();
    setdisk(originalDrive);
    chdir(originalDirectory);
    RestoreErrorHandler();
}

void Startup(int force16, int noSound)
{
    long status, required;
#if defined(CD) || defined(DEMO)
    struct Dialog *panel;
#endif
#ifndef DEMO
    char driver[26];
#endif
#if !defined(CD) && !defined(DEMO)
    struct Product product;
#endif

    archiveOpen = 0;
    InstallErrorHandler();
    showDiskErrors = 1;
#if !defined(CD) && !defined(DEMO)
    if (!CheckProduct(DOS_DELUXE, 1, &product)) {
        ReleaseProduct();
        setdisk(originalDrive);
        chdir(originalDirectory);
        RestoreErrorHandler();
        exit(-1);
    }
#endif

    /* Reserve extra conventional memory only when loading sound drivers. */
    status = gxSetUserMalloc(AllocateMemory, FreeMemory, MemoryAvailable);
    required = MEMORY_WITHOUT_SOUND;
    status = ReadSettings(&settings);
#if defined(CD) || defined(DEMO)
    if (strcmp("NOSOUND", settings.soundDriver) && !noSound && !WindowsActive())
#else
    if (strcmp("NOSOUND", settings.soundDriver) && !noSound)
#endif
        required = MEMORY_WITH_SOUND;
    imageMemory = gxCMM;
    status = gxVirtualFree(imageMemory);
    if (status < required) {
        ReleaseProduct();
        fprintf(stderr, OT_MEMORY_NEEDED);
        fprintf(stderr, OT_MEMORY_AMOUNT);
        fprintf(stderr, OT_MEMORY_FREE);
        fprintf(stderr, OT_MEMORY_DRIVERS);
        setdisk(originalDrive);
        chdir(originalDirectory);
        RestoreErrorHandler();
        exit(-1);
    }

    gxSetRandom(gxGetTime());
#if defined(CD) || defined(DEMO)
    force16 = force16 || settings.force16;
#endif
    if ((screenDepth = StartVideo(force16)) < 4) {
        Shutdown();
        fprintf(stderr, OT_DISPLAY_ERROR);
        fprintf(stderr, OT_DISPLAY_NEEDED);
        exit(-1);
    }

    /* The 256-color pictures use a wider palette. Controls refer to the
       same sixteen logical colors in both modes. */
    black = 0;
    colors[0] = 0;
    if (screenDepth == 8) {
        white = 255;
        brown = 82;
        colors[1] = 7;
        colors[2] = 24;
        colors[3] = 39;
        colors[4] = 55;
        colors[5] = 72;
        colors[6] = 82;
        colors[7] = 103;
        colors[8] = 136;
        colors[9] = 151;
        colors[10] = 168;
        colors[11] = 184;
        colors[12] = 238;
        colors[13] = 242;
        colors[14] = 250;
        colors[15] = 255;
    } else {
        white = 15;
        brown = 6;
        colors[1] = 1;
        colors[2] = 2;
        colors[3] = 3;
        colors[4] = 4;
        colors[5] = 5;
        colors[6] = 6;
        colors[7] = 7;
        colors[8] = 8;
        colors[9] = 9;
        colors[10] = 10;
        colors[11] = 11;
        colors[12] = 12;
        colors[13] = 13;
        colors[14] = 14;
        colors[15] = 15;
    }

    if (grInitMouse()) {
        Shutdown();
        fprintf(stderr, OT_MOUSE_NEEDED);
        fprintf(stderr, OT_MOUSE_HELP);
#if defined(CD) || defined(DEMO)
        fprintf(stderr, OT_MOUSE_DRIVER);
#endif
        exit(-1);
    }
    grDisplayMouse(grSHOW);
#if defined(CD) || defined(DEMO)
    grSetMouseStyle(grCARROW, colors[WHITE]);
#endif
    /* Let the mouse interrupt move the cursor between event polls. */
    grTrackMouse(grTRACK);
#if !defined(CD) && !defined(DEMO)
    /* On diskette, Escape can end a timed delay early. */
    gxKeyCheck(gxTRUE);
#endif

    /* The demo has its own smaller graphics archive. */
#ifdef DEMO
    if (gxOpenLib(gxGXL, "DEMO.GXL", &archive, NULL, 0)) {
#else
    if (gxOpenLib(gxGXL, "OREGON.GXL", &archive, NULL, 0)) {
#endif
        Shutdown();
        fprintf(stderr, OT_ARCHIVE_ERROR);
        fprintf(stderr, OT_ARCHIVE_DAMAGED);
        fprintf(stderr, OT_ARCHIVE_INSTALL);
        exit(-1);
    }
    archiveOpen = 1;
#if defined(CD) || defined(DEMO)
#ifndef DEMO
    pcxGetLibPalette(gxVESA_101, &archive, "SPLASH.PC8", palette256);
#endif
    pcxGetLibPalette(gxVGA_12, &archive, "SPLASH.PC4", palette16);
    if (screenDepth == 8)
        gxSetDisplayPalette(palette256);
    else
        gxSetDisplayPalette(palette16);
#endif

    /* Font zero comes from the BIOS. The two smaller fonts belong to the game. */
    fonts[0] = AllocateMemory(sizeof(struct Font));
    txRomFont(imageMemory, txTXT8X16, fonts[0]);
    fonts[1] = AllocateMemory(sizeof(struct Font));
    txLibFont(imageMemory, &archive, "TINY.GFT", fonts[1]);
    fonts[2] = AllocateMemory(sizeof(struct Font));
    txLibFont(imageMemory, &archive, "SMALL.GFT", fonts[2]);

#ifndef DEMO
    if (!noSound) {
#endif
#if defined(CD) || defined(DEMO)
        if (WindowsActive()) {
            if (strcmp("NOSOUND", settings.soundDriver)) {
                panel = LoadDialog("WINDOWS.CTR");
                RunDialog(panel);
                CloseDialog(panel);
            }
            return;
        }
#endif
#ifdef DEMO
        if (!CheckIn())
            LoadSoundDriver("ADLIB.COM");
        if (!CheckMidiIn())
            LoadMusicDriver("ADLIB.ADV");
#else
        if (!CheckIn()) {
            strcpy(driver, settings.soundDriver);
            LoadSoundDriver(driver);
        }
        if (!CheckMidiIn()) {
            strcpy(driver, settings.musicDriver);
            LoadMusicDriver(driver);
        }
    }
#endif
}

/* MIDPAK takes a paragraph-aligned driver address, so the pointer uses
   the segment returned by the driver loader and a zero offset. */
int LoadMusicDriver(char *name)
{
    unsigned segment;
    int error;
    void *driver;

    musicDriver = floadpara(name, NULL, &segment);
    if (!musicDriver)
        return 0;
    driver = MK_FP(segment, 0);
    instrumentBank = fload("MIDPAK.AD", NULL);
    if (!instrumentBank)
        return 0;
    if (!InstallMusic("MIDPAK.COM"))
        return 0;
    /* The resident MIDPAK service takes the .ADV driver and .AD bank
       together. A failed start still leaves the service installed. */
    error = BootstrapMidPak(driver, instrumentBank);
    if (error) {
        UnloadMusicDriver();
        return 0;
    }
    return 1;
}

/* Older configuration files stop after the hunting speed. The later
   games default to sixteen colors when the extra word is absent. */
int ReadSettings(struct Settings *options)
{
    FILE *file;
#if defined(CD) || defined(DEMO)
    char path[128];

    strcpy(path, SaveDirectory);
    strcat(path, "OT.CNF");
    file = _fsopen(path, "rb", SH_DENYWR);
#else
    file = fopen("OT.CNF", "r");
#endif
    if (!file) {
#ifdef DEMO
        strcpy(options->soundDriver, "ADLIB.COM");
        strcpy(options->musicDriver, "ADLIB.ADV");
#else
        strcpy(options->soundDriver, "NOSOUND");
        strcpy(options->musicDriver, "NOSOUND");
#endif
        options->travelSpeed = 1;
        options->huntingSeconds = 60;
#if defined(CD) || defined(DEMO)
        options->force16 = 1;
#endif
        return 0;
    }

    fread(options->soundDriver, sizeof options->soundDriver, 1, file);
    fread(options->musicDriver, sizeof options->musicDriver, 1, file);
    fread(&options->travelSpeed, sizeof(int), 1, file);
    fread(&options->huntingSeconds, sizeof(int), 1, file);
#if defined(CD) || defined(DEMO)
    if (!fread(&options->force16, sizeof(int), 1, file))
        options->force16 = 1;
#endif
    fclose(file);
    return 1;
}
