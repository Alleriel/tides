#include "engine.h"

#include "sun.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalSocket>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <algorithm>
#include <random>

namespace Tides {

namespace {

constexpr int kMaxHistory = 30;
constexpr int kGameRecheckSecs = 120;
// The timer never sleeps longer than this, so a suspend or a clock change is
// caught up with soon after.
constexpr int kLongestSleepSecs = 15 * 60;

bool samePath(const QString &a, const QString &b) {
    if (a.isEmpty() || b.isEmpty())
        return false;
    if (QDir::cleanPath(a) == QDir::cleanPath(b))
        return true;
    const QString ca = QFileInfo(a).canonicalFilePath();
    return !ca.isEmpty() && ca == QFileInfo(b).canonicalFilePath();
}

bool contains(const QList<Item> &items, const QString &id) {
    return std::any_of(items.begin(), items.end(), [&](const Item &i) { return i.id == id; });
}

QString iso(const QDateTime &t) { return t.isValid() ? t.toString(Qt::ISODate) : QString(); }

QStringList stringList(const QJsonValue &v) {
    QStringList out;
    for (const QJsonValue &e : v.toArray())
        out << e.toString();
    return out;
}

} // namespace

Engine::Engine(const Paths &paths, QObject *parent)
    : QObject(parent), m_paths(paths), m_library(paths.themes, paths.current), m_thumbs(paths.thumbs) {
    clock = [] { return QDateTime::currentDateTime(); };
    gameRunning = [] { return gamesRunningNow(); };
    applier = [](const QString &path) { QProcess::startDetached("omarchy-theme-bg-set", {path}); };
    shuffler = [](QStringList &list) {
        std::shuffle(list.begin(), list.end(), std::mt19937(QRandomGenerator::global()->generate()));
    };

    m_timer.setSingleShot(true);
    m_timer.setTimerType(Qt::VeryCoarseTimer);
    connect(&m_timer, &QTimer::timeout, this, [this] { evaluate(); });

    m_backgroundDebounce.setSingleShot(true);
    m_backgroundDebounce.setInterval(400);
    connect(&m_backgroundDebounce, &QTimer::timeout, this, &Engine::backgroundChanged);
    m_configDebounce.setSingleShot(true);
    m_configDebounce.setInterval(300);
    connect(&m_configDebounce, &QTimer::timeout, this, &Engine::reloadConfig);

    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString &dir) {
        if (samePath(dir, m_paths.current))
            m_backgroundDebounce.start();
        else
            m_configDebounce.start();
    });
    connect(&m_thumbs, &Thumbnails::ready, this, [this] { writeStatus(); });

    connect(&m_server, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *socket = m_server.nextPendingConnection()) {
            connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
            connect(socket, &QLocalSocket::readyRead, socket, [this, socket] {
                if (!socket->canReadLine())
                    return;
                const QJsonObject command = QJsonDocument::fromJson(socket->readLine()).object();
                const QJsonObject reply = handle(command);
                socket->write(QJsonDocument(reply).toJson(QJsonDocument::Compact) + "\n");
                socket->flush();
                socket->disconnectFromServer();
            });
        }
    });
}

Engine::~Engine() { m_server.close(); }

