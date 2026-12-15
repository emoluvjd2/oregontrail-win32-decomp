#ifndef OTWIN16_PLAYBACK_COMMANDS_H
#define OTWIN16_PLAYBACK_COMMANDS_H

#include <windows.h>
#include <mmsystem.h>

// MCIWRAP.CPP reuses these parameter blocks between commands.
struct Playback {
    // WinMain keeps the final separator so OpenMCI can append the filename.
    static char exe_path[];
    static tagMCI_STATUS_PARMS mci_status;
    static tagMCI_PLAY_PARMS mci_play;
    static tagMCI_GENERIC_PARMS mci_gen;
    static tagMCI_STATUS_PARMS midi_status;
    static tagMCI_PLAY_PARMS midi_play;
    static tagMCI_GENERIC_PARMS midi_gen;
    static tagMCI_WAVE_OPEN_PARMS mci_open;
    static int midi_available;
};

#endif
