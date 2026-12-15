#ifndef OTWIN16_MIDI_H
#define OTWIN16_MIDI_H

#include <windows.h>

// The CD still calls these sequencer functions, but all four return
// immediately. MCIWRAP.CPP handles wave playback separately.
void PlayMidi(unsigned long from);
void OpenMidi(HWND hWnd, signed char *filename);
void CloseMidi();
void StopMidi();

#endif
