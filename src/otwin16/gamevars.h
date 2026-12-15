#ifndef OTWIN16_GAMEVARS_H
#define OTWIN16_GAMEVARS_H

#include "usergame.h"
#include "constant.h"

// The saved game survives transitions between the application windows.
// Its pointer belongs to USERGAME.CPP. Route, event, grave and message
// data are declared separately so each module sees only what it uses.
struct Game {
    static CUserGame *usergame;
};

#endif
