#ifndef OTWIN_GRAVES_H
#define OTWIN_GRAVES_H

// GRAVES.H. The Win95 seen flag occupies four bytes.
const int namelength = 15;
const int maxepitaph = 45;

class CGrave {
    friend struct CGraveSite;
    short zone, lastlandmark, nextlandmark, milestonext;
    char name[namelength], epitaph[maxepitaph];
    int seen;

public:
    CGrave();
    int GraveSetting();
    void LoadGrave();
    void SaveGrave(const char* p_epitaph);
    int GraveToday();
    void GetName(char* buf);
    void GetEpitaph(char* buf);

    static CGrave* grave;
};

#endif
