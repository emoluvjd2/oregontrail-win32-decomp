/* DOS time zone names and the US daylight-saving rule used on the CD. */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

unsigned _monthDay[] = {
    0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365
};

/* Each name has three letters and its own terminator. */
static char daylightName[4], standardName[4];
char *const _tzname[] = { standardName, daylightName };
long _timezone = 5L * 3600;
int _daylight = 1;
/* Use Eastern time with daylight saving when TZ has no usable name and offset. */
void tzset(void)
{
    int i;
    char *tz;

    if ((tz = getenv("TZ")) == NULL || strlen(tz) < 4 ||
        !isalpha(tz[0]) || !isalpha(tz[1]) || !isalpha(tz[2]) ||
        !(tz[3] == '-' || tz[3] == '+' || isdigit(tz[3])) ||
        (!isdigit(tz[3]) && !isdigit(tz[4]))) {
        _daylight = 1;
        _timezone = 5L * 3600;
        strcpy(_tzname[0], "EST");
        strcpy(_tzname[1], "EDT");
        return;
    }

    memset(_tzname[1], 0, 4);
    strncpy(_tzname[0], tz, 3);
    _tzname[0][3] = 0;
    _timezone = atol(tz + 3) * 3600L;
    _daylight = 0;
    for (i = 3; tz[i]; ++i) {
        if (isalpha(tz[i])) {
            if (strlen(tz + i) < 3 || !isalpha(tz[i + 1]) || !isalpha(tz[i + 2]))
                break;
            strncpy(_tzname[1], tz + i, 3);
            _tzname[1][3] = 0;
            _daylight = 1;
            break;
        }
    }
}

#pragma startup tzset 30

/* Year is relative to 1970. Day is zero-based, within a month when
   month is supplied, otherwise within the year. */
int pascal near __isDST(unsigned hour, unsigned day, unsigned month, unsigned year)
{
    unsigned adjusted, sunday;

    if (!month) {
        adjusted = day;
        if (day >= 59 && (year + 70) % 4 == 0)
            --adjusted;
        while (adjusted >= _monthDay[month])
            ++month;
    } else {
        day += _monthDay[month - 1];
        if (month > 3 && (year + 70) % 4 == 0)
            ++day;
    }

    if (month < 4 || month > 10)
        return 0;
    if (month != 4 && month != 10)
        return 1;

    /* The start moved from the last to the first Sunday of April in 1987.
       The end is the last Sunday in October. January 1, 1970 was Thursday. */
    if (year > 16 && month == 4)
        sunday = _monthDay[3] + 7;
    else
        sunday = _monthDay[month];
    if ((year + 1970) % 4)
        --sunday;
    sunday -= (sunday + (year + 1) / 4 + 365 * year + 4) % 7;
    if (month == 4)
        return day > sunday || (day == sunday && hour >= 2);
    return day < sunday || (day == sunday && hour < 2);
}
