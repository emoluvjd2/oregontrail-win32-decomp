#include "oregon.h"
#include "app/playback_commands.h"
#include "app/midi_device.h"
#include "app/playback_status.h"
#include <string.h>
static int no_sound = 0;
#include "midi.h"
void CloseMidi()
{
    // All four MIDI entry points return immediately on the CD.
    return;

    MidiDevice::midi_playing = 0;

    Playback::midi_status.dwReturn = 0;
    if (mciSendCommand(MidiDevice::midi_open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM,
                       (unsigned long)&Playback::midi_status) ||
        !Playback::midi_status.dwReturn) {
#if __BORLANDC__ >= 0x500
        // BC3.1 merges identical exits. BC5 needs a shared label here
        // and in the other close, play and stop paths below.
        goto closed;
#else
        MidiDevice::midi_open.wDeviceID = 0;
        return;
#endif
    }

    mciSendCommand(MidiDevice::midi_open.wDeviceID, MCI_CLOSE, MCI_WAIT, (unsigned long)&Playback::midi_gen);
#if __BORLANDC__ >= 0x500
closed:
#endif
    MidiDevice::midi_open.wDeviceID = 0;
}

// OpenMidi builds its path in the same directory as OpenMCI.
#if __BORLANDC__ >= 0x500
// In both open routines BC5 needs 286 mode to pass cursor resources
// as two words. Restore 386 mode for the 32-bit MCI parameters.
// BC3.1 generates both forms without these switches.
#pragma option -2
#endif
void OpenMidi(HWND hWnd, signed char *filename)
{
    // The compiler retained the sequencer code after this return.
    return;

    int retval;
    signed char fn[100];

    Main::working = 1;
    SetCursor(LoadCursor(0, IDC_WAIT));

#if __BORLANDC__ >= 0x500
#pragma option -3
#endif
    MidiDevice::midi_playing = 0;

    Playback::midi_status.dwCallback = hWnd;
    Playback::midi_gen.dwCallback = hWnd;
    Playback::midi_play.dwCallback = hWnd;
    MidiDevice::midi_open.dwCallback = hWnd;

    MidiDevice::midi_open.lpstrDeviceType = (LPCSTR)MCI_DEVTYPE_SEQUENCER;
    strcpy(fn, Playback::exe_path);
    strcat(fn, filename);
    MidiDevice::midi_open.lpstrElementName = fn;
    retval = mciSendCommand(0, MCI_OPEN,
                            MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID | MCI_OPEN_ELEMENT | MCI_WAIT,
                            (unsigned long)&MidiDevice::midi_open);
    if (!retval) {
        Playback::midi_available = 1;
    } else {
        Playback::midi_available = 0;
        if (retval == MCIERR_OUT_OF_MEMORY)
            MessageBox(hWnd,
                       OT_TEXT_AUDIO_MEMORY,
                       "Out of Memory", MB_ICONEXCLAMATION);
    }

    Playback::midi_status.dwItem = MCI_SEQ_STATUS_PORT;
    retval = mciSendCommand(MidiDevice::midi_open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM,
                            (unsigned long)&Playback::midi_status);
    if (retval)
        Playback::midi_available = 0;
    // In the 3.1 headers, MIDI_MAPPER identifies the default port.
    if ((WORD)Playback::midi_status.dwReturn != (WORD)MIDI_MAPPER)
        Playback::midi_available = 0;

    // Leave the busy state even if the sequencer failed to open.
    Main::working = 0;
#if __BORLANDC__ >= 0x500
#pragma option -2
#endif
    SetCursor(LoadCursor(0, IDC_ARROW));
#if __BORLANDC__ >= 0x500
#pragma option -3
#endif
}

