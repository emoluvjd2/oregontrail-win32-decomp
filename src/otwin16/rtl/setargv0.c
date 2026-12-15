#include <windows.h>
#include <stdlib.h>

/* -Fc binds this declaration to the startup module's instance handle. */
unsigned _hInstance;

enum { PathLength = 80 };
char *_argv0 = NULL;

void _errorExitBox(const char *, int);

static void _setargv0(void)
{
    _argv0 = malloc(PathLength + 1);
    if (!_argv0)
        _errorExitBox("Out of memory in _setargv0", 3);
    GetModuleFileName(_hInstance, _argv0, PathLength);
}

#pragma startup _setargv0 9
