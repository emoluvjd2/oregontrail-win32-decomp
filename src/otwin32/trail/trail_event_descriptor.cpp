#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "../app/main.h"
#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This Product source must be compiled with 32-bit MSVC."
#endif

#include "trail_event_descriptor.h"
#include "trail_event_dialog_runtime.h"

#pragma intrinsic(memcpy)
#pragma comment(lib, "kernel32.lib")

#pragma optimize("s", off)
#pragma optimize("t", on)

// CUserGame::NewGame clears this inclusive range.
const short EventRange::firstevent = 1;
const short EventRange::lastevent = 34;

// The resource starts with a reserved word. Leave the virtual table pointer intact.
CRandomEvent::CRandomEvent(
    unsigned int resource_id)
{
    void* resource_info = FindResourceA(
        Main::hSuppInst,
        MAKEINTRESOURCE(resource_id & 0xffff),
        MAKEINTRESOURCE(1000));
    void* resource_handle = LoadResource(Main::hSuppInst, resource_info);
    const void* source = LockResource(resource_handle);

    memcpy(&reserved, source, sizeof(CRandomEvent) - sizeof(void*));
    FreeResource(resource_handle);
}

// 00416470. Fallback for an event without a handler.
void CRandomEvent::DoEvent()
{
    CurrentEvent::currentevent.summary = OT_TEXT_EVENT_MISSING;
}
#pragma optimize("", on)
