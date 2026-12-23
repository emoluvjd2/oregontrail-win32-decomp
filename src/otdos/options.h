#ifndef OPTIONS_H
#define OPTIONS_H

#include "game.h"
#include "legends.h"

/* The title and the trail share the options menu. The score screen
   can also reset the list of high scores. */
int Options(int atTitle, struct Game *game);
int DefaultLegends(struct Legends *list);
int SaveJourney(struct Game *game);
int ShowCredits(void);
int ConfirmExit(struct Game *game);
int RemoveLegend(int row, struct Legends *list);
int WriteSettings(void);

#endif
