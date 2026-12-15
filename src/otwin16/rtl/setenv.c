#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <dos.h>
#include <mem.h>

/* Borland -Fc shares the allocation flags with the startup module. */
unsigned _WinAllocFlag;

int _envseg = 0;
int _envLng = 0;
int _envSize = 0;
char **_environ = NULL;
/* Measure the pointer table and the double-null-terminated DOS block separately. */
static void _setenv(void)
{
    char far *environment = GetDOSEnvironment();
    int length = 0;

    do {
        ++_envSize;
        while (environment[length++])
            ;
    } while (environment[length]);
    _envSize *= sizeof(char *);
    _envLng = length + 1;
    _envseg = FP_SEG(environment);
}

#pragma startup _setenv 8
/* Copy the DOS block once and point each environment entry into the copy. */
static void _setenviron(void)
{
    enum { SpareEntries = 4 };
    int i;
    char *entry;
    unsigned savedFlags = _WinAllocFlag;

    _WinAllocFlag |= GMEM_DDESHARE;
    entry = malloc(_envLng);
    if (!entry)
        abort();
    movedata(_envseg, 0, FP_SEG(entry), FP_OFF(entry), _envLng);

    _environ = calloc(_envSize / sizeof(char *) + SpareEntries, sizeof(char *));
    if (!_environ)
        abort();
    for (i = 0; i < _envSize / sizeof(char *); ++i) {
        _environ[i] = entry;
        entry += strlen(entry) + 1;
    }
    _envSize += SpareEntries * sizeof(char *);
    _WinAllocFlag = savedFlags;
}

#pragma startup _setenviron 9