bool Engine::start(QString *error) {
    m_library.scan();

    QJsonObject o;
    if (readJson(m_paths.config, &o)) {
        m_config = Config::fromJson(o);
    } else {
        m_config = Config::defaults(m_library.ids());
        loadLocationDefault();
        writeJson(m_paths.config, m_config.toJson());
    }
    if (QFile f(m_paths.config); f.open(QIODevice::ReadOnly))
        m_lastConfigText = QString::fromUtf8(f.readAll());
    if (readJson(m_paths.state, &o))
        m_state = State::fromJson(o);

    // One daemon at a time: a second one finds the first answering.
    {
        QLocalSocket probe;
        probe.connectToServer(m_paths.socket);
        if (probe.waitForConnected(300)) {
            if (error)
                *error = "Tides is already running";
            return false;
        }
    }
    QLocalServer::removeServer(m_paths.socket);
    QDir().mkpath(QFileInfo(m_paths.socket).absolutePath());
    if (!m_server.listen(m_paths.socket)) {
        if (error)
            *error = "Can't listen on " + m_paths.socket + ": " + m_server.errorString();
        return false;
    }

    QDir().mkpath(QFileInfo(m_paths.config).absolutePath());
    m_watcher.addPath(QFileInfo(m_paths.config).absolutePath());
    if (QFileInfo::exists(m_paths.current))
        m_watcher.addPath(m_paths.current);

    // What is on screen now: carried on with, or taken as picked by hand.
    const QString onScreen = readBackground(m_paths.current);
    m_lastSeenBackground = onScreen;
    const QDateTime now = clock();
    if (m_state.lastSetPath.isEmpty()) {
        const Context ctx = resolve(m_config, m_state.mode, now);
        const Wallpaper *w = m_library.fromPath(onScreen);
        if (w && contains(ctx.items, w->id)) {
            m_state.currentId = w->id;
            m_state.currentStarted = now;
            m_state.currentEnds = now.addSecs(60 * minutesFor(ctx.items, w->id, 20));
            m_state.contextKey = ctx.key;
            m_state.lastPlayed.insert(ctx.key, w->id);
            m_state.history = {w->id};
            m_state.lastSetPath = onScreen;
            saveState();
        } else if (!onScreen.isEmpty()) {
            // Something not in the rotation: treat it as picked by hand.
            m_state.lastSetPath = "-";
            m_lastSeenBackground.clear();
            backgroundChanged();
        }
    } else if (!onScreen.isEmpty() && !samePath(onScreen, m_state.lastSetPath)
               && !samePath(onScreen, m_state.holdPath)) {
        // Changed while Tides wasn't running.
        m_lastSeenBackground.clear();
        backgroundChanged();
    }

    m_thumbs.ensure(m_library.all());
    evaluate();
    return true;
}

void Engine::loadLocationDefault() {
    // The weather location the desktop already uses, when one is set.
    QJsonObject w;
    if (readJson(m_paths.weather, &w) && w.value("latitude").isDouble() && w.value("longitude").isDouble()) {
        m_config.settings.latitude = w.value("latitude").toDouble();
        m_config.settings.longitude = w.value("longitude").toDouble();
        m_config.settings.placeName = w.value("name").toString();
        m_config.settings.locationSet = true;
        return;
    }
    if (!fetchLocation)
        return;
    // Otherwise the same lookup the weather widget makes, once.
    if (!m_network)
        m_network = new QNetworkAccessManager(this);
    QNetworkRequest request(QUrl("https://geo.omarchy.org/"));
    request.setTransferTimeout(5000);
    QNetworkReply *reply = m_network->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError || m_config.settings.locationSet)
            return;
        const QJsonObject o = QJsonDocument::fromJson(reply->read(64 * 1024)).object();
        if (!o.value("latitude").isDouble() || !o.value("longitude").isDouble())
            return;
        m_config.settings.latitude = qBound(-90.0, o.value("latitude").toDouble(), 90.0);
        m_config.settings.longitude = qBound(-180.0, o.value("longitude").toDouble(), 180.0);
        m_config.settings.placeName = o.value("name").toString().left(80);
        m_config.settings.locationSet = true;
        writeJson(m_paths.config, m_config.toJson());
        evaluate();
    });
}

QString Engine::readBackground(const QString &currentDir) {
    const QFileInfo link(currentDir + "/background");
    if (!link.isSymLink())
        return link.exists() ? link.absoluteFilePath() : QString();
    QString target = link.symLinkTarget();
    return target;
}

bool Engine::gamesRunningNow() {
    static const QRegularExpression wow("^wow.*\\.exe$", QRegularExpression::CaseInsensitiveOption);
    QDirIterator it("/proc", QDir::Dirs | QDir::NoDotAndDotDot);
    while (it.hasNext()) {
        const QString dir = it.next();
        const QString pid = QFileInfo(dir).fileName();
        if (pid.isEmpty() || !pid[0].isDigit())
            continue;
        QFile comm(dir + "/comm");
        if (comm.open(QIODevice::ReadOnly)) {
            const QString name = QString::fromUtf8(comm.readAll()).trimmed();
            if (wow.match(name).hasMatch() || name == "gamescope" || name == "gamescope-wl")
                return true;
            // Steam starts every game through its reaper, "reaper SteamLaunch AppId=…".
            if (name == "reaper") {
                QFile cmd(dir + "/cmdline");
                if (cmd.open(QIODevice::ReadOnly) && cmd.readAll().contains("SteamLaunch"))
                    return true;
            }
        }
    }
    return false;
}

