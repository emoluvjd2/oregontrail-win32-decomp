#ifndef OTWIN_LEGENDS_H
#define OTWIN_LEGENDS_H

// LEGENDS.H. Names and scores occupy one fixed-width row in the
// profile and in the default List of Legends resource.
#pragma pack(push, 1)
struct LegendEntry {
    char name[20];
    char score[11];
};

class LegendList {
    static char iniSectionName[16], iniEntryName[8];

public:
    int numLegends;
    LegendEntry entries[10];

    LegendList();
    int AddScore(const char* name, long newScore);
    void Delete(int indx);
    int Load();
    int Restore();
    void Save();
};
#pragma pack(pop)

typedef char LegendEntrySize[sizeof(LegendEntry) == 31 ? 1 : -1];
typedef char LegendListSize[sizeof(LegendList) == 314 ? 1 : -1];

#endif
