#include "../app/main.h"
// Landmark image and title control, 0x00405bd0.
#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This match-candidate file must be compiled with 32-bit MSVC."
#endif

#define WINVER 0x030a
#include <windows.h>
#include "trail_display_windows.h"
#include "../graphics/positioned_bitmap_descriptor_state.h"

struct LandmarkDisplayRes {
    short dibX, dibY, dibWidth, dibHeight;
    unsigned short dibResID;
    short titleX, titleY, titleWidth, titleHeight;
    unsigned short titleResID;
};

// Read the image and title rectangles from the landmark descriptor.
// The resource DLL supplies both the pixels and the caption text.
LandmarkDisplay::LandmarkDisplay(
    HMODULE module,
    HWND parent,
    LPCSTR descriptor_id)
{
    int load_failed = 0;
    HGLOBAL descriptor_handle = 0;

    if (descriptor_id != 0) {
        HRSRC descriptor_resource = FindResourceA(
            module,
            descriptor_id,
            MAKEINTRESOURCE(0x07d3));
        descriptor_handle = LoadResource(module, descriptor_resource);
        if (descriptor_handle != 0) {
            goto descriptor_loaded;
        }
    }
    load_failed = 1;

descriptor_loaded:
    if (load_failed != 0) {
        MessageBoxA(
            parent,
            OT_TEXT_LOAD_RESOURCE,
            "LandmarkDisplay constructor",
            0);
        PostQuitMessage(0);
    } else {
        const LandmarkDisplayRes* lndMrkRes =
            static_cast<const LandmarkDisplayRes*>(LockResource(descriptor_handle));

        // The descriptor stores two origins and two sizes. Convert the
        // picture and its caption separately to window rectangles.
        dibRect.left = lndMrkRes->dibX;
        dibRect.top = lndMrkRes->dibY;
        dibRect.right = lndMrkRes->dibX + lndMrkRes->dibWidth;
        dibRect.bottom = lndMrkRes->dibY + lndMrkRes->dibHeight;
        titleRect.left = lndMrkRes->titleX;
        titleRect.top = lndMrkRes->titleY;
        titleRect.right = lndMrkRes->titleWidth + lndMrkRes->titleX;
        titleRect.bottom = lndMrkRes->titleHeight + lndMrkRes->titleY;

        landmarkDIB = new DIBObj(module, 0);

        landmarkDIB->LoadDIB(
                (HMODULE)Main::hSuppInst,
                lndMrkRes->dibResID,
                lndMrkRes->dibX,
                lndMrkRes->dibY,
                lndMrkRes->dibWidth,
                lndMrkRes->dibHeight);

        char label_text[100];
        LoadStringA(
            (HMODULE)Main::hSuppInst,
            lndMrkRes->titleResID,
            label_text,
            99);

        int label_top = titleRect.top;
        int label_left = titleRect.left;

        // A child control centers the caption independently of the bitmap.
        // Its bounds come from the title rectangle in the same descriptor.
        hLandmarkTitle = CreateWindowExA(
            0,
            "STATIC",
            label_text,
            WS_CHILD | SS_CENTER,
            label_left,
            label_top,
            titleRect.right - label_left,
            titleRect.bottom - label_top,
            parent,
            (HMENU)0x1f40,
            module,
            0);

        FreeResource(descriptor_handle);
    }
}
