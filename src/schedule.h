#pragma once

#include "model.h"

#include <QDateTime>
#include <QList>
#include <QStringList>
#include <functional>

namespace Tides {

// The pure rules of the rotation: which preset the season calls for, which
// part of the day it is, and which wallpaper comes next. No files, no
// timers, so every rule is tested on its own.

struct Interval {
    QDateTime start;
    QDateTime end;
    int slot = AllDay;
};

// The parts of a day from midnight to midnight, in order, each with the slot
// that is on: night, sunrise, day, sunset, evening (day again), night.
QList<Interval> dayIntervals(const Settings &s, const QDate &date);

struct SlotNow {
    int slot = AllDay;
    QDateTime until; // when the next part of the day begins
};
SlotNow slotAt(const Settings &s, const QDateTime &t);

// The preset Auto mode plays on a date: the shortest season that covers it
// (so a two-week holiday wins over a whole autumn), else the fallback.
QString seasonalPreset(const Config &c, const QDate &date);

struct Context {
    QString presetId;
    int timeSlot = AllDay;  // the part of the day it is
    int slot = AllDay;      // the list that plays: timeSlot's, or AllDay when that one is empty
    QString key;            // "<preset the list belongs to>/<slot>"
    QString listPresetId;   // presetId, or the one a time-of-day list is borrowed from
    QList<Item> items;
    bool shuffle = false;
    QDateTime until;        // when this could next change
};
Context resolve(const Config &c, const QString &mode, const QDateTime &now);

// The wallpaper after `last` in a list, keeping to ids `usable` accepts.
// In order it carries on from `last` (the first when it isn't there).
// Shuffled it deals from `bag`, a shuffled round of the list kept by the
// caller and refilled by `shuffleFn` when it runs out, never dealing `avoid`
// (what is on screen) twice in a row unless it is the only one.
QString nextId(const QList<Item> &items, const QString &last, bool shuffled, QStringList *bag,
               const QString &avoid, const std::function<bool(const QString &)> &usable,
               const std::function<void(QStringList &)> &shuffleFn);

// The wallpapers that will follow `current` in this list, as far as can be
// known now (the rest of the shuffled round, or the list order).
QStringList upcoming(const QList<Item> &items, const QString &current, bool shuffled, const QStringList &bag,
                     const std::function<bool(const QString &)> &usable, int count);

int minutesFor(const QList<Item> &items, const QString &id, int fallback);

} // namespace Tides
