#pragma once

#include "library.h"
#include "model.h"
#include "paths.h"
#include "schedule.h"
#include "thumbnails.h"

#include <QFileSystemWatcher>
#include <QJsonObject>
#include <QLocalServer>
#include <QObject>
#include <QTimer>
#include <functional>

class QNetworkAccessManager;

namespace Tides {

// The rotation itself, run by `tides daemon`. It puts the right wallpaper up
// for the season and the time of day, waits out a wallpaper picked by hand,
// keeps clear of games, and tells the bar and the app what it is doing
// through status.json. Commands arrive on a local socket.
class Engine : public QObject {
    Q_OBJECT
public:
    explicit Engine(const Paths &paths, QObject *parent = nullptr);
    ~Engine() override;

    // Seams for the tests; the defaults are the real clock, a look at the
    // running processes, and omarchy-theme-bg-set.
    std::function<QDateTime()> clock;
    std::function<bool()> gameRunning;
    std::function<void(const QString &path)> applier;
    std::function<void(QStringList &)> shuffler;
    bool fetchLocation = true;   // ask geo.omarchy.org once when there is no location

    bool start(QString *error = nullptr);
    QJsonObject handle(const QJsonObject &command);
    void evaluate();
    QJsonObject status() const;

    const Config &config() const { return m_config; }
    const State &state() const { return m_state; }
    Library &library() { return m_library; }

    // Seen a change of the background link (public for the tests).
    void backgroundChanged();
    void reloadConfig();

    static bool gamesRunningNow();
    static QString readBackground(const QString &currentDir);

private:
    enum class Step { None, Advance, Force };
    void evaluate(Step step, bool userAsked);
    void play(const QString &id, const Context &ctx, int minutes, const QDateTime &now);
    void putOnScreen(const QString &path);
    void hold(const QString &path, const QDateTime &until, const QString &reason);
    void clearHold();
    void arm(const QDateTime &at);
    void saveState();
    void writeStatus();
    bool usable(const QString &id) const { return m_library.find(id) != nullptr; }
    QJsonObject wallpaperJson(const QString &id) const;
    QJsonObject pathJson(const QString &path) const;
    void loadLocationDefault();
    void previous();

    Paths m_paths;
    Library m_library;
    Thumbnails m_thumbs;
    Config m_config;
    State m_state;
    QFileSystemWatcher m_watcher;
    QTimer m_timer;
    QTimer m_backgroundDebounce;
    QTimer m_configDebounce;
    QLocalServer m_server;
    QString m_lastSeenBackground;
    QString m_lastConfigText;
    bool m_waitingForGame = false;
    QString m_problem;
    QNetworkAccessManager *m_network = nullptr;
};

} // namespace Tides
