// TRVBOX.CPP. Journey history and landmark audio.
#include "gamevars.h"
#include "landmark.h"

unsigned int CLandmark::GetWaveNameID() { return 0xd0 + cStringsPerGroup * landmarkID + wavefilename; }
short *CUserGame::GetTripHistory() { return Visited; }
short CUserGame::GetTotalLandmarks() { return TotalLandmarks; }
short CUserGame::GetMilesToday() { return MilesToday; }
