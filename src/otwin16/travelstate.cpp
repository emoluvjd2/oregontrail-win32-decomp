// TRAVEL.CPP. Journey decisions, distances and landmark resources.
#include "gamevars.h"
#include "landmark.h"

unsigned int CLandmark::GetLittleBmpID() { return littlebmp; }
void CUserGame::SetPace(short pace) { Pace = pace; }
void CUserGame::SetRations(short rations) { Rations = rations; }
short CUserGame::GetTotalMiles() { return TotalMiles; }
short CLandmark::FerryAvail() { return hasferry; }
short CLandmark::GuideAvail() { return hasguide; }
unsigned int CLandmark::GetShortName() { return 0xd0 + cStringsPerGroup * landmarkID + shortname; }
short CLandmark::GuideBookPage() { return guidebookpage; }