void Engine::reloadConfig() {
    QFile f(m_paths.config);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QString text = QString::fromUtf8(f.readAll());
    if (text == m_lastConfigText)
        return;
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8());
    if (!doc.isObject())
        return; // half written, or broken by hand: keep the last good one
    m_lastConfigText = text;
    m_config = Config::fromJson(doc.object());
    evaluate();
}

void Engine::backgroundChanged() {
    // A theme switch replaces the folder; watch the new one.
    if (QFileInfo::exists(m_paths.current) && !m_watcher.directories().contains(m_paths.current))
        m_watcher.addPath(m_paths.current);
    const QString path = readBackground(m_paths.current);
    if (path.isEmpty() || path == m_lastSeenBackground)
        return;
    m_lastSeenBackground = path;
    if (samePath(path, m_state.lastSetPath))
        return;
    // Picked by hand: keep it for a while, then carry on.
    const QDateTime now = clock();
    const Settings &s = m_config.settings;
    if (isVideoFile(path))
        hold(path, now.addSecs(60 * s.holdMinutes), "picked");
    else
        hold(path, s.holdStills ? now.addSecs(60 * s.holdMinutes) : QDateTime(), "still");
    m_state.lastSetPath = path;
    saveState();
    evaluate();
}

void Engine::hold(const QString &path, const QDateTime &until, const QString &reason) {
    m_state.holdPath = path;
    m_state.holdUntil = until;
    m_state.holdReason = reason;
}

void Engine::clearHold() {
    m_state.holdPath.clear();
    m_state.holdUntil = QDateTime();
    m_state.holdReason.clear();
}

void Engine::evaluate() { evaluate(Step::None, false); }

void Engine::evaluate(Step step, bool userAsked) {
    const QDateTime now = clock();
    m_library.scan();
    m_thumbs.ensure(m_library.all());
    m_timer.stop();
    m_waitingForGame = false;

    if (m_state.paused && step == Step::None) {
        writeStatus();
        return;
    }
    if (m_state.holding(now) && step == Step::None) {
        if (m_state.holdUntil.isValid())
            arm(m_state.holdUntil);
        writeStatus();
        return;
    }
    if (!m_state.holdReason.isEmpty()) {
        // The hold ran out, or Next was pressed during it.
        clearHold();
        if (step == Step::None)
            step = Step::Force;
    }

    const Context ctx = resolve(m_config, m_state.mode, now);
    const auto use = [this](const QString &id) { return usable(id); };
    const bool any = std::any_of(ctx.items.begin(), ctx.items.end(), [&](const Item &i) { return usable(i.id); });
    if (!any) {
        m_problem = ctx.presetId.isEmpty() ? "no-presets" : "empty";
        saveState();
        if (!m_state.paused)
            arm(ctx.until);
        writeStatus();
        return;
    }
    m_problem.clear();

    const bool inList = contains(ctx.items, m_state.currentId) && usable(m_state.currentId);
    const bool expired = !m_state.currentEnds.isValid() || now >= m_state.currentEnds;
    const bool contextChanged = ctx.key != m_state.contextKey;
    // A list was resumed after something else played: put this one back.
    const Wallpaper *current = m_library.find(m_state.currentId);
    const bool offScreen = current && !samePath(m_state.lastSetPath, m_library.playPath(*current));
    const bool needSwitch = step != Step::None || !inList || expired;

    if (!needSwitch) {
        if (contextChanged) {
            // It belongs to the new list too: let it finish.
            m_state.contextKey = ctx.key;
            m_state.lastPlayed.insert(ctx.key, m_state.currentId);
        }
        if (offScreen)
            putOnScreen(m_library.playPath(*current));
        saveState();
    } else {
        if (!userAsked && m_config.settings.pauseWhileGaming && gameRunning()) {
            // Never change the desktop under a game; look again in a bit.
            m_waitingForGame = true;
            arm(now.addSecs(kGameRecheckSecs));
            writeStatus();
            return;
        }
        const QString last = contextChanged ? m_state.lastPlayed.value(ctx.key).toString() : m_state.currentId;
        QStringList bag = stringList(m_state.bags.value(ctx.key));
        const QString id = nextId(ctx.items, last, ctx.shuffle, &bag, m_state.currentId, use, shuffler);
        m_state.bags.insert(ctx.key, QJsonArray::fromStringList(bag));
        const Preset *p = m_config.preset(ctx.presetId);
        play(id, ctx, minutesFor(ctx.items, id, p ? p->defaultMinutes : 20), now);
    }

    if (!m_state.paused) {
        QDateTime wake = std::min(m_state.currentEnds, ctx.until);
        arm(wake);
    }
    writeStatus();
}

