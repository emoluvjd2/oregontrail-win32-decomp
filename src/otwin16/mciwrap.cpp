// Play recordings through the Windows Media Control Interface.
#include <windows.h>
#include <string.h>
#include <mmsystem.h>

#include "oregon.h"
#include "midi.h"
extern char exe_path[];
static int no_sound = 0;  // Skip playback until a wave file opens successfully.

void CloseMidi()
{
    // All four MIDI entry points return immediately on the CD.
    return;

    midi_playing = 0;

    midi_status.dwReturn = 0;
    if (mciSendCommand(midi_open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM,
                       (unsigned long)&midi_status) ||
        !midi_status.dwReturn) {
        midi_open.wDeviceID = 0;
        return;
    }

    mciSendCommand(midi_open.wDeviceID, MCI_CLOSE, MCI_WAIT, (unsigned long)&midi_gen);
    midi_open.wDeviceID = 0;
}

// OpenMidi builds its path in the same directory as OpenMCI.
void OpenMidi(HWND hWnd, signed char *filename)
{
    // The compiler retained the sequencer code after this return.
    return;

    int retval;
    signed char fn[100];

    Main::working = 1;
    SetCursor(LoadCursor(0, IDC_WAIT));

    midi_playing = 0;

    midi_status.dwCallback = hWnd;
    midi_gen.dwCallback = hWnd;
    midi_play.dwCallback = hWnd;
    midi_open.dwCallback = hWnd;

    midi_open.lpstrDeviceType = (LPCSTR)MCI_DEVTYPE_SEQUENCER;
    strcpy(fn, exe_path);
    strcat(fn, filename);
    midi_open.lpstrElementName = fn;
    retval = mciSendCommand(0, MCI_OPEN,
                            MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID | MCI_OPEN_ELEMENT | MCI_WAIT,
                            (unsigned long)&midi_open);
    if (!retval) {
        midi_available = 1;
    } else {
        midi_available = 0;
        if (retval == MCIERR_OUT_OF_MEMORY)
            MessageBox(hWnd,
                       OT_TEXT_AUDIO_MEMORY,
                       "Out of Memory", MB_ICONEXCLAMATION);
    }

    midi_status.dwItem = MCI_SEQ_STATUS_PORT;
    retval = mciSendCommand(midi_open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM,
                            (unsigned long)&midi_status);
    if (retval)
        midi_available = 0;
    // In the 3.1 headers, MIDI_MAPPER identifies the default port.
    if ((WORD)midi_status.dwReturn != (WORD)MIDI_MAPPER)
        midi_available = 0;

    // Leave the busy state even if the sequencer failed to open.
    Main::working = 0;
    SetCursor(LoadCursor(0, IDC_ARROW));
}

