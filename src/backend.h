#pragma once

#include "library.h"
#include "model.h"
#include "paths.h"
#include "thumbnails.h"

#include <QFileSystemWatcher>
#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

// What the window shows and edits: the wallpapers, the presets (saved to
// config.json as they change, with undo), and the daemon's status, which it
// follows through status.json and talks to over its socket.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList library READ library NOTIFY libraryChanged)
    Q_PROPERTY(QVariantMap wallpapers READ wallpapers NOTIFY libraryChanged)
    Q_PROPERTY(QVariantMap sun READ sun NOTIFY sunChanged)
    Q_PROPERTY(QVariantList presets READ presets NOTIFY configChanged)
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY configChanged)
    Q_PROPERTY(QVariantMap status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool daemonRunning READ daemonRunning NOTIFY statusChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY configChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY configChanged)
    Q_PROPERTY(QString problem READ problem NOTIFY problemChanged)
    Q_PROPERTY(QDateTime now READ now NOTIFY nowChanged)

public:
    explicit Backend(QObject *parent = nullptr);
    // Tests pass their own paths; nothing then touches the real desktop.
    explicit Backend(const Tides::Paths &paths, QObject *parent = nullptr);

    QVariantList library() const { return m_libraryList; }
    QVariantMap wallpapers() const { return m_wallpapers; }
    QVariantMap sun() const;
    QVariantList presets() const;
    QVariantMap settings() const;
    QVariantMap status() const { return m_status; }
    bool daemonRunning() const { return m_daemonRunning; }
    bool canUndo() const { return !m_undo.isEmpty(); }
    bool canRedo() const { return !m_redo.isEmpty(); }
    QString problem() const { return m_problem; }
    QDateTime now() const { return m_now; }

    // Presets.
    Q_INVOKABLE QString createPreset(const QString &name, const QString &icon);
    Q_INVOKABLE QString duplicatePreset(const QString &id);
    Q_INVOKABLE void deletePreset(const QString &id);
    Q_INVOKABLE void renamePreset(const QString &id, const QString &name);
    Q_INVOKABLE void setPresetIcon(const QString &id, const QString &icon);
    Q_INVOKABLE void setShuffle(const QString &id, bool shuffle);
    Q_INVOKABLE void setDefaultMinutes(const QString &id, int minutes);
    Q_INVOKABLE void setSeason(const QString &id, bool seasonal, const QString &start, const QString &end);
    Q_INVOKABLE void movePreset(int from, int to);

    // A preset's lists; slot is 0 all day, 1 sunrise, 2 sunset, 3 night.
    Q_INVOKABLE void addItems(const QString &presetId, int slot, const QStringList &ids);
    Q_INVOKABLE void removeItem(const QString &presetId, int slot, int index);
    Q_INVOKABLE void moveItem(const QString &presetId, int slot, int from, int to);
    Q_INVOKABLE void setItemMinutes(const QString &presetId, int slot, int index, int minutes);
    Q_INVOKABLE void setAllMinutes(const QString &presetId, int slot, int minutes);

    Q_INVOKABLE void setSetting(const QString &key, const QVariant &value);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();

    // The rotation.
    Q_INVOKABLE void next() { send({{"cmd", "next"}}); }
    Q_INVOKABLE void previous() { send({{"cmd", "previous"}}); }
    Q_INVOKABLE void togglePause() { send({{"cmd", "toggle"}}); }
    Q_INVOKABLE void keep(int minutes = 0);
    Q_INVOKABLE void play(const QString &id, int minutes = 0);
    Q_INVOKABLE void release() { send({{"cmd", "release"}}); }
    Q_INVOKABLE void setMode(const QString &mode) { send({{"cmd", "mode"}, {"mode", mode}}); }
    Q_INVOKABLE void startDaemon();

    // Helpers for the window.
    QVariantMap wallpaper(const QString &id) const;
    QVariantMap preset(const QString &id) const;
    Q_INVOKABLE QString seasonLabel(bool seasonal, const QString &start, const QString &end) const;
    Q_INVOKABLE QString clockTime(const QString &isoTime) const;
    Q_INVOKABLE QString minutesLabel(int minutes) const;
    Q_INVOKABLE QString timeLabel(const QString &hhmm) const;

    const Tides::Config &config() const { return m_config; }

signals:
    void libraryChanged();
    void configChanged();
    void statusChanged();
    void problemChanged();
    void nowChanged();
    void sunChanged();

private:
    void init();
    void loadConfig();
    void loadStatus();
    void rescan();
    void edit(const std::function<void(Tides::Config &)> &change);
    void save();
    void send(const QJsonObject &command);
    void setProblem(const QString &problem);
    QVariantMap wallpaperMap(const Tides::Wallpaper &w) const;
    QString formatTime(const QTime &t) const;
    void readClockStyle();

    Tides::Paths m_paths;
    Tides::Library m_library;
    Tides::Thumbnails m_thumbs;
    Tides::Config m_config;
    QString m_lastWritten;
    QList<QJsonObject> m_undo;
    QList<QJsonObject> m_redo;
    QVariantList m_libraryList;
    QVariantMap m_wallpapers;
    QVariantMap m_status;
    bool m_daemonRunning = false;
    QString m_problem;
    QDateTime m_now;
    int m_clock24 = -1; // the bar clock's choice: 1 24-hour, 0 12-hour, -1 the language's
    QFileSystemWatcher m_watcher;
    QTimer m_reload;
    QTimer m_minute;
};
