void CSimTime::NextDay() {
    if (++day > monthdays[month]) {
        day = 1;
        if (++month > 11) {
            month = 0;
            if (++year % 4)  // February gets a leap day every fourth year.
                monthdays[1] = 28;
            else
                monthdays[1] = 29;
        }
    }
    FormatDate();
}
