#include "river.h"

namespace otmac {

enum RiverLandmark { KansasRiver = 0, BigBlueRiver = 1, GreenRiver = 8, SnakeRiver = 11 };

// Model 2c9c selects the four crossings. The helper at 2dbc computes both
// dimensions. At other landmarks the caller leaves the previous values alone.
void UpdateRiver(int landmark, std::uint16_t accumulatedRain, RiverDimensions &river)
{
    int depth, width;
    switch (landmark) {
    case KansasRiver:
        depth = 2;
        width = 600;
        break;
    case BigBlueRiver:
        depth = 2;
        width = 220;
        break;
    case GreenRiver:
        depth = 40;
        width = 400;
        break;
    case SnakeRiver:
        depth = 12;
        width = 1000;
        break;
    default:
        return;
    }

    river.depthHalfFeet = static_cast<std::uint8_t>(depth + accumulatedRain / 25);
    width += accumulatedRain * 3L / 20;
    river.widthTensOfFeet = static_cast<std::uint8_t>(width / 10);
}

// River 00e0 sets up the controls before any depth or price checks.
bool RiverChoiceAvailable(int landmark, RiverChoice choice)
{
    if (choice == RiverChoice::Ferry)
        return landmark != BigBlueRiver && landmark != SnakeRiver;
    if (choice == RiverChoice::Guide)
        return landmark == SnakeRiver;
    return true;
}

// River 013c. Ford has no minimum depth. A shallow ferry warning takes
// precedence over the cost warning.
RiverNotice CheckRiverChoice(RiverChoice choice, const RiverDimensions &river, std::int32_t cents, std::int16_t clothing)
{
    switch (choice) {
    case RiverChoice::Caulk:
        if (river.depthHalfFeet < 3)
            return RiverNotice::TooShallowToFloat;
        break;
    case RiverChoice::Ferry:
        if (river.depthHalfFeet < 5)
            return RiverNotice::FerryNotRunning;
        if (cents < 500)
            return RiverNotice::NeedFare;
        break;
    case RiverChoice::Guide:
        if (clothing < 3)
            return RiverNotice::NeedClothing;
        break;
    case RiverChoice::Help:
        return RiverNotice::Help;
    case RiverChoice::Ford:
        break;
    }
    return RiverNotice::Proceed;
}

// River 1168 selects 9 for its last case, unlike Model's 11 for Snake.
// Retain the caller's signed input when the Mac left the base unassigned.
int GetRiverDifficulty(int landmark, std::uint16_t accumulatedRain, std::int16_t fallbackBase)
{
    int base = fallbackBase;
    switch (landmark) {
    case KansasRiver:
        base = 300;
        break;
    case BigBlueRiver:
        base = 200;
        break;
    case GreenRiver:
        base = 500;
        break;
    case 9:
        base = 700;
        break;
    }
    return (base + accumulatedRain) / 100;
}

// River 0e86 and 0330. Call after the dialog accepts a crossing.
CrossingResult CrossRiver(RiverChoice choice, int landmark, const RiverDimensions &river, std::uint16_t accumulatedRain, std::int16_t fallbackBase, RandomDraw &draw)
{
    // The payment loop at 0e1e ends with the count of eight supply entries.
    if (choice == RiverChoice::Ferry || choice == RiverChoice::Guide)
        fallbackBase = 8;
    const int difficulty = GetRiverDifficulty(landmark, accumulatedRain, fallbackBase);
    const int depth = river.depthHalfFeet;
    const bool guided = choice == RiverChoice::Guide;
    if (guided)
        choice = depth < 5 ? RiverChoice::Ford : RiverChoice::Caulk;

    RiverOutcome outcome = RiverOutcome::Safe;
    if (choice == RiverChoice::Ford) {
        if (depth > 5)
            outcome = RiverOutcome::Swamped;
        else if (depth == 5)
            outcome = RiverOutcome::WetSupplies;
        else if (landmark == GreenRiver || landmark == SnakeRiver) {
            if (guided ? draw(1000) < 32 : draw(100) < 16)
                outcome = RiverOutcome::Tipped;
        } else if (landmark == BigBlueRiver && draw(100) < (guided ? 8 : 40)) {
            outcome = RiverOutcome::StuckInMud;
        }
    } else if (depth >= 5 && choice == RiverChoice::Caulk) {
        if (draw(100) < (guided ? difficulty : difficulty * 5))
            outcome = RiverOutcome::Tipped;
    } else if (depth >= 5 && choice == RiverChoice::Ferry) {
        if (difficulty > 5 && draw(100) < (difficulty > 10 ? 10 : 5))
            outcome = RiverOutcome::Tipped;
    }
    return { choice, outcome, difficulty };
}

} // namespace otmac
