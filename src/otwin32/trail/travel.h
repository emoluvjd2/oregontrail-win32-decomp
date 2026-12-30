#ifndef OTWIN_TRAVEL_H
#define OTWIN_TRAVEL_H

#include "travel_class.h"

// One WM_TIMER message advances the trail clock by a tick. The speed
// setting scales the length of a half day from a base of half a second.
#define kTravelTimer  4900
#define kTravelTickMs 50
#define kHalfDayMs    500

// The panel and the journal use the same groups of captions.
#define IDS_RATIONS      80
#define IDS_PACE         96
#define IDS_GROUP_HEALTH 176

int IsAtLandmark();

#endif
