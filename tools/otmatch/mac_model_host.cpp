// Host adapter for check_mac_model.py. The three tables come from the CD.
#include "../../src/otmac/model.h"
#include <iostream>
#include <limits>
#include <vector>

using namespace otmac;

static int drawResult;
static int drawCount;
static int drawLimit;

static int Draw(int limit)
{
    ++drawCount;
    drawLimit = limit;
    return drawResult;
}

static void CaptureEvent(int kind, int recipient, int route, const DatedEvent& message,
                         int length, bool flag)
{
    const GameDate& date = message.date;
    std::cout << kind << ' ' << recipient << ' ' << route << ' '
              << date.year << ' ' << int(date.month) << ' ' << int(date.day) << ' '
              << int(message.event) << ' ' << int(message.detail) << ' '
              << length << ' ' << flag << '\n';
}

template<class T>
static bool ReadValue(T& value)
{
    int input;
    if (!(std::cin >> input) || input < std::numeric_limits<T>::min() ||
        input > std::numeric_limits<T>::max())
        return false;
    value = static_cast<T>(input);
    return true;
}

template<class Row>
static bool ReadRow(Row& row)
{
    for (auto& cell : row)
        if (!ReadValue(cell))
            return false;
    return true;
}

static std::vector<int> samples;
static std::vector<int> bounds;

static int DrawSequence(int limit)
{
    bounds.push_back(limit);
    return samples.at(bounds.size() - 1);
}

static bool CheckDailyUpdate(const MonthLengths& monthDays, const Temperatures& temperatures,
                             const Precipitation& thresholds)
{
    TravelState game = {};
    game.date = {1848, 1, 1};
    WeatherState weather = {};
    int count;
    if (!ReadValue(game.landmark) || !ReadValue(game.date.month) ||
        !ReadValue(game.weatherZone) || !ReadValue(weather.condition) ||
        !ReadValue(weather.temperature) || !ReadValue(weather.accumulatedRain) ||
        !ReadValue(weather.accumulatedSnow) || !ReadValue(weather.rainToday) ||
        !ReadValue(weather.snowToday) || !(std::cin >> count) || count < 0 || count > 5)
        return false;
    samples.resize(static_cast<std::size_t>(count));
    if (!ReadRow(samples))
        return false;
    bounds.clear();
    NextDay(game.date, monthDays);
    UpdateWeather(game, weather, temperatures, thresholds, DrawSequence);
    std::cout << game.date.year << ' ' << int(game.date.month) << ' ' << int(game.date.day)
              << ' ' << int(game.weatherZone) << ' ' << int(weather.condition)
              << ' ' << int(weather.temperature) << ' ' << weather.accumulatedRain
              << ' ' << weather.accumulatedSnow << ' ' << weather.rainToday
              << ' ' << weather.snowToday;
    for (int limit : bounds)
        std::cout << ' ' << limit;
    std::cout << '\n';
    return true;
}

template<class Table, class Roll>
static void CheckWeather(const Table& table, int limit, Roll roll)
{
    TravelState game = {};
    for (game.landmark = -1; game.landmark <= 16; ++game.landmark) {
        for (game.date.month = 1; game.date.month <= 12; ++game.date.month) {
            for (drawResult = 0; drawResult < limit; ++drawResult) {
                drawCount = 0;
                game.weatherZone = 255;
                int result = roll(game, table, Draw);
                std::cout << drawCount << ' ' << drawLimit << ' '
                          << int(game.weatherZone) << ' ' << result << '\n';
            }
        }
    }
}

int main()
{
    Temperatures temperatures;
    Precipitation thresholds;
    MonthLengths monthDays;
    for (auto& row : temperatures)
        if (!ReadRow(row))
            return 1;
    for (auto& row : thresholds)
        if (!ReadRow(row))
            return 1;
    if (!ReadRow(monthDays))
        return 1;

    int updates;
    if (!(std::cin >> updates) || updates < 0)
        return 1;
    for (int i = 0; i < updates; ++i)
        if (!CheckDailyUpdate(monthDays, temperatures, thresholds))
            return 1;

    const std::uint16_t years[] = {0, 1847, 1848, 1849, 1850, 1900, 65535};
    for (auto year : years) {
        for (std::uint8_t month = 1; month <= 12; ++month) {
            for (std::uint8_t day = 1; day <= 31; ++day) {
                GameDate date = {year, month, day};
                NextDay(date, monthDays);
                std::cout << date.year << ' ' << int(date.month) << ' ' << int(date.day) << '\n';
            }
        }
    }

    CheckWeather(temperatures, 41, RollTemperature);
    CheckWeather(thresholds, 1000, RollPrecipitation);

    const GameDate dates[] = {{1848, 2, 29}, {1849, 12, 31}, {1850, 1, 1}};
    const std::uint8_t fills[] = {0, 0x5a, 0xff};
    DatedEvent message = {};
    for (const GameDate& date : dates) {
        for (int id = 0; id < 14; ++id) {
            for (std::uint8_t fill : fills) {
                message.detail = fill;
                BroadcastTrailEvent(date, static_cast<TrailEvent>(id), message, CaptureEvent);
            }
        }
    }
}