// PlayMidi takes a start flag despite the unsigned long parameter.
// A value of all ones omits MCI_FROM and uses the current position.
void PlayMidi(unsigned long from)
{
    // Disabled in this edition, just like OpenMidi and CloseMidi.
    return;

    // Keep the full MCI error code for mciGetErrorString.
    unsigned long retval;

    midi_playing = 0;

    if (!midi_available)
        return;

    if (!IsWindow((HWND)midi_open.dwCallback)) {
        midi_open.wDeviceID = 0;
        return;
    }

    // A failed status query invalidates the ID just like a lost window.
    midi_status.dwItem = MCI_STATUS_READY;
    if (mciSendCommand(midi_open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM,
                       (unsigned long)&midi_status)) {

        midi_open.wDeviceID = 0;
        return;
    }

    if (from != 0xffffffffUL) {
        // Any other argument restarts the sequencer at zero.
        midi_play.dwFrom = 0;
        retval = (long)mciSendCommand(midi_open.wDeviceID, MCI_PLAY,
                                      MCI_NOTIFY | MCI_FROM, (unsigned long)&midi_play);
    } else {
        retval = (long)mciSendCommand(midi_open.wDeviceID, MCI_PLAY, MCI_NOTIFY,
                                      (unsigned long)&midi_play);
    }

    if (!retval) {
        // Wait until the sequencer leaves the not-ready state.
        midi_status.dwItem = MCI_STATUS_MODE;
        do {
            mciSendCommand(midi_open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM, (unsigned long)&midi_status);
        } while (midi_status.dwReturn == MCI_MODE_NOT_READY);
        midi_playing = 1;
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

    if (!midi_available)
        return;

    if (!IsWindow((HWND)midi_open.dwCallback)) {
        midi_open.wDeviceID = 0;
        midi_playing = 0;
        return;
    }

    // The driver must still accept status commands before a stop.
    midi_status.dwItem = MCI_STATUS_READY;
    if (mciSendCommand(midi_open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM,
                       (unsigned long)&midi_status)) {

        midi_open.wDeviceID = 0;
        midi_playing = 0;
        return;
    }
    // This flag is cleared on an error from MCI_STOP.
    retval = mciSendCommand(midi_open.wDeviceID, MCI_STOP, MCI_WAIT,
                            (unsigned long)&midi_gen);
    if (retval)
        midi_playing = 0;
}

void CloseMCI()
{
    mci_playing = 0;

    if (mci_open.wDeviceID <= 0)
        return;

    // OpenMCI, PlayMCI and StopMCI set dwItem to MCI_STATUS_READY.
    // A status query has two results. The return code says whether
    // the command succeeded. The driver supplies the answer in dwReturn.
    //
    // Only a successful query with a nonzero result leads to MCI_CLOSE.
    // Both paths discard the ID so the next close returns immediately.

    mci_status.dwReturn = 0;
    if (mciSendCommand(mci_open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM,
                       (unsigned long)&mci_status) ||
        !mci_status.dwReturn) {
        mci_open.wDeviceID = 0;
        return;
    }

    // Wait for the close to finish before releasing the ID.
    mciSendCommand(mci_open.wDeviceID, MCI_CLOSE, MCI_WAIT, (unsigned long)&mci_gen);
    mci_open.wDeviceID = 0;
}

// Look for the waveform beside the executable, using the supplied name.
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

    strcpy(temp, fileName);
    temp[strlen(fileName) - 4] = '\0';

    mci_playing = 0;

    // Check the previous device before giving MCI the new name.
    mci_status.dwCallback = hWnd;
    mci_status.dwItem = MCI_STATUS_READY;
    mci_status.dwReturn = 0;
    if (!mciSendCommand(mci_open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM,
                        (unsigned long)&mci_status) ||
        mci_status.dwReturn == 1)
    {
        CloseMCI();
    }

    // MCI_OPEN fills in the device ID used by later calls.
    mci_gen.dwCallback = hWnd;
    mci_play.dwCallback = hWnd;
    mci_open.dwCallback = hWnd;

    mci_open.lpstrDeviceType = (LPCSTR)MCI_DEVTYPE_WAVEFORM_AUDIO;

    strcpy(fn, exe_path);
    strcat(fn, temp);
    strcat(fn, ".s");
    mci_open.lpstrElementName = fn;
    retval = mciSendCommand(0, MCI_OPEN,
                            MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID | MCI_OPEN_ELEMENT | MCI_WAIT,
                            (unsigned long)&mci_open);
    // Test the device by playing from zero to zero before accepting it.
    if (!retval) {
        mci_play.dwFrom = 0;
        mci_play.dwTo = 0;
        retval = mciSendCommand(mci_open.wDeviceID, MCI_PLAY, MCI_WAIT | MCI_FROM | MCI_TO,
                                (unsigned long)&mci_play);
        mci_play.dwTo = 0xffffffffUL;
    }
    // A failed open or test of the .s file causes one retry with .m.
    if (retval) {
        CloseMCI();
        strcpy(fn, exe_path);
        strcat(fn, temp);
        strcat(fn, ".m");
        mci_open.lpstrElementName = fn;
        retval = mciSendCommand(mci_open.wDeviceID, MCI_OPEN,
                                MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID | MCI_OPEN_ELEMENT | MCI_WAIT,
                                (unsigned long)&mci_open);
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
    SetCursor(LoadCursor(0, IDC_ARROW));
}

// Start at the beginning and notify the caller when the command finishes.
void PlayMCI()
{
    int retval;

    if (no_sound == 1)
        return;

    mci_playing = 0;

    if (!IsWindow((HWND)mci_open.dwCallback)) {
        mci_open.wDeviceID = 0;
        return;
    }

    // A successful query is enough here. The CD ignores dwReturn.
    mci_status.dwItem = MCI_STATUS_READY;
    if (mciSendCommand(mci_open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM,
                       (unsigned long)&mci_status)) {

        mci_open.wDeviceID = 0;
        return;
    }

    mci_play.dwFrom = 0;
    retval = mciSendCommand(mci_open.wDeviceID, MCI_PLAY,
                            MCI_NOTIFY | MCI_FROM, (unsigned long)&mci_play);
    if (!retval)
        mci_playing = 1;
}

// Leave the device open for another call to PlayMCI.
void StopMCI()
{
    int retval;

    if (!IsWindow((HWND)mci_open.dwCallback)) {
        // Without a valid callback window, leave the device ID alone.
        return;
    }
    mci_status.dwItem = MCI_STATUS_READY;
    if (mciSendCommand(mci_open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM,
                       (unsigned long)&mci_status)) {
        // StopMCI also discards the ID if the device query fails.
        mci_open.wDeviceID = 0;
        return;
    }

    retval = mciSendCommand(mci_open.wDeviceID, MCI_STOP, MCI_WAIT,
                            (unsigned long)&mci_gen);
    // The CD marks the device as playing after a successful stop.
    if (!retval)
        mci_playing = 1;
}
