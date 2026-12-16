#ifndef OTWIN_LEGENDS_H
#define OTWIN_LEGENDS_H

// LEGENDS.H. Names and scores occupy one fixed-width row in the
// profile and in the default List of Legends resource.
enum { LEGEND_NAME_LEN = 20, LEGEND_SCORE_LEN = 10, LEGEND_MAX = 10 };

#pragma pack(push, 1)
struct LegendEntry {
    char name[LEGEND_NAME_LEN];
    char score[LEGEND_SCORE_LEN + 1];
};

class LegendList {
    static char iniSectionName[16], iniEntryName[8];

public:
    int numLegends;
    LegendEntry entries[LEGEND_MAX];

    LegendList();
    int AddScore(const char* name, long newScore);
    void Delete(int indx);
    int Load();
    int Restore();
    void Save();
};
#pragma pack(pop)

#endif
