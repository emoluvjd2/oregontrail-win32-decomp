// MCIWRAP.CPP. Windows MIDI and wave device setup.
#include "../app/main.h"
#include "../app/app_directory.h"

#include <windows.h>
#include "playback.h"
#include "mci_device.h"
#include <string.h>

int MciSupport::no_sound = 0;

/**
 * Stop and close the active MIDI MCI device, then clear the active
 * device identifier regardless of whether the status query succeeds.
 */
void CloseMidi()
{
    SoundState::midi_playing = 0;
    MciChannel::midi_status.dwReturn = 0;

    if (mciSendCommandA(
            MciChannel::midi_open.wDeviceID,
            MCI_STATUS,
            MCI_STATUS_ITEM,
            (DWORD)&MciChannel::midi_status) == 0 &&
        MciChannel::midi_status.dwReturn != 0) {
        mciSendCommandA(
            MciChannel::midi_open.wDeviceID,
            MCI_CLOSE,
            MCI_WAIT,
            (DWORD)&MciChannel::midi_gen);
        MciChannel::midi_open.wDeviceID = 0;
        return;
    }

    MciChannel::midi_open.wDeviceID = 0;
}

// MCIWRAP.CPP, lines 31-78.
// Open the named file beside the executable. Keep MIDI available only
// if the sequencer opens and its port query returns -1.
void OpenMidi(void* hWnd, const char* filename)
{
    MCIERROR retval;
    char fn[100];

    Main::working = 1;
    SetCursor(LoadCursorA(0, IDC_WAIT));

    SoundState::midi_playing = 0;
    // All sequencer commands share the window that will receive the
    // completion notice, even when playback starts in a later call.
    MciChannel::midi_status.dwCallback = (DWORD)hWnd;
    MciChannel::midi_gen.dwCallback = (DWORD)hWnd;
    MediaPlayData::midi_play.dwCallback = (DWORD)hWnd;
    MciChannel::midi_open.dwCallback = (DWORD)hWnd;
    MciChannel::midi_open.lpstrDeviceType = (LPCSTR)MCI_DEVTYPE_SEQUENCER;

    strcpy(fn, AppLocation::exe_path);
    strcat(fn, filename);

    MciChannel::midi_open.lpstrElementName = fn;
    retval = mciSendCommandA(
        0, MCI_OPEN,
        MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID | MCI_OPEN_ELEMENT | MCI_WAIT,
        (DWORD)&MciChannel::midi_open);
    if (retval == 0) {
        MciSupport::midi_available = 1;
    } else {
        MciSupport::midi_available = 0;
        if (retval == MCIERR_OUT_OF_MEMORY) {
            MessageBoxA(
                hWnd,
                OT_TEXT_AUDIO_MEMORY,
                "Out of Memory",
                MB_ICONEXCLAMATION);
        }
    }

    // Reject a specific output port. The MIDI mapper reports all bits
    // set in the low word, which becomes -1 as a signed short.
    MciChannel::midi_status.dwItem = MCI_SEQ_STATUS_PORT;
    if (mciSendCommandA(
            MciChannel::midi_open.wDeviceID,
            MCI_STATUS,
            MCI_STATUS_ITEM,
            (DWORD)&MciChannel::midi_status) != 0) {
        MciSupport::midi_available = 0;
    }
    if ((short)MciChannel::midi_status.dwReturn != -1) {
        MciSupport::midi_available = 0;
    }

    Main::working = 0;
    SetCursor(LoadCursorA(0, IDC_ARROW));
}

