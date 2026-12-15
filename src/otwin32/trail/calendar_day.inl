// USERGAME.CPP, lines 61-73.
// January is month zero. At each new year, use the four-year leap cycle for February.
void CSimTime::NextDay()
{
    if (++day > monthdays[month]) {
        day = 1;
        if (++month > 11) {
            month = 0;
            if (++year % 4)
                monthdays[1] = 28;
            else
                monthdays[1] = 29;
        }
    }
    FormatDate();
}
