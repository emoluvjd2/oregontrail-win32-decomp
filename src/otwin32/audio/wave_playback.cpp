// MCIWRAP.CPP. Play the current recording on the wave device.
#include <windows.h>
#include "playback.h"
#include "mci_device.h"

// Start the wave device at zero and request a completion message. Clear
// the device ID if the callback window or the status query fails.
void PlayMCI()
{
    if (MciSupport::no_sound == 1) {
        return;
    }

    SoundState::mci_playing = 0;

    if (IsWindow((HWND)MCIWaveParams::mci_open.dwCallback) == 0) {
        MCIWaveParams::mci_open.wDeviceID = 0;
        return;
    }

    MCIWaveParams::mci_status.dwItem = MCI_STATUS_READY;
    if (mciSendCommandA(
            MCIWaveParams::mci_open.wDeviceID,
            MCI_STATUS,
            MCI_STATUS_ITEM,
            (DWORD)&MCIWaveParams::mci_status) != 0) {
        MCIWaveParams::mci_open.wDeviceID = 0;
        return;
    }

    MediaPlayData::mci_play.dwFrom = 0;
    if (mciSendCommandA(
            MCIWaveParams::mci_open.wDeviceID,
            MCI_PLAY,
            MCI_NOTIFY | MCI_FROM,
            (DWORD)&MediaPlayData::mci_play) == 0) {
        SoundState::mci_playing = 1;
    }
}

/**
 * Stop active wave playback through MCI and mark the wave channel as
 * having a pending stop when the command succeeds.
 */
void StopMCI()
{
    if (IsWindow((HWND)MCIWaveParams::mci_open.dwCallback) != 0) {
        MCIWaveParams::mci_status.dwItem = MCI_STATUS_READY;

        if (mciSendCommandA(
                MCIWaveParams::mci_open.wDeviceID,
                MCI_STATUS,
                MCI_STATUS_ITEM,
                (DWORD)&MCIWaveParams::mci_status) != 0) {
            MCIWaveParams::mci_open.wDeviceID = 0;
            return;
        }

        if (mciSendCommandA(
                MCIWaveParams::mci_open.wDeviceID,
                MCI_STOP,
                MCI_WAIT,
                (DWORD)&MCIWaveParams::mci_gen) == 0) {
            SoundState::mci_playing = 1;
        }
    }
}
