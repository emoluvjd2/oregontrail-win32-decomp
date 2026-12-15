// Host adapter for check_mac_river.py. Each row supplies one crossing.
#include "../../src/otmac/river.h"
#include <iostream>
#include <stdexcept>

using namespace otmac;

static int sample;
static int bound;

static int Draw(int limit)
{
    if (bound || sample < 0 || sample >= limit)
        throw std::logic_error("Unexpected crossing draw");
    bound = limit;
    return sample;
}

int main()
{
    int landmark, item;
    std::int32_t cents;
    std::int16_t clothing, base;
    std::uint16_t rain;
    while (std::cin >> landmark >> rain >> item >> cents >> clothing >> base >> sample) {
        RiverDimensions river = {101, 102};
        UpdateRiver(landmark, rain, river);
        std::cout << int(river.depthHalfFeet) << ' ' << int(river.widthTensOfFeet) << ' '
                  << GetRiverDifficulty(landmark, rain, base);
        if (item) {
            RiverChoice choice = static_cast<RiverChoice>(item);
            RiverNotice notice = CheckRiverChoice(choice, river, cents, clothing);
            std::cout << ' ' << RiverChoiceAvailable(landmark, RiverChoice::Ferry)
                      << ' ' << RiverChoiceAvailable(landmark, RiverChoice::Guide)
                      << ' ' << int(notice);
            if (notice == RiverNotice::Proceed) {
                bound = 0;
                CrossingResult crossing = CrossRiver(choice, landmark, river, rain, base, Draw);
                std::cout << ' ' << int(crossing.method) << ' ' << int(crossing.outcome)
                          << ' ' << crossing.difficulty << ' ' << bound;
            }
        }
        std::cout << '\n';
    }
    return std::cin.eof() ? 0 : 1;
}
