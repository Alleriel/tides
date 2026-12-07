#pragma once

#include <QDate>
#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

// Tides' data: what the user curates (Config, owned by the app) and what the
// rotation remembers (State, owned by the daemon). Both are plain JSON on
// disk so either side can be read without the other running.

namespace Tides {

// The four parts of a day a preset can have its own wallpapers for. AllDay
// is the preset's main list; the others take over at those times when they
// have anything in them.
enum Slot { AllDay = 0, Sunrise = 1, Sunset = 2, Night = 3, SlotCount = 4 };

QString slotKey(int slot);          // "allday", "sunrise", "sunset", "night"
int slotFromKey(const QString &key); // -1 when unknown

struct Item {
    QString id;      // "<theme>/<file name>", as the Library names it
    int minutes = 20;
    bool operator==(const Item &o) const { return id == o.id && minutes == o.minutes; }
};

struct Preset {
    QString id;
    QString name;
    QString icon;           // a single emoji
    bool shuffle = false;
    int defaultMinutes = 20;
    QList<Item> lists[SlotCount];
    // Auto mode plays this preset between these two dates. Each is "MM-DD",
    // or "thanksgiving" (the fourth Thursday of November) optionally with a
    // day offset, as in "thanksgiving+1".
    bool seasonal = false;
    QString seasonStart;
    QString seasonEnd;

    QJsonObject toJson() const;
    static Preset fromJson(const QJsonObject &o);
};

struct Settings {
    QString placeName;
    double latitude = 52.52;   // overwritten on first run from the weather location
    double longitude = 13.40;
    bool locationSet = false;
    int holdMinutes = 60;            // how long a wallpaper picked by hand stays
    bool holdStills = false;         // a still picture by hand also only stays holdMinutes
    bool pauseWhileGaming = true;
    int sunriseBefore = 30;          // minutes before sunrise the sunrise list starts
    int sunriseAfter = 60;
    int sunsetBefore = 60;
    int sunsetAfter = 30;
    QString nightStart = "22:00";    // night never starts before sunset + sunsetAfter
    QString fallbackPreset = "every-day"; // Auto mode, when no season matches
    // A preset with nothing for sunrise, sunset or night borrows that list
    // from this one; empty keeps playing its own day list.
    QString borrowTimesFrom;

    QJsonObject toJson() const;
    static Settings fromJson(const QJsonObject &o);
};

struct Config {
    int version = 1;
    QList<Preset> presets;
    Settings settings;

    const Preset *preset(const QString &id) const;
    Preset *preset(const QString &id);

    QJsonObject toJson() const;
    static Config fromJson(const QJsonObject &o);
    // The presets Tides starts with, filled from the wallpapers that exist.
    static Config defaults(const QStringList &libraryIds);
};

// The rotation's memory. Only the daemon writes it.
struct State {
    QString mode = "auto";      // "auto" or a preset id
    bool paused = false;
    // A hand-picked wallpaper stays until holdUntil. holdReason is "picked"
    // (chosen in the picker), "kept" (Keep this one) or "still" (a still
    // picture: no end unless holdStills).
    QDateTime holdUntil;
    QString holdPath;
    QString holdReason;
    QString currentId;
    QDateTime currentStarted;
    QDateTime currentEnds;
    QString contextKey;         // "<preset>/<slot>" the current wallpaper came from
    QString lastSetPath;        // what Tides itself last put on screen
    QJsonObject lastPlayed;     // contextKey -> id, to carry on where a list left off
    QJsonObject bags;           // contextKey -> [ids] still to come in a shuffled round
    QStringList history;        // most recent last, for Previous

    bool holding(const QDateTime &now) const { return !holdReason.isEmpty() && (!holdUntil.isValid() || now < holdUntil); }

    QJsonObject toJson() const;
    static State fromJson(const QJsonObject &o);
};

// Resolves a season date token for a given year; invalid when the token is.
QDate seasonDate(const QString &token, int year);
// Thanksgiving in the US: the fourth Thursday of November.
QDate thanksgiving(int year);
// Whether date falls in [start, end], wrapping over New Year when end < start.
bool inSeason(const QString &start, const QString &end, const QDate &date);
// How many days a season covers (1 for a single day), for picking the most
// specific of two overlapping seasons; 0 when the tokens are invalid.
int seasonLength(const QString &start, const QString &end, int year);

// A name for a file: "12-animated-napali-sunset.mp4" -> "Napali Sunset".
QString prettyName(const QString &fileName);
// The number the picker shows for it: "01b-..." -> "1b", "" when none.
QString fileNumber(const QString &fileName);
bool isVideoFile(const QString &path);

bool readJson(const QString &path, QJsonObject *out);
bool writeJson(const QString &path, const QJsonObject &o);

} // namespace Tides
