#ifndef OTMAC_RIVER_H
#define OTMAC_RIVER_H

#include "model.h"

namespace otmac {

// The names are descriptive. The Mac stores the dimensions in two bytes.
struct RiverDimensions {
    std::uint8_t depthHalfFeet;
    std::uint8_t widthTensOfFeet;
};

void UpdateRiver(int landmark, std::uint16_t accumulatedRain, RiverDimensions& river);

// Items of the River Crossing dialog and the separate DITL notices.
enum class RiverChoice { Ford = 1, Caulk, Ferry, Guide, Help };
enum class RiverNotice {
    Proceed = 0, TooShallowToFloat = 8071, FerryNotRunning, NeedFare, NeedClothing, Help
};

bool RiverChoiceAvailable(int landmark, RiverChoice choice);
RiverNotice CheckRiverChoice(RiverChoice choice, const RiverDimensions& river,
                             std::int32_t cents, std::int16_t clothing);

enum class RiverOutcome { Safe, Swamped, Tipped, StuckInMud, WetSupplies };

struct CrossingResult {
    RiverChoice method;
    RiverOutcome outcome;
    int difficulty;
};

// Host input for the case where the Mac did not initialize a difficulty base.
int GetRiverDifficulty(int landmark, std::uint16_t accumulatedRain, std::int16_t fallbackBase);
CrossingResult CrossRiver(RiverChoice choice, int landmark, const RiverDimensions& river,
                          std::uint16_t accumulatedRain, std::int16_t fallbackBase, RandomDraw& draw);

}  // namespace otmac

#endif
