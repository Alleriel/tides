#include "model.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>

namespace Tides {

namespace {

const char *const kSlotKeys[SlotCount] = {"allday", "sunrise", "sunset", "night"};

QJsonArray itemsToJson(const QList<Item> &items) {
    QJsonArray a;
    for (const Item &i : items)
        a.append(QJsonObject{{"id", i.id}, {"minutes", i.minutes}});
    return a;
}

QList<Item> itemsFromJson(const QJsonValue &v, int fallbackMinutes) {
    QList<Item> items;
    for (const QJsonValue &e : v.toArray()) {
        Item i;
        if (e.isString()) {
            i.id = e.toString();
            i.minutes = fallbackMinutes;
        } else {
            const QJsonObject o = e.toObject();
            i.id = o.value("id").toString();
            i.minutes = o.value("minutes").toInt(fallbackMinutes);
        }
        i.minutes = qBound(1, i.minutes, 24 * 60);
        if (!i.id.isEmpty())
            items.append(i);
    }
    return items;
}

QString dateToJson(const QDateTime &t) { return t.isValid() ? t.toString(Qt::ISODate) : QString(); }
QDateTime dateFromJson(const QJsonValue &v) {
    QDateTime t = QDateTime::fromString(v.toString(), Qt::ISODate);
    return t.isValid() ? t.toLocalTime() : QDateTime();
}

QStringList stringsFromJson(const QJsonValue &v) {
    QStringList out;
    for (const QJsonValue &e : v.toArray())
        if (e.isString())
            out << e.toString();
    return out;
}

} // namespace

QString slotKey(int slot) { return slot >= 0 && slot < SlotCount ? kSlotKeys[slot] : QString(); }

int slotFromKey(const QString &key) {
    for (int i = 0; i < SlotCount; ++i)
        if (key == kSlotKeys[i])
            return i;
    return -1;
}

QJsonObject Preset::toJson() const {
    QJsonObject o{{"id", id}, {"name", name}, {"icon", icon}, {"shuffle", shuffle},
                  {"defaultMinutes", defaultMinutes}, {"seasonal", seasonal},
                  {"seasonStart", seasonStart}, {"seasonEnd", seasonEnd}};
    QJsonObject lo;
    for (int s = 0; s < SlotCount; ++s)
        lo.insert(slotKey(s), itemsToJson(lists[s]));
    o.insert("lists", lo);
    return o;
}

Preset Preset::fromJson(const QJsonObject &o) {
    Preset p;
    p.id = o.value("id").toString();
    p.name = o.value("name").toString(p.id);
    p.icon = o.value("icon").toString();
    p.shuffle = o.value("shuffle").toBool(false);
    p.defaultMinutes = qBound(1, o.value("defaultMinutes").toInt(20), 24 * 60);
    p.seasonal = o.value("seasonal").toBool(false);
    p.seasonStart = o.value("seasonStart").toString();
    p.seasonEnd = o.value("seasonEnd").toString();
    const QJsonObject lo = o.value("lists").toObject();
    for (int s = 0; s < SlotCount; ++s)
        p.lists[s] = itemsFromJson(lo.value(slotKey(s)), p.defaultMinutes);
    return p;
}

QJsonObject Settings::toJson() const {
    return {{"placeName", placeName}, {"latitude", latitude}, {"longitude", longitude},
            {"locationSet", locationSet}, {"holdMinutes", holdMinutes}, {"holdStills", holdStills},
            {"pauseWhileGaming", pauseWhileGaming}, {"sunriseBefore", sunriseBefore},
            {"sunriseAfter", sunriseAfter}, {"sunsetBefore", sunsetBefore}, {"sunsetAfter", sunsetAfter},
            {"nightStart", nightStart}, {"fallbackPreset", fallbackPreset}, {"borrowTimesFrom", borrowTimesFrom}};
}

Settings Settings::fromJson(const QJsonObject &o) {
    Settings s;
    s.placeName = o.value("placeName").toString();
    s.latitude = qBound(-90.0, o.value("latitude").toDouble(s.latitude), 90.0);
    s.longitude = qBound(-180.0, o.value("longitude").toDouble(s.longitude), 180.0);
    s.locationSet = o.value("locationSet").toBool(false);
    s.holdMinutes = qBound(1, o.value("holdMinutes").toInt(s.holdMinutes), 24 * 60);
    s.holdStills = o.value("holdStills").toBool(s.holdStills);
    s.pauseWhileGaming = o.value("pauseWhileGaming").toBool(s.pauseWhileGaming);
    s.sunriseBefore = qBound(0, o.value("sunriseBefore").toInt(s.sunriseBefore), 240);
    s.sunriseAfter = qBound(0, o.value("sunriseAfter").toInt(s.sunriseAfter), 240);
    s.sunsetBefore = qBound(0, o.value("sunsetBefore").toInt(s.sunsetBefore), 240);
    s.sunsetAfter = qBound(0, o.value("sunsetAfter").toInt(s.sunsetAfter), 240);
    const QString night = o.value("nightStart").toString(s.nightStart);
    if (QTime::fromString(night, "HH:mm").isValid())
        s.nightStart = night;
    s.fallbackPreset = o.value("fallbackPreset").toString(s.fallbackPreset);
    s.borrowTimesFrom = o.value("borrowTimesFrom").toString();
    return s;
}

const Preset *Config::preset(const QString &id) const {
    for (const Preset &p : presets)
        if (p.id == id)
            return &p;
    return nullptr;
}

Preset *Config::preset(const QString &id) {
    for (Preset &p : presets)
        if (p.id == id)
            return &p;
    return nullptr;
}

QJsonObject Config::toJson() const {
    QJsonArray a;
    for (const Preset &p : presets)
        a.append(p.toJson());
    return {{"version", version}, {"presets", a}, {"settings", settings.toJson()}};
}

Config Config::fromJson(const QJsonObject &o) {
    Config c;
    c.version = o.value("version").toInt(1);
    for (const QJsonValue &v : o.value("presets").toArray()) {
        Preset p = Preset::fromJson(v.toObject());
        if (!p.id.isEmpty() && !c.preset(p.id))
            c.presets.append(p);
    }
    c.settings = Settings::fromJson(o.value("settings").toObject());
    return c;
}

Config Config::defaults(const QStringList &libraryIds) {
    // A first run knows nothing about the wallpapers, so one preset plays
    // every moving wallpaper there is, and the seasons wait, empty, for the
    // wallpapers to go in them (an empty season is passed over).
    Config c;
    Preset everyDay;
    everyDay.id = "every-day";
    everyDay.name = "Every day";
    everyDay.icon = "🌊";
    everyDay.shuffle = true;
    for (const QString &id : libraryIds)
        if (isVideoFile(id))
            everyDay.lists[AllDay].append({id, 20});
    c.presets.append(everyDay);
    c.settings.fallbackPreset = everyDay.id;

    auto season = [&c](const char *id, const char *name, const char *icon, const char *start, const char *end) {
        Preset p;
        p.id = id;
        p.name = name;
        p.icon = icon;
        p.seasonal = true;
        p.seasonStart = start;
        p.seasonEnd = end;
        c.presets.append(p);
    };
    season("fall", "Fall", "🍂", "09-22", "10-31");
    season("thanksgiving", "Thanksgiving", "🥧", "11-01", "thanksgiving");
    season("christmas", "Christmas", "🎄", "thanksgiving+1", "01-06");
    return c;
}

QJsonObject State::toJson() const {
    return {{"mode", mode}, {"paused", paused}, {"holdUntil", dateToJson(holdUntil)},
            {"holdPath", holdPath}, {"holdReason", holdReason}, {"currentId", currentId},
            {"currentStarted", dateToJson(currentStarted)}, {"currentEnds", dateToJson(currentEnds)},
            {"contextKey", contextKey}, {"lastSetPath", lastSetPath}, {"lastPlayed", lastPlayed},
            {"bags", bags}, {"history", QJsonArray::fromStringList(history)}};
}

State State::fromJson(const QJsonObject &o) {
    State s;
    s.mode = o.value("mode").toString("auto");
    if (s.mode.isEmpty())
        s.mode = "auto";
    s.paused = o.value("paused").toBool(false);
    s.holdUntil = dateFromJson(o.value("holdUntil"));
    s.holdPath = o.value("holdPath").toString();
    s.holdReason = o.value("holdReason").toString();
    s.currentId = o.value("currentId").toString();
    s.currentStarted = dateFromJson(o.value("currentStarted"));
    s.currentEnds = dateFromJson(o.value("currentEnds"));
    s.contextKey = o.value("contextKey").toString();
    s.lastSetPath = o.value("lastSetPath").toString();
    s.lastPlayed = o.value("lastPlayed").toObject();
    s.bags = o.value("bags").toObject();
    s.history = stringsFromJson(o.value("history"));
    return s;
}

QDate thanksgiving(int year) {
    QDate d(year, 11, 1);
    while (d.dayOfWeek() != Qt::Thursday)
        d = d.addDays(1);
    return d.addDays(21);
}

QDate seasonDate(const QString &token, int year) {
    static const QRegularExpression monthDay("^(\\d{1,2})-(\\d{1,2})$");
    static const QRegularExpression holiday("^thanksgiving(?:([+-]\\d{1,2}))?$");
    const QString t = token.trimmed().toLower();
    if (auto m = monthDay.match(t); m.hasMatch()) {
        const int month = m.captured(1).toInt();
        int day = m.captured(2).toInt();
        // February 29 means the last day of February in other years.
        if (month == 2 && day == 29 && !QDate::isLeapYear(year))
            day = 28;
        return QDate(year, month, day);
    }
    if (auto m = holiday.match(t); m.hasMatch())
        return thanksgiving(year).addDays(m.captured(1).isEmpty() ? 0 : m.captured(1).toInt());
    return {};
}

bool inSeason(const QString &start, const QString &end, const QDate &date) {
    const int y = date.year();
    // A season that wraps over New Year (Nov 27 to Jan 6) is the union of
    // the one that began last year and the one that begins this year.
    for (int startYear : {y - 1, y}) {
        const QDate s = seasonDate(start, startYear);
        QDate e = seasonDate(end, startYear);
        if (!s.isValid() || !e.isValid())
            return false;
        if (e < s)
            e = seasonDate(end, startYear + 1);
        if (date >= s && date <= e)
            return true;
    }
    return false;
}

int seasonLength(const QString &start, const QString &end, int year) {
    const QDate s = seasonDate(start, year);
    QDate e = seasonDate(end, year);
    if (!s.isValid() || !e.isValid())
        return 0;
    if (e < s)
        e = seasonDate(end, year + 1);
    return int(s.daysTo(e)) + 1;
}

QString prettyName(const QString &fileName) {
    QString base = QFileInfo(fileName).completeBaseName();
    static const QRegularExpression number("^\\d+[a-z]?[-_ ]+");
    base.remove(number);
    base.remove(QRegularExpression("^animated[-_ ]+"));
    QStringList words = base.split(QRegularExpression("[-_ ]+"), Qt::SkipEmptyParts);
    // File names can't carry Hawaiian spelling; the names can.
    static const QHash<QString, QString> spelling{
        {"napali", "Nā Pali"},   {"haleakala", "Haleakalā"}, {"koolau", "Koʻolau"},
        {"mokolii", "Mokoliʻi"}, {"oahu", "Oʻahu"},
        {"ohana", "ʻOhana"},     {"hawaii", "Hawaiʻi"},       {"kauai", "Kauaʻi"},
        {"molokai", "Molokaʻi"}, {"lanai", "Lānaʻi"},         {"waikiki", "Waikīkī"}};
    for (QString &w : words) {
        if (const auto it = spelling.constFind(w.toLower()); it != spelling.constEnd())
            w = *it;
        else if (!w.isEmpty())
            w[0] = w[0].toUpper();
    }
    return words.isEmpty() ? fileName : words.join(' ');
}

QString fileNumber(const QString &fileName) {
    static const QRegularExpression number("^0*(\\d+[a-z]?)[-_ ]");
    const auto m = number.match(QFileInfo(fileName).fileName());
    return m.hasMatch() ? m.captured(1) : QString();
}

bool isVideoFile(const QString &path) {
    static const QStringList videos{"mp4", "webm", "mkv", "mov", "m4v", "avi", "ogv"};
    return videos.contains(QFileInfo(path).suffix().toLower());
}

bool readJson(const QString &path, QJsonObject *out) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return false;
    *out = doc.object();
    return true;
}

bool writeJson(const QString &path, const QJsonObject &o) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    f.setDirectWriteFallback(false);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
    return f.commit();
}

} // namespace Tides
