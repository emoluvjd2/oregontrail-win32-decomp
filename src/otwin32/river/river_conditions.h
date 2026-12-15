#ifndef OTWIN_RIVER_CONDITIONS_H
#define OTWIN_RIVER_CONDITIONS_H

#include "../trail/usergame.h"
#include "../trail/landmark.h"

// TRVDLG.CPP and RIVMODEL.CPP. Rain changes the dimensions and difficulty.
inline short CLandmark::GetRiverWidth()
{
    return riverwidth + CUserGame::usergame->GetAccumrain() * 15 / 100;
}

inline short CLandmark::GetRiverDepth()
{
    return CUserGame::usergame->GetAccumrain() * 2 / 10 + riverdepth * 10;
}

inline short CLandmark::GetRiverDifficulty()
{
    return CUserGame::usergame->GetAccumrain() / 100 + riverdifficulty;
}

#endif