// A from value of -1 keeps the current position. Any other value starts
// at zero. Wait for the sequencer to leave its not-ready state.
void PlayMidi(unsigned long from)
{
    MCIERROR retval;
    char errorStr[256];

    SoundState::midi_playing = 0;
    if (MciSupport::midi_available == 0) {
        return;
    }

    // The window that opened the sequence may have closed while the
    // music was stopped. A new owner will need a fresh device ID.
    if (IsWindow((HWND)MciChannel::midi_open.dwCallback) == 0) {
        MciChannel::midi_open.wDeviceID = 0;
        return;
    }

    MciChannel::midi_status.dwItem = MCI_STATUS_READY;
    if (mciSendCommandA(
            MciChannel::midi_open.wDeviceID,
            MCI_STATUS,
            MCI_STATUS_ITEM,
            (DWORD)&MciChannel::midi_status) != 0) {
        MciChannel::midi_open.wDeviceID = 0;
        return;
    }

    // Omitting MCI_FROM resumes the sequence. Supplying the flag always
    // rewinds to the start, regardless of the value passed in.
    if (from != (unsigned long)-1) {
        MediaPlayData::midi_play.dwFrom = 0;
        retval = mciSendCommandA(
            MciChannel::midi_open.wDeviceID,
            MCI_PLAY,
            MCI_NOTIFY | MCI_FROM,
            (DWORD)&MediaPlayData::midi_play);
    } else {
        retval = mciSendCommandA(
            MciChannel::midi_open.wDeviceID,
            MCI_PLAY,
            MCI_NOTIFY,
            (DWORD)&MediaPlayData::midi_play);
    }

    // A successful request can precede the first playable moment.
    // Keep the playing flag clear while the driver reports not ready.
    if (retval == 0) {
        MciChannel::midi_status.dwItem = MCI_STATUS_MODE;
        do {
            mciSendCommandA(
                MciChannel::midi_open.wDeviceID,
                MCI_STATUS,
                MCI_STATUS_ITEM,
                (DWORD)&MciChannel::midi_status);
        } while (MciChannel::midi_status.dwReturn == MCI_MODE_NOT_READY);
        SoundState::midi_playing = 1;
        return;
    }

    if (mciGetErrorStringA(retval, errorStr, sizeof(errorStr)) != 0) {
        MessageBoxA(0, errorStr, "Midi Error", 0);
        return;
    }
    MessageBoxA(0, "Unknown error.", "Midi Error", 0);
}

// Stop the sequencer synchronously. A successful stop leaves midi_playing
// unchanged here. A failed stop clears it.
void StopMidi()
{
    if (MciSupport::midi_available == 0) {
        return;
    }

    if (IsWindow((HWND)MciChannel::midi_open.dwCallback) == 0) {
        MciChannel::midi_open.wDeviceID = 0;
        SoundState::midi_playing = 0;
        return;
    }

    MciChannel::midi_status.dwItem = MCI_STATUS_READY;
    if (mciSendCommandA(
            MciChannel::midi_open.wDeviceID,
            MCI_STATUS,
            MCI_STATUS_ITEM,
            (DWORD)&MciChannel::midi_status) != 0) {
        MciChannel::midi_open.wDeviceID = 0;
        SoundState::midi_playing = 0;
        return;
    }

    if (mciSendCommandA(
            MciChannel::midi_open.wDeviceID,
            MCI_STOP,
            MCI_WAIT,
            (DWORD)&MciChannel::midi_gen) != 0) {
        SoundState::midi_playing = 0;
    }
}

// MCIWRAP.CPP (Win16 9:0304). Release the wave device and clear its ID.
void CloseMCI()
{
    SoundState::mci_playing = 0;

    if (MCIWaveParams::mci_open.wDeviceID > 0) {
        MCIWaveParams::mci_status.dwReturn = 0;

        if (mciSendCommandA(
                MCIWaveParams::mci_open.wDeviceID,
                MCI_STATUS,
                MCI_STATUS_ITEM,
                (DWORD)&MCIWaveParams::mci_status) == 0 &&
            MCIWaveParams::mci_status.dwReturn != 0) {
            mciSendCommandA(
                MCIWaveParams::mci_open.wDeviceID,
                MCI_CLOSE,
                MCI_WAIT,
                (DWORD)&MCIWaveParams::mci_gen);
            MCIWaveParams::mci_open.wDeviceID = 0;
            return;
        }

        MCIWaveParams::mci_open.wDeviceID = 0;
    }
}

