/* Win16 runtime diagnostics. The CD sends fatal errors to the desktop window. */
#include <windows.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>

/* -Fc shares the program path with the startup module. */
char *_argv0;

void abort(void)
{
    raise(SIGABRT);
}
/* Use the program name without its directory as the desktop error title. */
void _errorBox(const char *message)
{
    char *title = strrchr(_argv0, '\\');

    if (title == NULL)
        title = _argv0;
    else
        ++title;
    MessageBox(GetDesktopWindow(), message, title, MB_SYSTEMMODAL | MB_ICONSTOP);
}

void _errorExitBox(const char *message, int status)
{
    _errorBox(message);
    _exit(status);
}
