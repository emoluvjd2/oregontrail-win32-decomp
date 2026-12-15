void CSimTime::FormatDate()
{
    char ds[4];
    char yrs[5];
    // Month IDs start at zero. Append the day and year in decimal.
    LoadString(Main::hInstance, month, (LPSTR)DateString, 15);
    strcat(DateString, " ");
    strcat(DateString, itoa(day, ds, 10));
    strcat(DateString, ", ");
    strcat(DateString, itoa(year, yrs, 10));
}