// PlayMidi takes a start flag despite the unsigned long parameter.
// A value of all ones omits MCI_FROM and uses the current position.
void PlayMidi(unsigned long from)
{
    // Disabled in this edition, just like OpenMidi and CloseMidi.
    return;

    // Keep the full MCI error code for mciGetErrorString.
    unsigned long retval;

    MidiDevice::midi_playing = 0;

    if (!Playback::midi_available)
        return;

    if (!IsWindow((HWND)MidiDevice::midi_open.dwCallback)) {
#if __BORLANDC__ >= 0x500
        goto unavailable;
#else
        MidiDevice::midi_open.wDeviceID = 0;
        return;
#endif
    }

    // A failed status query invalidates the ID just like a lost window.
    Playback::midi_status.dwItem = MCI_STATUS_READY;
    if (mciSendCommand(MidiDevice::midi_open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM,
                       (unsigned long)&Playback::midi_status)) {

#if __BORLANDC__ >= 0x500
unavailable:
#endif
        MidiDevice::midi_open.wDeviceID = 0;
        return;
    }

    if (from != 0xffffffffUL) {
        // Any other argument restarts the sequencer at zero.
        Playback::midi_play.dwFrom = 0;
        retval = (long)mciSendCommand(MidiDevice::midi_open.wDeviceID, MCI_PLAY,
                                      MCI_NOTIFY | MCI_FROM, (unsigned long)&Playback::midi_play);
    } else {
        retval = (long)mciSendCommand(MidiDevice::midi_open.wDeviceID, MCI_PLAY, MCI_NOTIFY,
                                      (unsigned long)&Playback::midi_play);
    }

    if (!retval) {
        // Wait until the sequencer leaves the not-ready state.
        Playback::midi_status.dwItem = MCI_STATUS_MODE;
        do {
            mciSendCommand(MidiDevice::midi_open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM, (unsigned long)&Playback::midi_status);
        } while (Playback::midi_status.dwReturn == MCI_MODE_NOT_READY);
        MidiDevice::midi_playing = 1;
    } else {
        signed char errorStr[128];
        if (mciGetErrorString(retval, errorStr, sizeof errorStr))
            MessageBox(0, errorStr, "Midi Error", 0);
        else
            MessageBox(0, "Unknown error.", "Midi Error", 0);
    }
}

// Stop the sequencer only if the previous open found the mapper.
void StopMidi()
{
    // No MIDI commands are sent by this build.
    return;

    int retval;

    if (!Playback::midi_available)
        return;

    if (!IsWindow((HWND)MidiDevice::midi_open.dwCallback)) {
#if __BORLANDC__ >= 0x500
        goto unavailable;
#else
        MidiDevice::midi_open.wDeviceID = 0;
        MidiDevice::midi_playing = 0;
        return;
#endif
    }

    // The driver must still accept status commands before a stop.
    Playback::midi_status.dwItem = MCI_STATUS_READY;
    if (mciSendCommand(MidiDevice::midi_open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM,
                       (unsigned long)&Playback::midi_status)) {

#if __BORLANDC__ >= 0x500
unavailable:
#endif
        MidiDevice::midi_open.wDeviceID = 0;
        MidiDevice::midi_playing = 0;
        return;
    }
    // This flag is cleared on an error from MCI_STOP.
    retval = mciSendCommand(MidiDevice::midi_open.wDeviceID, MCI_STOP, MCI_WAIT,
                            (unsigned long)&Playback::midi_gen);
    if (retval)
        MidiDevice::midi_playing = 0;
}

void CloseMCI()
{
    PlaybackStatus::mci_playing = 0;

    if (Playback::mci_open.wDeviceID <= 0)
        return;

    // OpenMCI, PlayMCI and StopMCI set dwItem to MCI_STATUS_READY.
    // A status query has two results. The return code says whether
    // the command succeeded. The driver supplies the answer in dwReturn.
    //
    // Only a successful query with a nonzero result leads to MCI_CLOSE.
    // Both paths discard the ID so the next close returns immediately.

    Playback::mci_status.dwReturn = 0;
    if (mciSendCommand(Playback::mci_open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM,
                       (unsigned long)&Playback::mci_status) ||
        !Playback::mci_status.dwReturn) {
#if __BORLANDC__ >= 0x500
        goto closed;
#else
        Playback::mci_open.wDeviceID = 0;
        return;
#endif
    }

    // Wait for the close to finish before releasing the ID.
    mciSendCommand(Playback::mci_open.wDeviceID, MCI_CLOSE, MCI_WAIT, (unsigned long)&Playback::mci_gen);
#if __BORLANDC__ >= 0x500
closed:
#endif
    Playback::mci_open.wDeviceID = 0;
}

