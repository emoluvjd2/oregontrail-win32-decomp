#include "module.h"

// LANDMARK.H, lines 121-124.
OTWIN_MODULE_INLINE short CLandmark::GetLandmarkID()
{
    return landmarkID;
}

// LANDMARK.H, lines 242-245.
OTWIN_MODULE_INLINE short CLandmark::GetRiverDifficulty()
{
    return riverdifficulty + Game::usergame->GetAccumrain() / 100;
}
