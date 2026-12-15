/* Convert DOS local time and seconds since January 1, 1970. */
#include <dos.h>
#include <time.h>

int pascal near __isDST(unsigned hour, unsigned day, unsigned month, unsigned year);

static char monthLength[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

#define SECONDS_PER_DAY 86400L
#define DOS_EPOCH (3652L * SECONDS_PER_DAY)
#define HOURS_PER_CYCLE (1461L * 24)
/* Each four-year block starting at 1980 begins with its leap year. */
long dostounix(struct date *date, struct time *clock)
{
    long seconds;
    int i, days, hours;

    tzset();
    seconds = DOS_EPOCH + _timezone;
    i = date->da_year - 1980;
    seconds += (i >> 2) * (1461L * SECONDS_PER_DAY);
    seconds += (i & 3) * (365L * SECONDS_PER_DAY);
    if (i & 3)
        seconds += SECONDS_PER_DAY;

    days = 0;
    i = date->da_mon - 1;
    while (i > 0) {
        --i;
        days += monthLength[i];
    }
    days += date->da_day - 1;
    if (date->da_mon > 2 && !(date->da_year & 3))
        ++days;

    hours = clock->ti_hour + 24 * days;
    if (_daylight && __isDST(clock->ti_hour, days, 0, date->da_year - 1970))
        --hours;

    seconds += hours * 3600L;
    seconds += 60L * clock->ti_min;
    seconds += clock->ti_sec;
    return seconds;
}

void unixtodos(long value, struct date *date, struct time *clock)
{
    tzset();
    value -= DOS_EPOCH + _timezone;
    clock->ti_hund = 0;
    clock->ti_sec = value % 60;
    value /= 60;
    clock->ti_min = value % 60;
    value /= 60;

    /* Each group of four years starts with a leap year. */
    date->da_year = 1980 + (int)((value / HOURS_PER_CYCLE) << 2);
    value %= HOURS_PER_CYCLE;
    if (value >= 366 * 24) {
        value -= 366 * 24;
        ++date->da_year;
        date->da_year += (int)(value / (365 * 24));
        value %= 365 * 24;
    }

    if (_daylight && __isDST(value % 24, value / 24, 0, date->da_year - 1970))
        ++value;
    clock->ti_hour = value % 24;
    value = value / 24 + 1;

    if (!(date->da_year & 3)) {
        if (value > 60)
            --value;
        else if (value == 60) {
            date->da_mon = 2;
            date->da_day = 29;
            return;
        }
    }

    for (date->da_mon = 0; monthLength[date->da_mon] < value; date->da_mon++)
        value -= monthLength[date->da_mon];
    date->da_mon++;
    date->da_day = value;
}
