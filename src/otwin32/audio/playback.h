#ifndef OTWIN_AUDIO_PLAYBACK_H
#define OTWIN_AUDIO_PLAYBACK_H

// MCIWRAP.CPP. The window receives MM_MCINOTIFY when playback finishes.
void CloseMidi();
void OpenMidi(void* hWnd, const char* filename);
void PlayMidi(unsigned long from);
void StopMidi();

void CloseMCI();
void OpenMCI(void* hWnd, const char* fileName);
void PlayMCI();
void StopMCI();

#endif
