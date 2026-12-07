#include "backend.h"

#include "schedule.h"
#include "sun.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalSocket>
#include <QLocale>
#include <QProcess>
#include <QRegularExpression>
#include <QUrl>

using namespace Tides;

namespace {

constexpr int kUndoDepth = 100;

QVariantList itemsToVariant(const QList<Item> &items) {
    QVariantList out;
    for (const Item &i : items)
        out << QVariantMap{{"id", i.id}, {"minutes", i.minutes}};
    return out;
}

QString uniqueId(const Config &c, const QString &name) {
    QString base = name.toLower();
    base.replace(QRegularExpression("[^a-z0-9]+"), "-");
    base.remove(QRegularExpression("^-+|-+$"));
    if (base.isEmpty())
        base = "preset";
    QString id = base;
    for (int n = 2; c.preset(id); ++n)
        id = base + "-" + QString::number(n);
    return id;
}

bool validSlot(int slot) { return slot >= 0 && slot < SlotCount; }

} // namespace

Backend::Backend(QObject *parent)
    : Backend(Paths::standard(), parent) {}

Backend::Backend(const Paths &paths, QObject *parent)
    : QObject(parent), m_paths(paths), m_library(paths.themes, paths.current), m_thumbs(paths.thumbs) {
    init();
}

void Backend::init() {
    m_now = QDateTime::currentDateTime();
    readClockStyle();
    rescan();
    loadConfig();
    loadStatus();

    connect(&m_thumbs, &Thumbnails::ready, this, [this] { rescan(); });
    m_thumbs.ensure(m_library.all());

    // config.json and status.json are both replaced or rewritten by others:
    // watch their folders and the files, and re-arm after each change.
    m_reload.setSingleShot(true);
    m_reload.setInterval(150);
    connect(&m_reload, &QTimer::timeout, this, [this] {
        loadConfig();
        loadStatus();
        for (const QString &p : {m_paths.status, m_paths.config})
            if (QFileInfo::exists(p) && !m_watcher.files().contains(p))
                m_watcher.addPath(p);
    });
    QDir().mkpath(QFileInfo(m_paths.config).absolutePath());
    QDir().mkpath(QFileInfo(m_paths.status).absolutePath());
    m_watcher.addPaths({QFileInfo(m_paths.config).absolutePath(), QFileInfo(m_paths.status).absolutePath()});
    for (const QString &p : {m_paths.status, m_paths.config})
        if (QFileInfo::exists(p))
            m_watcher.addPath(p);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_reload.start(); });
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_reload.start(); });

    // Time left and "now" on the day line move once a minute, on the minute.
    m_minute.setSingleShot(true);
    connect(&m_minute, &QTimer::timeout, this, [this] {
        m_now = QDateTime::currentDateTime();
        emit nowChanged();
        emit sunChanged();
        loadStatus();
        m_minute.start(int(60000 - m_now.time().second() * 1000 - m_now.time().msec()) + 50);
    });
    m_minute.start(int(60000 - m_now.time().second() * 1000 - m_now.time().msec()) + 50);
}

// Times read the way the bar's clock reads them: "HH:mm" there means 16:16
// here, even with an English that would say 4:16 PM.
void Backend::readClockStyle() {
    QJsonObject shell;
    if (m_paths.shell.isEmpty() || !readJson(m_paths.shell, &shell))
        return;
    const QJsonObject layout = shell.value("bar").toObject().value("layout").toObject();
    for (auto section = layout.begin(); section != layout.end(); ++section)
        for (const QJsonValue &entry : section.value().toArray()) {
            const QJsonObject o = entry.toObject();
            if (!o.value("id").toString().contains("clock"))
                continue;
            const QString format = o.value("format").toString();
            if (format.contains('H'))
                m_clock24 = 1;
            else if (format.contains('h'))
                m_clock24 = 0;
            if (m_clock24 >= 0)
                return;
        }
}

QString Backend::formatTime(const QTime &t) const {
    if (m_clock24 == 1)
        return t.toString("HH:mm");
    return QLocale().toString(t, QLocale::ShortFormat);
}

void Backend::rescan() {
    m_library.scan();
    m_libraryList.clear();
    m_wallpapers.clear();
    for (const Wallpaper &w : m_library.all()) {
        const QVariantMap map = wallpaperMap(w);
        m_libraryList << map;
        m_wallpapers.insert(w.id, map);
    }
    emit libraryChanged();
}

QVariantMap Backend::wallpaperMap(const Wallpaper &w) const {
    const QString thumb = m_thumbs.fresh(w) ? QUrl::fromLocalFile(m_thumbs.pathFor(w)).toString() : QString();
    return {{"id", w.id}, {"name", w.name}, {"number", w.number}, {"theme", w.theme}, {"file", w.file},
            {"path", w.path}, {"video", QUrl::fromLocalFile(w.path).toString()}, {"thumb", thumb}};
}

