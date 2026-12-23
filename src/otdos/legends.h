#ifndef LEGENDS_H
#define LEGENDS_H

enum { MAX_LEGENDS = 10, LEGEND_LENGTH = 20 };

struct Legends {
    int count;
    char name[MAX_LEGENDS][LEGEND_LENGTH + 1];
    int score[MAX_LEGENDS];
};

int ReadLegends(struct Legends *list);
int WriteLegends(struct Legends *list);

#endif
