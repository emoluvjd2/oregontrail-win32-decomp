#ifndef OTWIN_GRAVES_H
#define OTWIN_GRAVES_H

#include <string.h>

// GRAVES.H. The Win95 seen flag occupies four bytes.
const int namelength = 15;
const int maxepitaph = 45;

class CGrave {
    short zone, lastlandmark, nextlandmark, milestonext;
    char name[namelength], epitaph[maxepitaph];

public:
    int seen;
    CGrave();
    int GraveSetting();
    void LoadGrave();
    void SaveGrave(const char* p_epitaph);
    int GraveToday();
    void GetName(char* buf);
    void GetEpitaph(char* buf);

    static CGrave* grave;
};

inline void CGrave::GetName(char* buf)
{
    strcpy(buf, name);
}
inline void CGrave::GetEpitaph(char* buf)
{
    strcpy(buf, epitaph);
}

#endif
