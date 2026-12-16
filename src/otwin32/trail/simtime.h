#ifndef OTWIN_SIMTIME_H
#define OTWIN_SIMTIME_H

// USERGAME.H. A saved journey carries separate simulation and journal dates.
class CSimTime {
public:
    enum { date_length = 20 };
    char DateString[date_length];
    short year, month, day;

    void NextDay();
    void FormatDate();
    void InitMonth(short m);

    short GetMonth() const { return month; }
    const char* GetDate() const { return DateString; }
};

#endif
