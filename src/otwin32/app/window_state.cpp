// OREGON.CPP. The main window tracks the first shop visit and whether
// a recording is playing while the player moves between dialogs.
#include "application_runtime_lifecycle.h"
#include "../audio/playback_state.h"

// A new journey starts with an outfitting visit. Later stores sell
// supplies to a party that already has a wagon and an inventory.
int MainWindow::firstShop;

// The raft dialog checks this flag to avoid restarting the river sound.
int SoundState::mci_playing;
