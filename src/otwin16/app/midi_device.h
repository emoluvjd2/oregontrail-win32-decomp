#ifndef OTWIN16_MIDI_DEVICE_H
#define OTWIN16_MIDI_DEVICE_H

#include <windows.h>
#include <mmsystem.h>

// Travel checks playback and matches MM_MCINOTIFY to the open device.
struct MidiDevice {
    static tagMCI_OPEN_PARMS midi_open;
    static int midi_playing;
};

#endif
