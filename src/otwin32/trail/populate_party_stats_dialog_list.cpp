#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../app/random.h"
#include <string.h>
#include "../app/main.h"
// Choose five distinct names, then replace the leader with the default.
#include "usergame.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#pragma optimize("s", off)
#pragma optimize("t", on)

void CUserGame::InitNames()
{
    short index;
    int used[21];
    char namebuf[40];

    for (index = 0; index < 21; ++index)
        used[index] = 0;

    short i = 0;
    for (;;) {
        if (i >= 5) {
            // The leader still consumes one draw before receiving the default name.
            strncpy(name[0], "USERNAME", sizeof(name[0]));
            return;
        }
        short j;
        do {
            j = random(21);
        } while (used[j] != 0);

        used[j] = 1;
        LoadString(Main::hInstance, 16 + j, namebuf, sizeof(namebuf));
        strncpy(name[i], namebuf, sizeof(name[i]));
        ++i;
    }
}

#pragma optimize("", on)
