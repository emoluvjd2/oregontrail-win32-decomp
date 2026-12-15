#ifndef OTWIN_MCI_DEVICE_H
#define OTWIN_MCI_DEVICE_H

#include <windows.h>
#include <mmsystem.h>
#include "playback_state.h"

// MCIWAVE uses the extended open parameters with dwBufferSeconds.
struct MCIWaveParams {
    static MCI_WAVE_OPEN_PARMS mci_open;
    static MCI_STATUS_PARMS mci_status;
    static MCI_GENERIC_PARMS mci_gen;
};

// The MIDI sequencer uses the standard MCI open parameters.
struct MciChannel {
    static MCI_OPEN_PARMS midi_open;
    static MCI_STATUS_PARMS midi_status;
    static MCI_GENERIC_PARMS midi_gen;
};

struct MediaPlayData {
    static MCI_PLAY_PARMS mci_play;
    static MCI_PLAY_PARMS midi_play;
};

struct MciSupport {
    static int midi_available;
    static int no_sound;
};

#endif
