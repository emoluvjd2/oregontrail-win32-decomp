#ifndef OTWIN_GRAVES_H
#define OTWIN_GRAVES_H

// GRAVES.H. The Win95 seen flag occupies four bytes.
class CGrave {
    friend struct CGraveSite;
    short zone, lastlandmark, nextlandmark, milestonext;
    char name[15], epitaph[45];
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

typedef char GraveSize[sizeof(CGrave) == 72 ? 1 : -1];

#endif