void Backend::loadConfig() {
    QFile f(m_paths.config);
    if (!f.open(QIODevice::ReadOnly)) {
        if (m_config.presets.isEmpty()) {
            // Before the daemon has ever run: start from the same defaults.
            m_config = Config::defaults(m_library.ids());
            emit configChanged();
        }
        return;
    }
    const QString text = QString::fromUtf8(f.readAll());
    if (text == m_lastWritten)
        return;
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8());
    if (!doc.isObject())
        return;
    m_lastWritten = text;
    m_config = Config::fromJson(doc.object());
    emit configChanged();
    emit sunChanged();
}

void Backend::loadStatus() {
    QFile f(m_paths.status);
    QVariantMap s;
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        if (!doc.isObject())
            return; // caught mid-write; the next change brings the rest
        s = doc.object().toVariantMap();
    }
    // Running means its process is still there: a status left behind by a
    // daemon that stopped says nothing about now.
    const qint64 pid = s.value("pid").toLongLong();
    bool running = false;
    if (pid > 0) {
        QFile comm(QString("/proc/%1/comm").arg(pid));
        running = comm.open(QIODevice::ReadOnly) && comm.readAll().trimmed() == "tides";
    }
    if (s != m_status || running != m_daemonRunning) {
        m_status = s;
        m_daemonRunning = running;
        emit statusChanged();
    }
    if (running && m_problem.startsWith("daemon:"))
        setProblem({});
}

void Backend::setProblem(const QString &problem) {
    if (problem == m_problem)
        return;
    m_problem = problem;
    emit problemChanged();
}

QVariantList Backend::presets() const {
    QVariantList out;
    const QString autoPreset = m_status.value("autoPreset").toString();
    for (const Preset &p : m_config.presets) {
        QVariantList lists;
        QVariantList counts;
        for (int s = 0; s < SlotCount; ++s) {
            lists << QVariant(itemsToVariant(p.lists[s]));
            counts << int(p.lists[s].size());
        }
        out << QVariantMap{{"id", p.id}, {"name", p.name}, {"icon", p.icon}, {"shuffle", p.shuffle},
                           {"defaultMinutes", p.defaultMinutes}, {"seasonal", p.seasonal},
                           {"seasonStart", p.seasonStart}, {"seasonEnd", p.seasonEnd},
                           {"seasonLabel", seasonLabel(p.seasonal, p.seasonStart, p.seasonEnd)},
                           {"inSeason", p.seasonal && inSeason(p.seasonStart, p.seasonEnd, m_now.date())},
                           {"isAuto", p.id == autoPreset},
                           {"isFallback", p.id == m_config.settings.fallbackPreset},
                           {"lists", lists}, {"counts", counts}};
    }
    return out;
}

QVariantMap Backend::preset(const QString &id) const {
    for (const QVariant &v : presets())
        if (v.toMap().value("id").toString() == id)
            return v.toMap();
    return {};
}

QVariantMap Backend::settings() const { return m_config.settings.toJson().toVariantMap(); }

QVariantMap Backend::wallpaper(const QString &id) const {
    if (const Wallpaper *w = m_library.find(id))
        return wallpaperMap(*w);
    return {{"id", id}, {"name", prettyName(id.section('/', 1))}, {"number", fileNumber(id.section('/', 1))},
            {"missing", true}, {"thumb", QString()}};
}

QString Backend::seasonLabel(bool seasonal, const QString &start, const QString &end) const {
    if (!seasonal)
        return tr("Only when chosen");
    // The dates of the occurrence that is on, or the next one.
    const QDate today = m_now.date();
    QDate s, e;
    for (int y : {today.year() - 1, today.year(), today.year() + 1}) {
        s = seasonDate(start, y);
        e = seasonDate(end, y);
        if (!s.isValid() || !e.isValid())
            return tr("Dates not set");
        if (e < s)
            e = seasonDate(end, y + 1);
        if (e >= today)
            break;
    }
    const QLocale locale;
    const QString format = locale.dateFormat(QLocale::ShortFormat).contains(QRegularExpression("^[dD]"))
                               ? "d MMM" : "MMM d";
    return tr("%1 – %2").arg(locale.toString(s, format), locale.toString(e, format));
}

QVariantMap Backend::sun() const {
    const Settings &st = m_config.settings;
    const SunTimes sun = sunTimes(m_now.date(), st.latitude, st.longitude);
    QVariantList day;
    for (const Interval &i : dayIntervals(st, m_now.date()))
        day << QVariantMap{{"start", i.start}, {"end", i.end}, {"slot", i.slot},
                           {"label", formatTime(i.start.time())},
                           {"startMinute", i.start.time().hour() * 60 + i.start.time().minute()},
                           {"endMinute", i.end.date() > m_now.date() ? 24 * 60
                                                                     : i.end.time().hour() * 60 + i.end.time().minute()}};
    return {{"sunrise", sun.sunrise.isValid() ? formatTime(sun.sunrise.time()) : QString()},
            {"sunset", sun.sunset.isValid() ? formatTime(sun.sunset.time()) : QString()},
            {"polarDay", sun.polarDay}, {"polarNight", sun.polarNight}, {"day", day},
            {"place", st.placeName}};
}