// Look for the waveform beside the executable, using the supplied name.
#if __BORLANDC__ >= 0x500
#pragma option -2
#endif
void OpenMCI(HWND hWnd, signed char *fileName)
{
    int retval;
    signed char temp[20];
    signed char fn[100];

    // If both file choices failed, suppress subsequent open attempts.
    if (no_sound == 1)
        return;

    Main::working = 1;
    SetCursor(LoadCursor(0, IDC_WAIT));

#if __BORLANDC__ >= 0x500
#pragma option -3
#endif
    strcpy(temp, fileName);
    temp[strlen(fileName) - 4] = '\0';

    PlaybackStatus::mci_playing = 0;

    // Check the previous device before giving MCI the new name.
    Playback::mci_status.dwCallback = hWnd;
    Playback::mci_status.dwItem = MCI_STATUS_READY;
    Playback::mci_status.dwReturn = 0;
    if (!mciSendCommand(Playback::mci_open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM,
                        (unsigned long)&Playback::mci_status) ||
        Playback::mci_status.dwReturn == 1)
    {
        CloseMCI();
    }

    // MCI_OPEN fills in the device ID used by later calls.
    Playback::mci_gen.dwCallback = hWnd;
    Playback::mci_play.dwCallback = hWnd;
    Playback::mci_open.dwCallback = hWnd;

    Playback::mci_open.lpstrDeviceType = (LPCSTR)MCI_DEVTYPE_WAVEFORM_AUDIO;

    strcpy(fn, Playback::exe_path);
    strcat(fn, temp);
    strcat(fn, ".s");
    Playback::mci_open.lpstrElementName = fn;
    retval = mciSendCommand(0, MCI_OPEN,
                            MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID | MCI_OPEN_ELEMENT | MCI_WAIT,
                            (unsigned long)&Playback::mci_open);
    // Test the device by playing from zero to zero before accepting it.
    if (!retval) {
        Playback::mci_play.dwFrom = 0;
        Playback::mci_play.dwTo = 0;
        retval = mciSendCommand(Playback::mci_open.wDeviceID, MCI_PLAY, MCI_WAIT | MCI_FROM | MCI_TO,
                                (unsigned long)&Playback::mci_play);
        Playback::mci_play.dwTo = 0xffffffffUL;
    }
    // A failed open or test of the .s file causes one retry with .m.
    if (retval) {
        CloseMCI();
        strcpy(fn, Playback::exe_path);
        strcat(fn, temp);
        strcat(fn, ".m");
        Playback::mci_open.lpstrElementName = fn;
        retval = mciSendCommand(Playback::mci_open.wDeviceID, MCI_OPEN,
                                MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID | MCI_OPEN_ELEMENT | MCI_WAIT,
                                (unsigned long)&Playback::mci_open);
    }

    if (!retval)
        no_sound = 0;
    else
        no_sound = 1;

    if (retval == MCIERR_OUT_OF_MEMORY)
        MessageBox(hWnd,
                   OT_TEXT_AUDIO_MEMORY,
                   "Out of Memory", MB_ICONEXCLAMATION);

    Main::working = 0;
#if __BORLANDC__ >= 0x500
#pragma option -2
#endif
    SetCursor(LoadCursor(0, IDC_ARROW));
#if __BORLANDC__ >= 0x500
#pragma option -3
#endif
}

// Start at the beginning and notify the caller when the command finishes.
void PlayMCI()
{
    int retval;

    if (no_sound == 1)
        return;

    PlaybackStatus::mci_playing = 0;

    if (!IsWindow((HWND)Playback::mci_open.dwCallback)) {
#if __BORLANDC__ >= 0x500
        goto unavailable;
#else
        Playback::mci_open.wDeviceID = 0;
        return;
#endif
    }

    // A successful query is enough here. The CD ignores dwReturn.
    Playback::mci_status.dwItem = MCI_STATUS_READY;
    if (mciSendCommand(Playback::mci_open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM,
                       (unsigned long)&Playback::mci_status)) {

#if __BORLANDC__ >= 0x500
unavailable:
#endif
        Playback::mci_open.wDeviceID = 0;
        return;
    }

    Playback::mci_play.dwFrom = 0;
    retval = mciSendCommand(Playback::mci_open.wDeviceID, MCI_PLAY,
                            MCI_NOTIFY | MCI_FROM, (unsigned long)&Playback::mci_play);
    if (!retval)
        PlaybackStatus::mci_playing = 1;
}

// Leave the device open for another call to PlayMCI.
void StopMCI()
{
    int retval;

    if (!IsWindow((HWND)Playback::mci_open.dwCallback)) {
        // Without a valid callback window, leave the device ID alone.
        return;
    }
    Playback::mci_status.dwItem = MCI_STATUS_READY;
    if (mciSendCommand(Playback::mci_open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM,
                       (unsigned long)&Playback::mci_status)) {
        // StopMCI also discards the ID if the device query fails.
        Playback::mci_open.wDeviceID = 0;
        return;
    }

    retval = mciSendCommand(Playback::mci_open.wDeviceID, MCI_STOP, MCI_WAIT,
                            (unsigned long)&Playback::mci_gen);
    // The CD marks the device as playing after a successful stop.
    if (!retval)
        PlaybackStatus::mci_playing = 1;
}

typedef char MCIWaveSize[sizeof(tagMCI_WAVE_OPEN_PARMS) == 24 ? 1 : -1];
typedef char MCIOpenSize[sizeof(tagMCI_OPEN_PARMS) == 20 ? 1 : -1];
