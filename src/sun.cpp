#include "sun.h"

#include <QTimeZone>
#include <cmath>

namespace Tides {

namespace {

constexpr double kPi = 3.14159265358979323846;
double rad(double d) { return d * kPi / 180.0; }
double deg(double r) { return r * 180.0 / kPi; }
double wrap(double v, double range) {
    v = std::fmod(v, range);
    return v < 0 ? v + range : v;
}

// Hours after midnight UTC of the event on this day, or NaN when the sun
// stays up (cosH < -1) or down (cosH > 1); *cosHOut says which.
double eventUtc(const QDate &date, double lat, double lon, bool rising, double *cosHOut) {
    const int n = date.dayOfYear();
    const double lngHour = lon / 15.0;
    const double t = n + ((rising ? 6.0 : 18.0) - lngHour) / 24.0;
    const double m = 0.9856 * t - 3.289;
    const double l = wrap(m + 1.916 * std::sin(rad(m)) + 0.020 * std::sin(rad(2 * m)) + 282.634, 360.0);
    double ra = wrap(deg(std::atan(0.91764 * std::tan(rad(l)))), 360.0);
    ra += std::floor(l / 90.0) * 90.0 - std::floor(ra / 90.0) * 90.0;
    ra /= 15.0;
    const double sinDec = 0.39782 * std::sin(rad(l));
    const double cosDec = std::cos(std::asin(sinDec));
    const double zenith = 90.833; // the sun's upper edge, with refraction
    const double cosH = (std::cos(rad(zenith)) - sinDec * std::sin(rad(lat))) / (cosDec * std::cos(rad(lat)));
    *cosHOut = cosH;
    if (cosH > 1.0 || cosH < -1.0)
        return std::nan("");
    double h = rising ? 360.0 - deg(std::acos(cosH)) : deg(std::acos(cosH));
    h /= 15.0;
    const double localMean = h + ra - 0.06571 * t - 6.622;
    return wrap(localMean - lngHour, 24.0);
}

QDateTime toLocal(const QDate &date, double utcHours) {
    QDateTime utc(date, QTime(0, 0), QTimeZone::UTC);
    QDateTime local = utc.addSecs(qint64(std::llround(utcHours * 3600.0))).toLocalTime();
    // The UTC hour wraps at 24, so far from Greenwich the event can land on
    // the neighbouring local day; pull it back onto the day asked for.
    if (local.date() < date)
        local = local.addDays(1);
    else if (local.date() > date)
        local = local.addDays(-1);
    return local;
}

} // namespace

SunTimes sunTimes(const QDate &date, double latitude, double longitude) {
    SunTimes s;
    double cosH = 0;
    const double rise = eventUtc(date, latitude, longitude, true, &cosH);
    if (std::isnan(rise)) {
        s.polarDay = cosH < -1.0;
        s.polarNight = cosH > 1.0;
        return s;
    }
    const double set = eventUtc(date, latitude, longitude, false, &cosH);
    if (std::isnan(set)) {
        s.polarDay = cosH < -1.0;
        s.polarNight = cosH > 1.0;
        return s;
    }
    s.sunrise = toLocal(date, rise);
    s.sunset = toLocal(date, set);
    return s;
}

} // namespace Tides
