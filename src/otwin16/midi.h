#ifndef OTWIN16_MIDI_H
#define OTWIN16_MIDI_H

#include <windows.h>
#ifndef MMNOMCI
#include <mmsystem.h>

// Match playback notifications to the open sequencer device.
extern tagMCI_OPEN_PARMS midi_open;
extern int midi_available;
#endif

// The CD still calls these sequencer functions, but all four return
// immediately. MCIWRAP.CPP handles wave playback separately.
void PlayMidi(unsigned long from);
void OpenMidi(HWND hWnd, signed char *filename);
void CloseMidi();
void StopMidi();

#endif
