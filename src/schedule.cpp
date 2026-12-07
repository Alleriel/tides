#include "schedule.h"

#include "sun.h"

#include <algorithm>

namespace Tides {

namespace {

struct Mark {
    QDateTime at;
    int slot;
};

// Where each part of the day begins on `date`; the night that is still on
// at midnight comes from the evening before.
QList<Mark> marks(const Settings &s, const QDate &date) {
    const SunTimes sun = sunTimes(date, s.latitude, s.longitude);
    const QDateTime midnight(date, QTime(0, 0));
    if (sun.polarDay)
        return {{midnight, AllDay}};
    if (sun.polarNight)
        return {{midnight, Night}};

    QDateTime riseStart = sun.sunrise.addSecs(-60 * s.sunriseBefore);
    QDateTime riseEnd = sun.sunrise.addSecs(60 * s.sunriseAfter);
    QDateTime setStart = sun.sunset.addSecs(-60 * s.sunsetBefore);
    QDateTime setEnd = sun.sunset.addSecs(60 * s.sunsetAfter);
    // On the shortest days near the poles sunrise and sunset can overlap;
    // they then meet halfway and the day in between is skipped.
    if (riseEnd > setStart) {
        const QDateTime mid = sun.sunrise.addSecs(sun.sunrise.secsTo(sun.sunset) / 2);
        riseEnd = mid;
        setStart = mid;
    }
    QTime nightClock = QTime::fromString(s.nightStart, "HH:mm");
    if (!nightClock.isValid())
        nightClock = QTime(22, 0);
    // A night start in the small hours ("00:30") belongs to the night after.
    QDateTime nightStart(nightClock.hour() < 12 ? date.addDays(1) : date, nightClock);
    if (nightStart < setEnd)
        nightStart = setEnd;

    return {{riseStart, Sunrise}, {riseEnd, AllDay}, {setStart, Sunset}, {setEnd, AllDay}, {nightStart, Night}};
}

// Marks over three days around `t`, in time order, so the part of the day
// on at any moment and the one after it are both in the list.
QList<Mark> marksAround(const Settings &s, const QDate &date) {
    QList<Mark> all;
    for (int d = -1; d <= 1; ++d)
        all += marks(s, date.addDays(d));
    std::stable_sort(all.begin(), all.end(), [](const Mark &a, const Mark &b) { return a.at < b.at; });
    // Polar marks sit at midnight and say nothing about the hours before;
    // drop marks that repeat the slot before them so boundaries are real.
    QList<Mark> out;
    for (const Mark &m : all)
        if (out.isEmpty() || out.last().slot != m.slot)
            out.append(m);
    return out;
}

} // namespace

SlotNow slotAt(const Settings &s, const QDateTime &t) {
    const QList<Mark> all = marksAround(s, t.date());
    SlotNow now;
    now.slot = Night;
    for (int i = 0; i < all.size(); ++i) {
        if (all[i].at <= t) {
            now.slot = all[i].slot;
            now.until = i + 1 < all.size() ? all[i + 1].at : QDateTime();
        }
    }
    if (!now.until.isValid() || now.until <= t)
        now.until = QDateTime(t.date().addDays(1), QTime(0, 0));
    return now;
}

QList<Interval> dayIntervals(const Settings &s, const QDate &date) {
    const QDateTime begin(date, QTime(0, 0));
    const QDateTime end(date.addDays(1), QTime(0, 0));
    QList<Interval> out;
    QDateTime t = begin;
    while (t < end) {
        const SlotNow now = slotAt(s, t);
        const QDateTime until = std::min(now.until, end);
        if (!out.isEmpty() && out.last().slot == now.slot)
            out.last().end = until;
        else
            out.append({t, until, now.slot});
        if (until <= t)
            break;
        t = until;
    }
    return out;
}

QString seasonalPreset(const Config &c, const QDate &date) {
    const Preset *best = nullptr;
    int bestLength = 0;
    for (const Preset &p : c.presets) {
        if (!p.seasonal || !inSeason(p.seasonStart, p.seasonEnd, date))
            continue;
        // A season with no wallpapers yet doesn't take over the screen.
        if (std::all_of(std::begin(p.lists), std::end(p.lists), [](const QList<Item> &l) { return l.isEmpty(); }))
            continue;
        // The length of the occurrence that covers this date (one that
        // began last year, for a season over New Year).
        int length = 0;
        for (int startYear : {date.year() - 1, date.year()}) {
            const QDate s = seasonDate(p.seasonStart, startYear);
            QDate e = seasonDate(p.seasonEnd, startYear);
            if (e < s)
                e = seasonDate(p.seasonEnd, startYear + 1);
            if (date >= s && date <= e)
                length = int(s.daysTo(e)) + 1;
        }
        if (!best || length < bestLength) {
            best = &p;
            bestLength = length;
        }
    }
    if (best)
        return best->id;
    if (c.preset(c.settings.fallbackPreset))
        return c.settings.fallbackPreset;
    return c.presets.isEmpty() ? QString() : c.presets.first().id;
}

Context resolve(const Config &c, const QString &mode, const QDateTime &now) {
    Context ctx;
    const bool automatic = mode.isEmpty() || mode == "auto" || !c.preset(mode);
    ctx.presetId = automatic ? seasonalPreset(c, now.date()) : mode;
    const SlotNow slot = slotAt(c.settings, now);
    ctx.timeSlot = slot.slot;
    ctx.until = slot.until;
    if (automatic) {
        // A season can change at midnight.
        const QDateTime midnight(now.date().addDays(1), QTime(0, 0));
        ctx.until = std::min(ctx.until, midnight);
    }
    const Preset *p = c.preset(ctx.presetId);
    if (!p)
        return ctx;
    // The part of the day's own list, else one borrowed from the preset the
    // settings name, else the day list.
    const Preset *from = p;
    ctx.slot = slot.slot;
    if (p->lists[slot.slot].isEmpty()) {
        const Preset *lender = c.preset(c.settings.borrowTimesFrom);
        if (slot.slot != AllDay && lender && !lender->lists[slot.slot].isEmpty())
            from = lender;
        else
            ctx.slot = AllDay;
    }
    ctx.listPresetId = from->id;
    ctx.shuffle = from->shuffle;
    ctx.items = from->lists[ctx.slot];
    ctx.key = from->id + "/" + slotKey(ctx.slot);
    return ctx;
}

QString nextId(const QList<Item> &items, const QString &last, bool shuffled, QStringList *bag,
               const QString &avoid, const std::function<bool(const QString &)> &usable,
               const std::function<void(QStringList &)> &shuffleFn) {
    QStringList ids;
    for (const Item &i : items)
        if (usable(i.id) && !ids.contains(i.id))
            ids << i.id;
    if (ids.isEmpty())
        return {};
    if (!shuffled) {
        // Carry on from the last one; a list that repeats an id carries on
        // from its first appearance.
        int at = -1;
        for (int i = 0; i < items.size(); ++i)
            if (items[i].id == last) {
                at = i;
                break;
            }
        for (int step = 1; step <= items.size(); ++step) {
            const QString &id = items[(at + step) % items.size()].id;
            if (usable(id) && (id != avoid || ids.size() == 1))
                return id;
        }
        return ids.first();
    }
    // Shuffled: deal the round; anything no longer in the list is dropped.
    if (bag) {
        bag->erase(std::remove_if(bag->begin(), bag->end(), [&](const QString &id) { return !ids.contains(id); }),
                   bag->end());
        if (bag->isEmpty() || (bag->size() == 1 && bag->first() == avoid && ids.size() > 1)) {
            QStringList round = ids;
            shuffleFn(round);
            // Never the same twice in a row across rounds.
            if (round.size() > 1 && round.first() == avoid)
                round.move(0, int(round.size()) - 1);
            *bag += round;
        }
        if (bag->first() == avoid && bag->size() > 1)
            bag->move(0, int(bag->size()) - 1);
        return bag->takeFirst();
    }
    return ids.first();
}

QStringList upcoming(const QList<Item> &items, const QString &current, bool shuffled, const QStringList &bag,
                     const std::function<bool(const QString &)> &usable, int count) {
    QStringList out;
    if (shuffled) {
        for (const QString &id : bag)
            if (out.size() < count && usable(id) && id != current)
                out << id;
        return out;
    }
    QString last = current;
    for (int i = 0; i < count; ++i) {
        const QString id = nextId(items, last, false, nullptr, last, usable, nullptr);
        if (id.isEmpty() || id == current || out.contains(id))
            break;
        out << id;
        last = id;
    }
    return out;
}

int minutesFor(const QList<Item> &items, const QString &id, int fallback) {
    for (const Item &i : items)
        if (i.id == id)
            return i.minutes;
    return fallback;
}

} // namespace Tides