QString Backend::clockTime(const QString &isoTime) const {
    const QDateTime t = QDateTime::fromString(isoTime, Qt::ISODate).toLocalTime();
    return t.isValid() ? formatTime(t.time()) : QString();
}

QString Backend::timeLabel(const QString &hhmm) const {
    const QTime t = QTime::fromString(hhmm, "HH:mm");
    return t.isValid() ? formatTime(t) : hhmm;
}

QString Backend::minutesLabel(int minutes) const {
    if (minutes >= 60 && minutes % 60 == 0)
        return tr("%Ln h", "", minutes / 60);
    if (minutes > 60)
        return tr("%1 h %2 min").arg(minutes / 60).arg(minutes % 60);
    return tr("%Ln min", "", minutes);
}

void Backend::edit(const std::function<void(Config &)> &change) {
    const QJsonObject before = m_config.toJson();
    Config next = m_config;
    change(next);
    if (next.toJson() == before)
        return;
    m_undo.append(before);
    while (m_undo.size() > kUndoDepth)
        m_undo.removeFirst();
    m_redo.clear();
    m_config = next;
    save();
}

void Backend::save() {
    const QJsonObject o = m_config.toJson();
    m_lastWritten = QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Indented));
    if (!writeJson(m_paths.config, o))
        setProblem(tr("Couldn't save to %1").arg(m_paths.config));
    else if (!m_problem.isEmpty() && !m_problem.startsWith("daemon:"))
        setProblem({});
    emit configChanged();
    emit sunChanged();
}

void Backend::undo() {
    if (m_undo.isEmpty())
        return;
    m_redo.append(m_config.toJson());
    m_config = Config::fromJson(m_undo.takeLast());
    save();
}

void Backend::redo() {
    if (m_redo.isEmpty())
        return;
    m_undo.append(m_config.toJson());
    m_config = Config::fromJson(m_redo.takeLast());
    save();
}

QString Backend::createPreset(const QString &name, const QString &icon) {
    const QString clean = name.trimmed().left(60);
    const QString id = uniqueId(m_config, clean.isEmpty() ? tr("New preset") : clean);
    edit([&](Config &c) {
        Preset p;
        p.id = id;
        p.name = clean.isEmpty() ? tr("New preset") : clean;
        p.icon = icon.isEmpty() ? QStringLiteral("✨") : icon.left(8);
        c.presets.append(p);
    });
    return id;
}

QString Backend::duplicatePreset(const QString &id) {
    const Preset *from = m_config.preset(id);
    if (!from)
        return {};
    Preset copy = *from;
    copy.name = tr("%1 copy").arg(from->name);
    copy.id = uniqueId(m_config, copy.name);
    copy.seasonal = false;
    edit([&](Config &c) {
        int at = 0;
        while (at < c.presets.size() && c.presets[at].id != id)
            ++at;
        c.presets.insert(at + 1, copy);
    });
    return copy.id;
}

void Backend::deletePreset(const QString &id) {
    edit([&](Config &c) {
        c.presets.erase(std::remove_if(c.presets.begin(), c.presets.end(), [&](const Preset &p) { return p.id == id; }),
                        c.presets.end());
    });
}

void Backend::renamePreset(const QString &id, const QString &name) {
    const QString clean = name.trimmed().left(60);
    if (clean.isEmpty())
        return;
    edit([&](Config &c) {
        if (Preset *p = c.preset(id))
            p->name = clean;
    });
}

void Backend::setPresetIcon(const QString &id, const QString &icon) {
    edit([&](Config &c) {
        if (Preset *p = c.preset(id))
            p->icon = icon.left(8);
    });
}

void Backend::setShuffle(const QString &id, bool shuffle) {
    edit([&](Config &c) {
        if (Preset *p = c.preset(id))
            p->shuffle = shuffle;
    });
}

void Backend::setDefaultMinutes(const QString &id, int minutes) {
    edit([&](Config &c) {
        if (Preset *p = c.preset(id))
            p->defaultMinutes = qBound(1, minutes, 24 * 60);
    });
}

void Backend::setSeason(const QString &id, bool seasonal, const QString &start, const QString &end) {
    if (seasonal && (!seasonDate(start, 2026).isValid() || !seasonDate(end, 2026).isValid()))
        return;
    edit([&](Config &c) {
        if (Preset *p = c.preset(id)) {
            p->seasonal = seasonal;
            if (!start.isEmpty())
                p->seasonStart = start;
            if (!end.isEmpty())
                p->seasonEnd = end;
        }
    });
}

