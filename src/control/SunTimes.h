#pragma once

namespace lwe {

// Sunrise and sunset (NOAA Solar Calculator algorithm), computed locally from a latitude / longitude
// typed by hand: no network request. ~1 minute precision at mid latitudes.
struct SunTimes {
    enum class Kind { Normal, PolarDay, PolarNight };
    Kind kind = Kind::Normal;
    double sunriseMinutes = 0.0;  // minutes since midnight, local time (may leave [0, 1440[ near time zone edges)
    double sunsetMinutes = 0.0;
};

// `latitude` in degrees (north positive), `longitude` in degrees (east positive), `utcOffsetHours` offset of the
// local time on that date (daylight saving included, e.g. +2 in Paris in June).
SunTimes ComputeSunTimes(int year, int month, int day, double latitude, double longitude, double utcOffsetHours);

}  // namespace lwe
