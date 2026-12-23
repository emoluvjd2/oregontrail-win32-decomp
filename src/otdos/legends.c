/* The ten highest scores in LEGENDS.LST. */
#include <stdio.h>
#include "legends.h"
#include "options.h"
#if defined(CD) || defined(DEMO)
#include <string.h>
#include <share.h>

/* The CD keeps scores in a writable directory shared with save files. */
#include "startup.h"

FILE *OpenWithRetry(char *path, char *mode, int sharing);
#endif

int ReadLegends(struct Legends *list)
{
    FILE *file;
#if defined(CD) || defined(DEMO)
    char path[128];

    strcpy(path, SaveDirectory);
    strcat(path, "LEGENDS.LST");
    file = _fsopen(path, "rb", SH_DENYWR);
    if (file != NULL) {
        fread(list, sizeof(*list), 1, file);
        fclose(file);
        return 1;
    }
    DefaultLegends(list);
    return 1;
#else
    int i;

    /* Version 3.0 interleaves names and scores, omitting the last
       character reserved in memory for the string terminator. */
    file = fopen("LEGENDS.LST", "r");
    if (file != NULL) {
        fread(&list->count, sizeof(int), 1, file);
        if (list->count > 0) {
            for (i = 0; i < list->count; i++) {
                fread(list->name[i], LEGEND_LENGTH, 1, file);
                fread(&list->score[i], sizeof(int), 1, file);
            }
        }
        fclose(file);
        return 1;
    }
    return 0;
#endif
}

int WriteLegends(struct Legends *list)
{
#if defined(DEMO)
    /* The demo accepts the new score without writing a file. */
    return 1;
#elif defined(CD)
    FILE *file;
    char path[128];

    strcpy(path, SaveDirectory);
    strcat(path, "LEGENDS.LST");
    file = OpenWithRetry(path, "wb", SH_DENYRW);
    if (file != NULL) {
        fwrite(list, sizeof(*list), 1, file);
        fclose(file);
        return 1;
    }
    return 0;
#else
    FILE *file;
    int i;

    file = fopen("LEGENDS.LST", "w");
    if (file != NULL) {
        fwrite(&list->count, sizeof(int), 1, file);
        if (list->count > 0) {
            for (i = 0; i < list->count; i++) {
                fwrite(list->name[i], LEGEND_LENGTH, 1, file);
                fwrite(&list->score[i], sizeof(int), 1, file);
            }
        }
        fclose(file);
        return 1;
    }
    return 0;
#endif
}
