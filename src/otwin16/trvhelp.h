#ifndef OTWIN16_TRVHELP_H
#define OTWIN16_TRVHELP_H
#include "otctrl.h"

// Separate objects check the packed size of each function-local dialog record.
#define CHECK_DIALOG_SIZE(type, bytes) ((void)sizeof(char[sizeof(type) == (bytes) ? 1 : -1]))

#include "midi.h"
#endif
