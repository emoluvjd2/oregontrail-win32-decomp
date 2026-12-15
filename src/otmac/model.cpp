#include "model.h"

namespace otmac {

// CODE 17:24ae. The Mac keeps February's table entry at 28 and tests
// the year only when the new day exceeds that month's limit.
void NextDay(GameDate& date, const MonthLengths& monthDays)
{
    if (++date.day <= monthDays.at(date.month - 1))
        return;
    if (date.day == 29 && date.year % 4 == 0)
        return;

    date.day = 1;
    if (++date.month > 12) {
        date.month = 1;
        ++date.year;
    }
}

// Both Mac weather helpers recalculate the zone, even on consecutive calls.
static std::uint8_t WeatherZone(std::int8_t landmark)
{
    return static_cast<std::uint8_t>((landmark + 1) / 3);
}

// CODE 17:25b0 to 2796 is part of the daily update at 2534.
// Daily rain and snow persist until replaced or a fresh dry roll clears both.
void UpdateWeather(TravelState& game, WeatherState& weather, const Temperatures& temperatures,
                   const Precipitation& thresholds, RandomDraw& draw)
{
    const int pending = 0x80;
    if (weather.condition & pending) {
        weather.condition &= 0x7f;
        switch (weather.condition) {
        case SevereStorm:
            weather.rainToday = 100;
            break;
        case Blizzard:
            weather.snowToday = 800;
            break;
        case Hailstorm:
            weather.rainToday = 50;
            break;
        }
    } else if (weather.condition >= SevereStorm || draw(2)) {
        weather.condition = static_cast<std::uint8_t>(draw(3));
        weather.temperature = static_cast<std::uint8_t>(RollTemperature(game, temperatures, draw));
        if (RollPrecipitation(game, thresholds, draw)) {
            const bool snow = weather.temperature <= 1;
            const bool heavy = draw(10) < 3;
            if (snow) {
                weather.condition = heavy ? VerySnowy : Snowy;
                weather.snowToday = heavy ? 640 : 160;
            } else {
                weather.condition = heavy ? VeryRainy : Rainy;
                weather.rainToday = heavy ? 80 : 20;
            }
        } else {
            weather.rainToday = 0;
            weather.snowToday = 0;
        }
    }

    weather.accumulatedRain = static_cast<std::uint16_t>(
        weather.accumulatedRain * 9L / 10 + weather.rainToday);
    weather.accumulatedSnow = static_cast<std::uint16_t>(
        weather.accumulatedSnow * 97L / 100 + weather.snowToday);

    if (weather.accumulatedSnow && (weather.temperature >= 3 || weather.condition == VeryRainy)) {
        weather.accumulatedRain += 50;
        if (weather.accumulatedSnow < 500)
            weather.accumulatedSnow = 0;
    }
}

// CODE 17:2d5c. Each table entry is a threshold out of one thousand.
bool RollPrecipitation(TravelState& game, const Precipitation& thresholds, RandomDraw& draw)
{
    game.weatherZone = WeatherZone(game.landmark);
    const int roll = draw(1000);
    return roll < thresholds.at(game.weatherZone).at(game.date.month - 1);
}

// CODE 17:2f20. The original reads the current game and climate table
// through A5. The caller stores the result as the day's temperature.
int RollTemperature(TravelState& game, const Temperatures& temperatures, RandomDraw& draw)
{
    game.weatherZone = WeatherZone(game.landmark);
    const int baseline = temperatures.at(game.weatherZone).at(game.date.month - 1);
    return (baseline + draw(41)) / 20;
}

// CODE 17:2f8a. A simple event carries just the date and its message index.
void BroadcastTrailEvent(const GameDate& date, TrailEvent event,
                         DatedEvent& message, SendMessage& send)
{
    const int eventMessage = 0;
    const int broadcast = 255;

    // The Mac sends six bytes but writes only the first five here.
    // Leave detail intact. The neighboring helper at 2fce sets it.
    message.date = date;
    message.event = event;
    static_assert(sizeof(message) == 6, "Expected a six-byte Mac event");
    send(eventMessage, broadcast, 0, message, sizeof(message), true);
}

}  // namespace otmac
