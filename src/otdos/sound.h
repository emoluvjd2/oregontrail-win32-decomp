#ifndef SOUND_H
#define SOUND_H

/* OT.CNF gained a third 16-bit option in 3.0.1. */
struct Settings {
    char soundDriver[20], musicDriver[20];
    int travelSpeed, huntingSeconds;
#if defined(CD) || defined(DEMO)
    int force16;
#endif
};

/* Startup reads OT.CNF. The sound menu changes the playback switches
   independently of the installed drivers. */
extern struct Settings settings;
extern int soundEnabled, musicEnabled;

/* The digital sound driver fills in the address of its playback
   status word when it prepares a sample. */
struct Sample {
    void *data;
    unsigned length;
    int *status;
    unsigned rate;
};

enum { SAMPLE_RATE = 15000 };
/* DigPak names recovered from the published driver interface.
   CheckIn tests for the resident driver. MassageAudio prepares the
   sample in the driver's format before DigPlay2 starts playback. */
int LoadSoundDriver(char *name);
void UnloadSoundDriver(void);
int CheckIn(void);
int AudioCapabilities(void);
void MassageAudio(struct Sample *sample);
extern struct Sample beep;
int SoundStatus(void);
void StopSound(void);
void DigPlay2(struct Sample *sample);
void WaitSound(void);

/* The game installs MIDPAK.COM before passing it the .ADV driver
   and .AD instrument bank. Installation returns one on success.
   BootstrapMidPak returns zero on success. The three C names are
   inferred from the calls and the MIDPAK interrupt documentation. */
int InstallMusic(char *name);
int BootstrapMidPak(void *driver, void *bank);
void UnloadMusicDriver(void);

/* MIDPAK can play several numbered sequences from one XMIDI file.
   The title restarts a stopped sequence as well as a finished one. */
enum { SEQ_STOPPED = 0, SEQ_PLAYING = 1, SEQ_DONE = 2 };
int CheckMidiIn(void);
int MidiStop(void);
void ResumePlaying(void);
void SetRelativeVolume(int percent, int milliseconds);
int RegisterXmidi(void *data, long bytes);
int PlaySequence(int sequence);
int SequenceStatus(void);

int ToggleSound(void);
int ToggleMusic(void);

#endif