void Engine::play(const QString &id, const Context &ctx, int minutes, const QDateTime &now) {
    const Wallpaper *w = m_library.find(id);
    if (!w)
        return;
    m_state.currentId = id;
    m_state.currentStarted = now;
    m_state.currentEnds = now.addSecs(60 * std::max(1, minutes));
    m_state.contextKey = ctx.key;
    m_state.lastPlayed.insert(ctx.key, id);
    if (m_state.history.isEmpty() || m_state.history.last() != id)
        m_state.history.append(id);
    while (m_state.history.size() > kMaxHistory)
        m_state.history.removeFirst();
    putOnScreen(m_library.playPath(*w));
    saveState();
}

void Engine::putOnScreen(const QString &path) {
    m_state.lastSetPath = path;
    if (samePath(readBackground(m_paths.current), path))
        return;
    if (applier)
        applier(path);
}

void Engine::previous() {
    const QDateTime now = clock();
    QStringList &h = m_state.history;
    // The last entry is what is playing; the one before it is the way back.
    while (!h.isEmpty() && h.last() == m_state.currentId)
        h.removeLast();
    while (!h.isEmpty() && !usable(h.last()))
        h.removeLast();
    if (h.isEmpty())
        return;
    const QString id = h.takeLast();
    clearHold();
    const Context ctx = resolve(m_config, m_state.mode, now);
    const Preset *p = m_config.preset(ctx.presetId);
    const int fallback = p ? p->defaultMinutes : 20;
    if (contains(ctx.items, id)) {
        play(id, ctx, minutesFor(ctx.items, id, fallback), now);
    } else {
        // From another list (an earlier season or time of day): it stays
        // for its own time as a hold, then the rotation carries on.
        const Wallpaper *w = m_library.find(id);
        m_state.history.append(id);
        putOnScreen(m_library.playPath(*w));
        hold(m_state.lastSetPath, now.addSecs(60 * fallback), "kept");
        saveState();
    }
    evaluate();
}

