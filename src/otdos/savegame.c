/* A saved game starts with an identifying string including the NUL.
   The party record comes next, followed by the journal. */
#include <stdio.h>
#include <string.h>
#include "game.h"

#ifdef CD
#include <share.h>
FILE *OpenWithRetry(char *path, char *mode, int sharing);
#endif

#define SAVE_ID "MECC OREGON TRAIL"
enum { SAVE_ERROR = -1, SAVE_OK = 0, WRONG_GAME = 1 };

int ReadJournal(FILE *file);
int WriteJournal(FILE *file);

int LoadGame(struct Game *game, char *path)
{
#ifdef DEMO
    return SAVE_ERROR;
#else
    FILE *file;
    char *signature = SAVE_ID;
    char id[sizeof(SAVE_ID)];

#ifdef CD
    file = _fsopen(path, "rb", SH_DENYWR);
#else
    file = fopen(path, "rb");
#endif
    if (file == NULL)
        return SAVE_ERROR;

    /* Verify the format before replacing the current party. */
    fread(id, sizeof(id), 1, file);
    if (strcmp(id, signature)) {
        fclose(file);
        return WRONG_GAME;
    }
    fread(game, sizeof(*game), 1, file);
    ReadJournal(file);
    fclose(file);
    return SAVE_OK;
#endif
}

int SaveGame(struct Game *game, char *path)
{
#ifdef DEMO
    /* Saving in the demo reports success but creates no file. */
    return SAVE_OK;
#else
    FILE *file;
    char *signature = SAVE_ID;

#ifdef CD
    file = OpenWithRetry(path, "wb", SH_DENYRW);
#else
    file = fopen(path, "wb");
#endif
    if (file == NULL)
        return SAVE_ERROR;

    fwrite(signature, strlen(signature) + 1, 1, file);
    fwrite(game, sizeof(*game), 1, file);
    WriteJournal(file);
    fclose(file);
    return SAVE_OK;
#endif
}
