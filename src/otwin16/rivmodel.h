#ifndef OTWIN16_RIVMODEL_H
#define OTWIN16_RIVMODEL_H

// Return the number of days to wait before crossing. A result of -1
// sends the party back to the method dialog without advancing the day.
short pascal SetupRiverCrossing(unsigned int hWnd, short method);

// Apply losses to the wagon and party, prepare the journal entry and
// return any extra days lost during the crossing.
short pascal DoRiverCrossing(unsigned int hWnd);

// SetupRiverCrossing records the player's intended method.
// DoRiverCrossing chooses the actual outcome. The river animation
// uses the outcome to show a safe arrival, a delay or a loss.
// RIVMODEL.CPP and TRAVEL.CPP share it through crossing_result.h.

// The dialog offers five choices. A guide chooses a ford or a float
// based on the depth. Waiting reopens the dialog the next day.
// Only the first three choices have their own crossing animations.
const int ford = 100;
const int caulk = 101;
const int ferry = 102;
const int guide = 103;
const int waitandsee = 104;

const int fordOK = 0;
const int fordStuck = 1;
const int fordSink = 2;
const int fordTip = 3;
const int floatOK = 4;
const int floatTip = 5;
const int ferryOK = 6;
const int ferryBreak = 7;

#endif
