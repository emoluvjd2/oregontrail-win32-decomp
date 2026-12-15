#ifndef OTWIN16_LEGENDS_H
#define OTWIN16_LEGENDS_H

#include "oregon.h"

// LEGENDS.H. The title dialog ranks the leaders by the numeric value
// of their score. The saved list keeps the score as text so the same
// entry can be drawn in the dialog or written to the profile.
//
// The title dialog compares each score with a strict greater-than
// test. A score of 4000 first qualifies for the second rank and 6000
// for the third. The rank name comes from a string resource and does
// not occupy space in the saved entry.

const int LEGEND_MAX = 10;
const int LEGEND_NAME_LEN = 20;
const int LEGEND_LEVELNAME_LEN = 12;
const int LEGEND_SCORE_LEN = 10;
const int LEGEND_LEVEL_1 = 0;
const int LEGEND_LEVEL_2 = 3999;
const int LEGEND_LEVEL_3 = 5999;

// The profile stores each name and score as one string. A full name
// occupies all twenty bytes. The extra byte after the score holds the
// terminator for the whole entry. BuildListOfLegends copies at most
// LEGEND_NAME_LEN bytes when it needs just the name.
//
// Restore copies the same fixed-size entries from the default list
// in the executable.
struct LegendEntry {
    signed char name[LEGEND_NAME_LEN];
    signed char score[LEGEND_SCORE_LEN + 1];
};

// Load reads the number of entries separately from the list itself.
// AddScore keeps the highest score first and shifts lower scores down.
// Delete closes the gap and clears the vacated last slot.

class LegendList {
    friend int BuildListOfLegends(HWND, struct TitleDlgInfo *);
    friend int far pascal LegendDlgProc(HWND, unsigned short, unsigned short, long);

    static signed char iniSectionName[], iniEntryName[];
public:
    // PaintTitleDlg uses the count to show just the occupied score rows.
    int numLegends;
private:
    LegendEntry entries[LEGEND_MAX];

public:
    LegendList();
    int AddScore(signed char *name, long newScore);
    void Delete(int indx);
    int Load();
    int Restore();
    void Save();

    friend void DrawLegendItem(HWND, DRAWITEMSTRUCT *);
    friend void InitLegendDlg(HWND);
};
typedef char LegendSize[sizeof(LegendList) == 312 ? 1 : -1];

#endif
