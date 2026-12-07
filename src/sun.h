#pragma once

#include <QDate>
#include <QDateTime>

namespace Tides {

// Sunrise and sunset for a day at a place, worked out locally (the NOAA
// almanac method, good to a minute or two) so the rotation never needs the
// network to know when sunset is.
struct SunTimes {
    QDateTime sunrise;  // local time; invalid when the sun doesn't rise or set
    QDateTime sunset;
    bool polarDay = false;    // the sun never sets
    bool polarNight = false;  // the sun never rises
};

SunTimes sunTimes(const QDate &date, double latitude, double longitude);

} // namespace Tides
