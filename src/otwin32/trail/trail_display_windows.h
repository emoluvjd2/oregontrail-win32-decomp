#ifndef OTWIN_TRAIL_DISPLAY_WINDOWS_H
#define OTWIN_TRAIL_DISPLAY_WINDOWS_H

// The Win16 debug records identify the two child windows and panel fields.
struct DIBObj;
#include "trail_journal_state.h"

struct LandmarkDisplay {
    DIBObj* landmarkDIB;
    void* hLandmarkTitle;
    RaisedPanel* dibPanel;
    RaisedPanel* titlePanel;
    TrailWindowRect dibRect;
    TrailWindowRect titleRect;

    LandmarkDisplay(void* module, void* parent, const char* descriptor_id);
    ~LandmarkDisplay();
    void Display(void* owner, void* dc);
    void Hide();
    void PlayTune(void* owner);
    void Set(unsigned int bitmapID, unsigned int labelID, int keepLabel);
};

typedef char LandmarkDisplaySizeCheck[sizeof(LandmarkDisplay) == 0x30 ? 1 : -1];

#endif
