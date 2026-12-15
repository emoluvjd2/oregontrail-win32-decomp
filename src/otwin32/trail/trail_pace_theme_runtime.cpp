#include "travel_class.h"
#include "../audio/playback.h"
#include "../app/main.h"
#include "usergame.h"

#pragma code_seg(".text")
#pragma optimize("s", off)
#pragma optimize("t", on)

// TRAVEL.CPP. SetTunes (Win16 26:31d6). On CD, open the MIDI file for
// the current pace. The caller decides when playback starts.
void TravelClass::SetTunes(HWND hDlg)
{
    if (Main::cdROMversion) {
        short pace = CUserGame::usergame->GetPace();
        if (pace == 0) {
            OpenMidi(hDlg, "steady.mid");
        } else if (pace == 1) {
            OpenMidi(hDlg, "stren.mid");
        } else {
            OpenMidi(hDlg, "grueling.mid");
        }
    }
}

#pragma optimize("", on)
#pragma code_seg()
