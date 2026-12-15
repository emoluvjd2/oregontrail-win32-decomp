#include "usergame.h"
#include "landmark.h"
#include "trail/route.h"
CLandmark *Route::landmark = 0;
#ifndef OTWIN_GROUPED

// The separate object builds provide the weather and name accessors here.
short CUserGame::GetAccumsnow() { return Accumsnow; }
short CUserGame::GetWeather() { return Weather; }
unsigned int CLandmark::GetName() { return 0xd0 + cStringsPerGroup * landmarkID + landmarkname; }
#endif
