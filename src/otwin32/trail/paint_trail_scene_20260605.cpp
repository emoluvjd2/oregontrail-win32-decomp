#define WIN32_LEAN_AND_MEAN
#include "travel.h"
#include "trail_display_windows.h"
#include "../river/river.h"
#include "trvbox.h"
#include "trail_journal_state.h"

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

#include "trail_map_composite.h"
#include "trail_event_dialog_runtime.h"

#pragma optimize("s", off)
#pragma optimize("t", on)

// Paints the full trail HUD, travel viewport, stop overlay, or river view.
void TravelClass::Display(
    HWND owner_window,
    HDC dc)
{
    HWND owner = owner_window;
    HDC device_context = dc;
    RECT client_rect;
    int estMileMark;
    int estMilesToNextLandmark;

    GetClientRect(owner, &client_rect);
    HRGN clip_region = CreateRectRgn(
        client_rect.left,
        client_rect.top,
        client_rect.right,
        client_rect.bottom);
    SelectClipRgn(device_context, clip_region);

    // Preserve the journal, moving scene and map while repainting the
    // surrounding dialog. Restore the full client clip for their own draws.
    ExcludeClipRect(
        device_context,
        trailLog->rect.left + 3,
        trailLog->rect.top + 3,
        trailLog->rect.right - 3,
        trailLog->rect.bottom - 3);

    ExcludeClipRect(
        device_context,
        trottyOx->rect.left,
        trottyOx->rect.top,
        trottyOx->rect.right,
        trottyOx->rect.bottom);

    ExcludeClipRect(
        device_context,
        map->left,
        map->top,
        map->right,
        map->bottom);

    background.Display(device_context, 0, 0);
    SelectClipRgn(device_context, clip_region);
    DeleteObject(clip_region);

    UpdateTicCounts();
    EstimateDistance(&estMilesToNextLandmark, &estMileMark);
    DisplayWeather(device_context);
    DisplayTherm(
        device_context);
    trailLog->Display(device_context);

    if (wagonState == rivercrossing) {
        landmarkDisplay->Hide();
        riverCrossing->Display(
            device_context,
            trailTics);
    } else if (atLandmark != 0) {
        landmarkDisplay->Display(
            owner,
            device_context);
    } else {
        landmarkDisplay->Hide();
        map->Display(owner, device_context, estMileMark);
        map->Update(owner, estMileMark);

        if (eventInProgress != 0) {
            const CurrentEvent& dialog =
                CurrentEvent::currentevent;
            trottyOx->Display(
                device_context,
                trailTics,
                travelTics,
                travelTicsPerDay,
                timeOfDay,
                dialog.eventID);
        } else {
            trottyOx->Display(
                device_context,
                trailTics,
                travelTics,
                travelTicsPerDay,
                timeOfDay,
                0);
        }
    }

    trailLog->ResetCaret();
}

#pragma optimize("", on)
