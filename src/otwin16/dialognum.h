#ifndef DIALOGNUM_H
#define DIALOGNUM_H

// Borland 3.1 supplies the conversion inline. With BC5, GENDLG needs
// the signed-character overload alone for its saved position strings.
#if __BORLANDC__ == 0x410
#include <stdlib.h>
#else
int atoi(const signed char *s);
#endif

#endif