QJsonObject Engine::handle(const QJsonObject &command) {
    const QString cmd = command.value("cmd").toString();
    const QDateTime now = clock();
    const int holdMinutes = command.value("minutes").toInt(m_config.settings.holdMinutes);

    if (cmd == "status") {
        // Nothing to do.
    } else if (cmd == "next") {
        evaluate(Step::Advance, true);
    } else if (cmd == "previous" || cmd == "prev") {
        previous();
    } else if (cmd == "pause") {
        m_state.paused = true;
        saveState();
        evaluate();
    } else if (cmd == "resume" || (cmd == "toggle" && (m_state.paused || !m_state.holdReason.isEmpty()))) {
        const bool wasHolding = !m_state.holdReason.isEmpty();
        m_state.paused = false;
        clearHold();
        // What was paused on gets its full time again.
        if (!wasHolding && m_state.currentEnds.isValid()) {
            const Context ctx = resolve(m_config, m_state.mode, now);
            m_state.currentStarted = now;
            m_state.currentEnds = now.addSecs(60 * minutesFor(ctx.items, m_state.currentId, 20));
        }
        saveState();
        evaluate(wasHolding ? Step::Force : Step::None, true);
    } else if (cmd == "toggle") {
        m_state.paused = true;
        saveState();
        evaluate();
    } else if (cmd == "keep") {
        // Keep what is on screen, or keep it longer.
        const QString onScreen = readBackground(m_paths.current);
        QDateTime from = now;
        if (m_state.holding(now) && m_state.holdUntil.isValid() && samePath(onScreen, m_state.holdPath))
            from = m_state.holdUntil;
        hold(onScreen, from.addSecs(60 * std::max(1, holdMinutes)), "kept");
        m_state.lastSetPath = onScreen;
        saveState();
        evaluate();
    } else if (cmd == "play") {
        const Wallpaper *w = m_library.find(command.value("id").toString());
        if (!w) {
            m_library.scan();
            w = m_library.find(command.value("id").toString());
        }
        if (!w)
            return {{"ok", false}, {"error", "No such wallpaper"}, {"status", status()}};
        const QString path = m_library.playPath(*w);
        putOnScreen(path);
        hold(path, now.addSecs(60 * std::max(1, holdMinutes)), "kept");
        saveState();
        evaluate();
    } else if (cmd == "release") {
        if (!m_state.holdReason.isEmpty()) {
            clearHold();
            saveState();
            evaluate(Step::Force, true);
        }
    } else if (cmd == "mode") {
        const QString mode = command.value("mode").toString();
        if (mode != "auto" && !m_config.preset(mode))
            return {{"ok", false}, {"error", "No such preset"}, {"status", status()}};
        m_state.mode = mode;
        // Choosing a preset means wanting to see it now.
        clearHold();
        m_state.paused = false;
        saveState();
        evaluate(Step::None, true);
    } else if (cmd == "reload") {
        reloadConfig();
    } else {
        return {{"ok", false}, {"error", "Unknown command: " + cmd}};
    }
    return {{"ok", true}, {"status", status()}};
}

void Engine::arm(const QDateTime &at) {
    const QDateTime now = clock();
    qint64 ms = at.isValid() ? now.msecsTo(at) : qint64(kLongestSleepSecs) * 1000;
    ms = std::clamp<qint64>(ms, 1000, qint64(kLongestSleepSecs) * 1000);
    m_timer.start(int(ms));
}

void Engine::saveState() { writeJson(m_paths.state, m_state.toJson()); }

QJsonObject Engine::wallpaperJson(const QString &id) const {
    const Wallpaper *w = m_library.find(id);
    if (!w)
        return {};
    return {{"id", w->id}, {"name", w->name}, {"number", w->number}, {"theme", w->theme},
            {"file", w->file}, {"thumb", m_thumbs.fresh(*w) ? m_thumbs.pathFor(*w) : QString()}};
}

QJsonObject Engine::pathJson(const QString &path) const {
    if (const Wallpaper *w = m_library.fromPath(path))
        return wallpaperJson(w->id);
    return {{"id", QString()}, {"name", prettyName(QFileInfo(path).fileName())}, {"number", QString()},
            {"file", QFileInfo(path).fileName()}, {"path", path}, {"thumb", isVideoFile(path) ? QString() : path},
            {"still", !isVideoFile(path)}};
}