void Backend::movePreset(int from, int to) {
    edit([&](Config &c) {
        if (from >= 0 && from < c.presets.size() && to >= 0 && to < c.presets.size())
            c.presets.move(from, to);
    });
}

void Backend::addItems(const QString &presetId, int slot, const QStringList &ids) {
    if (!validSlot(slot))
        return;
    edit([&](Config &c) {
        Preset *p = c.preset(presetId);
        if (!p)
            return;
        for (const QString &id : ids) {
            const bool there = std::any_of(p->lists[slot].begin(), p->lists[slot].end(),
                                           [&](const Item &i) { return i.id == id; });
            if (!there && m_library.find(id))
                p->lists[slot].append({id, p->defaultMinutes});
        }
    });
}

void Backend::removeItem(const QString &presetId, int slot, int index) {
    if (!validSlot(slot))
        return;
    edit([&](Config &c) {
        Preset *p = c.preset(presetId);
        if (p && index >= 0 && index < p->lists[slot].size())
            p->lists[slot].removeAt(index);
    });
}

void Backend::moveItem(const QString &presetId, int slot, int from, int to) {
    if (!validSlot(slot))
        return;
    edit([&](Config &c) {
        Preset *p = c.preset(presetId);
        if (p && from >= 0 && from < p->lists[slot].size() && to >= 0 && to < p->lists[slot].size())
            p->lists[slot].move(from, to);
    });
}

void Backend::setItemMinutes(const QString &presetId, int slot, int index, int minutes) {
    if (!validSlot(slot))
        return;
    edit([&](Config &c) {
        Preset *p = c.preset(presetId);
        if (p && index >= 0 && index < p->lists[slot].size())
            p->lists[slot][index].minutes = qBound(1, minutes, 24 * 60);
    });
}

void Backend::setAllMinutes(const QString &presetId, int slot, int minutes) {
    if (!validSlot(slot))
        return;
    edit([&](Config &c) {
        if (Preset *p = c.preset(presetId))
            for (Item &i : p->lists[slot])
                i.minutes = qBound(1, minutes, 24 * 60);
    });
}

void Backend::setSetting(const QString &key, const QVariant &value) {
    edit([&](Config &c) {
        QJsonObject o = c.settings.toJson();
        if (!o.contains(key))
            return;
        o.insert(key, QJsonValue::fromVariant(value));
        if (key == "latitude" || key == "longitude")
            o.insert("locationSet", true);
        c.settings = Settings::fromJson(o);
    });
}

void Backend::keep(int minutes) {
    QJsonObject command{{"cmd", "keep"}};
    if (minutes > 0)
        command.insert("minutes", minutes);
    send(command);
}

void Backend::play(const QString &id, int minutes) {
    QJsonObject command{{"cmd", "play"}, {"id", id}};
    if (minutes > 0)
        command.insert("minutes", minutes);
    send(command);
}

void Backend::send(const QJsonObject &command) {
    auto *socket = new QLocalSocket(this);
    connect(socket, &QLocalSocket::connected, socket, [socket, command] {
        socket->write(QJsonDocument(command).toJson(QJsonDocument::Compact) + "\n");
    });
    connect(socket, &QLocalSocket::readyRead, socket, [this, socket] {
        if (!socket->canReadLine())
            return;
        const QJsonObject reply = QJsonDocument::fromJson(socket->readLine()).object();
        if (!reply.value("ok").toBool())
            setProblem(reply.value("error").toString());
        else if (m_problem.startsWith("daemon:"))
            setProblem({});
        const QVariantMap s = reply.value("status").toObject().toVariantMap();
        if (!s.isEmpty() && s != m_status) {
            m_status = s;
            m_daemonRunning = true;
            emit statusChanged();
        }
        socket->disconnectFromServer();
    });
    connect(socket, &QLocalSocket::errorOccurred, socket, [this, socket](QLocalSocket::LocalSocketError error) {
        if (error != QLocalSocket::PeerClosedError) {
            setProblem("daemon:" + tr("The rotation isn't running."));
            if (m_daemonRunning) {
                m_daemonRunning = false;
                emit statusChanged();
            }
        }
        socket->deleteLater();
    });
    connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
    socket->connectToServer(m_paths.socket);
}

void Backend::startDaemon() {
    // The user service when it is installed; otherwise the daemon on its own.
    QProcess *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p](int code) {
        p->deleteLater();
        if (code != 0)
            QProcess::startDetached(QCoreApplication::applicationFilePath(), {"daemon"});
        QTimer::singleShot(800, this, [this] { loadStatus(); });
    });
    p->start("systemctl", {"--user", "enable", "--now", "tides.service"});
}
