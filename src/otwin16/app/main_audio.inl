// OREGON.CPP. Audio state follows the application path in DGROUP.
char Playback::exe_path[80];

// OpenMCI tries the .s file and then the .m file beside the application.
// Each attempt starts with a fresh copy of the directory.

// Wave and MIDI operations keep separate MCI parameter blocks.
// Each block stays valid after a command has been sent.
tagMCI_GENERIC_PARMS Playback::mci_gen;
tagMCI_PLAY_PARMS Playback::mci_play;
tagMCI_STATUS_PARMS Playback::mci_status;
tagMCI_WAVE_OPEN_PARMS Playback::mci_open;
tagMCI_GENERIC_PARMS Playback::midi_gen;
tagMCI_PLAY_PARMS Playback::midi_play;
tagMCI_STATUS_PARMS Playback::midi_status;
tagMCI_OPEN_PARMS MidiDevice::midi_open;

int MidiDevice::midi_playing;
int Playback::midi_available;
int PlaybackStatus::mci_playing;
