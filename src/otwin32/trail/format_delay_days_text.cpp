// USERMSG.CPP. CUserMessage::SetDelay (Win16 6:0a68).
#include "../app/main.h"
#include <windows.h>
#include "usermsg.h"

#pragma comment(lib, "user32.lib")

#pragma code_seg(".text")

#pragma optimize("s", off)
#pragma optimize("t", on)

// Formats the short trail-delay caption using the singular/plural day resource
// selected by the requested delay.
void CUserMessage::SetDelay(short d)
{
    char temp[8];

    LoadStringA(
        Main::hInstance,
        static_cast<unsigned int>((d > 1) + 0x22f),
        temp,
        sizeof(temp));
    wsprintfA(
        delay,
        "%d %s",
        static_cast<int>(d),
        temp);
}

#pragma optimize("", on)
#pragma code_seg()
