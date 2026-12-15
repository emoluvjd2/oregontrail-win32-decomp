#ifndef OTWIN_RIVMODEL_H
#define OTWIN_RIVMODEL_H

#include <windows.h>

enum { ford = 100, caulk, ferry, guide, waitandsee };
enum { fordOK = 0, fordStuck, fordSink, fordTip, floatOK, floatTip, ferryOK, ferryBreak };

// The crossing model chooses the animation displayed by TravelClass.
struct RiverModel {
    static short crossinganimation;
};

short __stdcall SetupRiverCrossing(HWND hWnd, short method);
short __stdcall DoRiverCrossing(HWND hWnd);

short DoFord();
short DoCaulk();
short DoFerry();

#endif
