/* Sound and display settings selected from the configuration screen. */

#include <stdio.h>
#include <stdlib.h>
/* Call the 16-bit atoi function. Borland otherwise substitutes atol. */
#undef atoi
#include <string.h>
#if defined(CD) || defined(DEMO)
#include <share.h>
#include <sys/stat.h>
#endif
#include "dialog.h"
#include "screen.h"
#include "otalloc.h"
#include "sound.h"
#include "product.h"
#include "options.h"

enum { CANCEL_SETUP = 1, SAVE_SETUP, CARD_SETUP };
enum { SOUND_GROUP = 3, VIDEO_GROUP, AUTO_COLOR = 10, FORCE_16, README_LIST = 99 };
enum { DRIVER_OK = 1, ADDRESS_FIELD, IRQ_FIELD, DMA_FIELD, DRIVER_CANCEL = 99 };
enum { UNUSED_SETTING = -1, README_LINES = 1000 };

int Configure(void);
int ConfigureDriver(char *name);

int Configure(void)
{
    struct Dialog *panel;
    int i, done, choice;
    char *music[] = { "NOSOUND", "ADLIB.ADV", "PCSPKR.ADV", "SBFM.ADV" };
    char *sound[] = { "NOSOUND", "ADLIB.COM", "IBMSND.COM", "SBLASTER.COM" };
    struct Input input;
#if defined(CD) || defined(DEMO)
    char **lines, *readme, *line;
    FILE *file;
    struct stat info;
    int pos;
#endif

    done = 0;
    grSetMouseStyle(grCTIME, colors[WHITE]);
#if defined(CD) || defined(DEMO)
    if (!product.singleUser)
        panel = LoadDialog("SOTCONF.CTR");
    else
        panel = LoadDialog("OTCONF.CTR");

    /* Keep the file in memory while the list points into its lines. */
    stat("README", &info);
    file = _fsopen("README", "r", SH_DENYWR);
    readme = AllocateMemory(info.st_size + 1);
    lines = AllocateMemory(README_LINES * sizeof *lines);
    fread(readme, info.st_size, 1, file);
    fclose(file);
    i = 0;
    pos = 0;
    line = readme;
    do {
        if (readme[pos] == '\n') {
            lines[i] = line;
            i++;
            readme[pos] = '\0';
            line = &readme[pos + 1];
        }
        pos++;
    } while (pos <= info.st_size);
    SetList(README_LIST, panel, i, lines, 0);
#else
    panel = LoadDialog("OTCONF.CTR");
#endif
    ShowDialog(panel);

    /* Each radio button selects a pair of digital and music drivers. */
    i = 0;
    while (strcmp(settings.soundDriver, sound[i]))
        i++;
    SelectRadio(SOUND_GROUP, i, panel);
#if defined(CD) || defined(DEMO)
    SelectRadio(VIDEO_GROUP, settings.force16 ? FORCE_16 : AUTO_COLOR, panel);
#endif
    grSetEventMask(PRESS_EVENTS);
    grSetMouseStyle(grCARROW, colors[WHITE]);

    do {
        grWaitEvent(&input);
        if ((choice = DialogChoice(&input, panel)) > 0) {
            switch (choice) {
            case CANCEL_SETUP:
                done = 1;
                break;
            case SAVE_SETUP:
                strcpy(settings.musicDriver, music[GetRadio(SOUND_GROUP, panel)]);
                strcpy(settings.soundDriver, sound[GetRadio(SOUND_GROUP, panel)]);
#if defined(CD) || defined(DEMO)
                settings.force16 = GetRadio(VIDEO_GROUP, panel) - AUTO_COLOR;
#endif
                WriteSettings();
                done = 1;
                break;
            case CARD_SETUP:
                ConfigureDriver(sound[GetRadio(SOUND_GROUP, panel)]);
                ShowDialog(panel);
                break;
            }
        }
    } while (!done);
#if defined(CD) || defined(DEMO)
    FreeMemory(lines);
    FreeMemory(readme);
#endif
    CloseDialog(panel);
    grSetEventMask(grENOEVENTS);
    return 0;
}

/* Each driver keeps three 16-bit settings at file offset 262. The
   sentinel -1 marks hardware settings the driver does not use. */
#define DRIVER_SETTINGS 262L

int ConfigureDriver(char *name)
{
    int address, irq, dma;
    FILE *file;
    struct Dialog *panel;
    char portText[8], irqText[4], dmaText[4];
    int count, choice;
    struct Input input;

#if defined(CD) || defined(DEMO)
    file = fopen(name, "rb");
#else
    file = fopen(name, "r");
#endif
    if (!file)
        return -1;
    fseek(file, DRIVER_SETTINGS, SEEK_SET);
    fread(&address, sizeof address, 1, file);
    fread(&irq, sizeof irq, 1, file);
    fread(&dma, sizeof dma, 1, file);
    fclose(file);
    if (address == UNUSED_SETTING && irq == UNUSED_SETTING && dma == UNUSED_SETTING) {
        panel = LoadDialog("CONFIG1.CTR");
        RunDialog(panel);
        CloseDialog(panel);
        return 0;
    }
    sprintf(portText, "%X", address);
    itoa(irq, irqText, 10);
    itoa(dma, dmaText, 10);

    /* IRQ and DMA each occupy a label and an edit field at the end of
       the control array. Hide unused pairs until the dialog closes. */
    panel = LoadDialog("CONFIG.CTR");
    count = panel->controlCount;
    if (address != UNUSED_SETTING)
        SetFieldText(ADDRESS_FIELD, panel, portText);
    if (irq != UNUSED_SETTING)
        SetFieldText(IRQ_FIELD, panel, irqText);
    else
        panel->controlCount -= 2;
    if (dma != UNUSED_SETTING)
        SetFieldText(DMA_FIELD, panel, dmaText);
    else
        panel->controlCount -= 2;
    ShowDialog(panel);
    grClearEvents();
    choice = 0;
    do {
        if (!grGetEvent(&input))
            choice = DialogChoice(&input, panel);
        BlinkCursor(panel);
    } while (choice != DRIVER_OK && choice != DRIVER_CANCEL);

    if (choice == DRIVER_CANCEL) {
        panel->controlCount = count;
        CloseDialog(panel);
        return 0;
    }
    if (address != UNUSED_SETTING)
        strcpy(portText, FieldText(ADDRESS_FIELD, panel));
    if (irq != UNUSED_SETTING)
        strcpy(irqText, FieldText(IRQ_FIELD, panel));
    if (dma != UNUSED_SETTING)
        strcpy(dmaText, FieldText(DMA_FIELD, panel));
    panel->controlCount = count;
    CloseDialog(panel);

    /* An empty field leaves the previous setting unchanged. */
    if (address != UNUSED_SETTING && strlen(portText) > 0)
        sscanf(portText, "%x", &address);
    if (irq != UNUSED_SETTING && strlen(irqText) > 0)
        irq = atoi(irqText);
    if (dma != UNUSED_SETTING && strlen(dmaText) > 0)
        dma = atoi(dmaText);
    file = fopen(name, "r+b");
    if (!file)
        return -1;
    fseek(file, DRIVER_SETTINGS, SEEK_SET);
    fwrite(&address, sizeof address, 1, file);
    fwrite(&irq, sizeof irq, 1, file);
    fwrite(&dma, sizeof dma, 1, file);
    fclose(file);
    return 0;
}
