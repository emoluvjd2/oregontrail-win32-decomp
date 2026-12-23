/* Confirm a change of sound settings by playing a short sample
   or MIDI sequence, including when sound has just been switched off. */
#include <string.h>
#include "screen.h"

#include "otalloc.h"
#include "sound.h"

int ToggleSound(void)
{
    long bytes;
    struct Sample sample;
    struct ArchiveEntry entry;
    char name[16];

    if (soundEnabled) {
        soundEnabled = 0;
        strcpy(name, "SNDOFF.SND");
    } else {
        soundEnabled = 1;
        strcpy(name, "SNDON.SND");
    }

    if (CheckIn() && !gxFindFile(&archive, name, &entry, gxFIRST)) {
        sample.data = AllocateMemory(entry.size + 10);
        bytes = gxLibBuffer(&archive, name, 0L, entry.size, sample.data);
        sample.length = bytes;
        sample.rate = SAMPLE_RATE;
        MassageAudio(&sample);
        StopSound();

        /* AdLib shares the synthesizer between music and sound effects.
           Other drivers can keep playing the music at a lower volume. */
        if (CheckMidiIn()) {
            if (!strcmp("ADLIB.COM", settings.soundDriver))
                MidiStop();
            else
                SetRelativeVolume(60, 0);
        }

        DigPlay2(&sample);
        WaitSound();

        if (CheckMidiIn()) {
            if (!strcmp("ADLIB.COM", settings.soundDriver))
                ResumePlaying();
            else
                SetRelativeVolume(100, 200);
        }
        FreeMemory(sample.data);
    }
    return 0;
}

/* Start the appropriate confirmation sequence, then wait for it to end. */
int ToggleMusic(void)
{
    void *music;
    long bytes;
    char name[16];
    struct ArchiveEntry entry;

    if (musicEnabled) {
        musicEnabled = 0;
        strcpy(name, "MIDIOFF.XMI");
    } else {
        musicEnabled = 1;
        strcpy(name, "MIDION.XMI");
    }

    if (CheckMidiIn() && !(bytes = gxFindFile(&archive, name, &entry, gxFIRST))) {
        music = AllocateMemory(entry.size);
        bytes = gxLibBuffer(&archive, name, 0L, entry.size, music);
        RegisterXmidi(music, bytes);
        MidiStop();
        PlaySequence(0);
        while (SequenceStatus() != SEQ_DONE)
            ;
        MidiStop();
        FreeMemory(music);
    }
    return 0;
}
