#ifndef OTMAC_MODEL_H
#define OTMAC_MODEL_H

#include <array>
#include <cstdint>

// Model is the name of CODE 17. Its internal names are inferred.
// These types describe only the fields read or written by these routines.
namespace otmac {

struct GameDate {
    std::uint16_t year;
    std::uint8_t month;  // January is 1.
    std::uint8_t day;
};

struct TravelState {
    GameDate date;
    std::int8_t landmark;
    std::uint8_t weatherZone;
};

using MonthLengths = std::array<std::int8_t, 12>;
using Precipitation = std::array<std::array<std::int16_t, 12>, 6>;
using Temperatures = std::array<std::array<std::int8_t, 12>, 6>;
using RandomDraw = int(int limit);

void NextDay(GameDate& date, const MonthLengths& monthDays);
bool RollPrecipitation(TravelState& game, const Precipitation& thresholds, RandomDraw& draw);
int RollTemperature(TravelState& game, const Temperatures& temperatures, RandomDraw& draw);

// STR# 3012 lists the conditions in display order.
enum Weather : std::uint8_t {
    Sunny, PartlyCloudy, Cloudy, Rainy, VeryRainy, Snowy, VerySnowy,
    SevereStorm, Blizzard, Hailstorm, DustStorm
};

struct WeatherState {
    std::uint8_t condition;  // The high bit marks weather set by an event.
    std::uint8_t temperature;
    std::uint16_t accumulatedRain, accumulatedSnow;
    std::uint16_t rainToday, snowToday;
};

void UpdateWeather(TravelState& game, WeatherState& weather, const Temperatures& temperatures,
                   const Precipitation& thresholds, RandomDraw& draw);

// Zero-based indices into STR# 1501. No direct call using TrainSnowbound
// was found in Model, but the resource distinguishes it from WagonSnowbound.
enum class TrailEvent : std::uint8_t {
    HeavyFog, Hailstorm, LostTrail, WrongTrail, RoughTrail, ImpassableTrail,
    TrainSnowbound, Blizzard, SevereStorm, NoGrass, NoWater, BadWater,
    WagonSnowbound, DustStorm
};

struct DatedEvent {
    GameDate date;
    TrailEvent event;
    std::uint8_t detail;
};

// A host sender must encode the year in big-endian order for the Mac.
// The last argument is a switch in Main, with its purpose still uncertain.
using SendMessage = void(int kind, int recipient, int route, const DatedEvent& message,
                         int length, bool flag);

// Supply an initialized record to model the previous contents of the Mac
// stack slot without ever reading uninitialized memory on the host.
void BroadcastTrailEvent(const GameDate& date, TrailEvent event,
                         DatedEvent& message, SendMessage& send);

}  // namespace otmac

#endif