// MCIWRAP.CPP, lines 196-271.
// Try the .s file beside the executable and test it with a zero-length
// play request. If either step fails, try the same base name with .m.
void OpenMCI(void* hWnd, const char* fileName)
{
    MCIERROR retval;
    unsigned int clip_length;
    char temp[20];
    char fn[100];

    if (MciSupport::no_sound == 1) {
        return;
    }

    Main::working = 1;
    SetCursor(LoadCursorA(0, IDC_WAIT));

    strcpy(temp, fileName);
    clip_length = strlen(fileName);

    SoundState::mci_playing = 0;
    MCIWaveParams::mci_status.dwCallback = (DWORD)hWnd;
    MCIWaveParams::mci_status.dwReturn = 0;
    MCIWaveParams::mci_status.dwItem = MCI_STATUS_READY;
    // Callers supply a name with a four-character extension. Both disc
    // variants use the same stem with a single-letter extension.
    temp[clip_length - 4] = '\0';
    if (mciSendCommandA(
            MCIWaveParams::mci_open.wDeviceID,
            MCI_STATUS,
            MCI_STATUS_ITEM,
            (DWORD)&MCIWaveParams::mci_status) == 0 ||
        MCIWaveParams::mci_status.dwReturn == TRUE) {
        CloseMCI();
    }

    MCIWaveParams::mci_gen.dwCallback = (DWORD)hWnd;
    MediaPlayData::mci_play.dwCallback = (DWORD)hWnd;
    MCIWaveParams::mci_open.dwCallback = (DWORD)hWnd;
    MCIWaveParams::mci_open.lpstrDeviceType = (LPCSTR)MCI_DEVTYPE_WAVEFORM_AUDIO;

    strcpy(fn, AppLocation::exe_path);
    strcat(fn, temp);
    strcat(fn, ".s");

    MCIWaveParams::mci_open.lpstrElementName = fn;
    retval = mciSendCommandA(
        0,
        MCI_OPEN,
        MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID | MCI_OPEN_ELEMENT | MCI_WAIT,
        (DWORD)&MCIWaveParams::mci_open);
    if (retval == 0) {
        // Ask the driver to start and stop at zero. This catches devices
        // that accept the file but fail on the first playback request.
        MediaPlayData::mci_play.dwFrom = 0;
        MediaPlayData::mci_play.dwTo = 0;
        retval = mciSendCommandA(
            MCIWaveParams::mci_open.wDeviceID,
            MCI_PLAY,
            MCI_WAIT | MCI_FROM | MCI_TO,
            (DWORD)&MediaPlayData::mci_play);
        // Subsequent playback should run to the end of the recording.
        MediaPlayData::mci_play.dwTo = (DWORD)-1;
    }

    if (retval != 0) {
        CloseMCI();
        strcpy(fn, AppLocation::exe_path);
        strcat(fn, temp);
        strcat(fn, ".m");
        MCIWaveParams::mci_open.lpstrElementName = fn;
        retval = mciSendCommandA(
            MCIWaveParams::mci_open.wDeviceID,
            MCI_OPEN,
            MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID | MCI_OPEN_ELEMENT | MCI_WAIT,
            (DWORD)&MCIWaveParams::mci_open);
    }

    // Remember the result across calls. A failed fallback suppresses
    // further attempts while no_sound remains set.
    if (retval == 0) {
        MciSupport::no_sound = 0;
    } else {
        MciSupport::no_sound = 1;
    }

    if (retval == MCIERR_OUT_OF_MEMORY) {
        MessageBoxA(
            hWnd,
            OT_TEXT_AUDIO_MEMORY,
            "Out of Memory",
            MB_ICONEXCLAMATION);
    }

    Main::working = 0;
    SetCursor(LoadCursorA(0, IDC_ARROW));
}
