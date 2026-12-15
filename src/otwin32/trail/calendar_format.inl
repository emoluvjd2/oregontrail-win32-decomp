// USERGAME.CPP, lines 89-99.
// The zero-based month doubles as the string resource ID for the month name.
void CSimTime::FormatDate()
{
    char ds[4];
    char yrs[8];
    LoadString(Main::hInstance, month, (LPSTR)DateString, 15);
    strcat(DateString, " ");
    strcat(DateString, itoa(day, ds, 10));
    strcat(DateString, ", ");
    strcat(DateString, itoa(year, yrs, 10));
}