QJsonObject Engine::status() const {
    const QDateTime now = clock();
    const Context ctx = resolve(m_config, m_state.mode, now);
    const Settings &s = m_config.settings;

    QString state = "playing";
    if (m_state.paused)
        state = "paused";
    else if (m_state.holding(now))
        state = m_state.holdReason == "still" ? "still" : "holding";
    else if (m_waitingForGame)
        state = "gaming";
    else if (!m_problem.isEmpty())
        state = m_problem;

    QJsonObject o{{"version", 1}, {"running", true}, {"pid", qint64(QCoreApplication::applicationPid())},
                  {"updated", iso(now)}, {"state", state}, {"mode", m_state.mode}, {"paused", m_state.paused},
                  {"autoPreset", seasonalPreset(m_config, now.date())}, {"slot", slotKey(ctx.slot)},
                  {"timeSlot", slotKey(ctx.timeSlot)}, {"contextUntil", iso(ctx.until)},
                  {"holdMinutes", s.holdMinutes}};

    if (const Preset *p = m_config.preset(ctx.presetId))
        o.insert("preset", QJsonObject{{"id", p->id}, {"name", p->name}, {"icon", p->icon}});
    if (const Preset *p = m_config.preset(ctx.listPresetId); p && ctx.listPresetId != ctx.presetId)
        o.insert("borrowedFrom", QJsonObject{{"id", p->id}, {"name", p->name}, {"icon", p->icon}});

    QJsonObject hold;
    if (!m_state.holdReason.isEmpty()) {
        hold = pathJson(m_state.holdPath);
        hold.insert("until", iso(m_state.holdUntil));
        hold.insert("reason", m_state.holdReason);
    }
    o.insert("hold", hold);

    QJsonObject current = wallpaperJson(m_state.currentId);
    if (!current.isEmpty()) {
        current.insert("startedAt", iso(m_state.currentStarted));
        current.insert("endsAt", iso(m_state.currentEnds));
    }
    o.insert("current", current);
    // What is actually showing, whoever put it there.
    o.insert("showing", m_state.holding(now) ? hold : current);

    const auto use = [this](const QString &id) { return usable(id); };
    QJsonArray next;
    QDateTime at = m_state.currentEnds.isValid() && m_state.currentEnds > now ? m_state.currentEnds : now;
    if (m_state.holding(now) && m_state.holdUntil.isValid())
        at = m_state.holdUntil;
    const QStringList bag = stringList(m_state.bags.value(ctx.key));
    const QString after = ctx.key == m_state.contextKey ? m_state.currentId : m_state.lastPlayed.value(ctx.key).toString();
    // Times only reach as far as this list plays: past the point where the
    // part of the day hands over to another list, they would be guesses.
    QDateTime cutoff;
    if (ctx.until.isValid() && resolve(m_config, m_state.mode, ctx.until).key != ctx.key)
        cutoff = ctx.until;
    const QStringList known = upcoming(ctx.items, after, ctx.shuffle, bag, use, int(ctx.items.size()));
    for (const QString &id : known) {
        QJsonObject n = wallpaperJson(id);
        if (!cutoff.isValid() || at < cutoff)
            n.insert("at", iso(at));
        next.append(n);
        at = at.addSecs(60 * minutesFor(ctx.items, id, 20));
    }
    o.insert("next", next);
    // The rest of the list: in a shuffled one these come in the next round,
    // in an order that is only dealt when that round starts.
    const QString showingId = m_state.holding(now) ? QString() : m_state.currentId;
    QJsonArray later;
    QStringList seen = known;
    for (const Item &item : ctx.items) {
        if (seen.contains(item.id) || item.id == showingId || item.id == after || !usable(item.id))
            continue;
        seen << item.id;
        later.append(wallpaperJson(item.id));
    }
    o.insert("later", later);

    const SunTimes sun = sunTimes(now.date(), s.latitude, s.longitude);
    o.insert("sun", QJsonObject{{"sunrise", iso(sun.sunrise)}, {"sunset", iso(sun.sunset)},
                                {"polarDay", sun.polarDay}, {"polarNight", sun.polarNight},
                                {"place", s.placeName}});
    QJsonArray day;
    for (const Interval &i : dayIntervals(s, now.date()))
        day.append(QJsonObject{{"start", iso(i.start)}, {"end", iso(i.end)}, {"slot", slotKey(i.slot)}});
    o.insert("day", day);

    QJsonArray presets;
    for (const Preset &p : m_config.presets) {
        int count = 0;
        for (const auto &list : p.lists)
            count += int(list.size());
        presets.append(QJsonObject{{"id", p.id}, {"name", p.name}, {"icon", p.icon}, {"seasonal", p.seasonal},
                                   {"inSeason", p.seasonal && inSeason(p.seasonStart, p.seasonEnd, now.date())},
                                   {"count", count}});
    }
    o.insert("presets", presets);
    return o;
}

void Engine::writeStatus() {
    // Written in place rather than swapped in, so the bar's watch on the
    // file stays on it; readers skip a read that catches it half written.
    QDir().mkpath(QFileInfo(m_paths.status).absolutePath());
    QFile f(m_paths.status);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QJsonDocument(status()).toJson(QJsonDocument::Indented));
}

} // namespace Tides
