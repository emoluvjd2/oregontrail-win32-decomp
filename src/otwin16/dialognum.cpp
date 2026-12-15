// STDLIB.H, line 190. GENDLG.CPP keeps the low word of the long conversion.
#include <stdlib.h>

int atoi(const signed char *s)
{
    return (int)atol(s);
}
