#ifndef OTWIN_SIMTIME_H
#define OTWIN_SIMTIME_H

// USERGAME.H. A saved journey carries separate simulation and journal dates.
class CSimTime {
public:
    char DateString[20];
    short year, month, day;

public:
    void NextDay();
    void FormatDate();
    void InitMonth(short m);

    short GetMonth() const { return month; }
    const char* GetDate() const { return DateString; }
};

typedef char SimTimeSizeCheck[sizeof(CSimTime) == 26 ? 1 : -1];

#endif
