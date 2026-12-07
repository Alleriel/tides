#pragma once

#include "library.h"

#include <QObject>
#include <QProcess>
#include <QStringList>

namespace Tides {

// Small stills of each video for the app and the bar card, made one at a
// time at the lowest priority with ffmpegthumbnailer (ffmpeg when it is
// missing) and kept in ~/.cache/tides/thumbs.
class Thumbnails : public QObject {
    Q_OBJECT
public:
    explicit Thumbnails(const QString &directory, QObject *parent = nullptr);
    ~Thumbnails() override;

    static QString pathFor(const QString &directory, const Wallpaper &w);
    QString pathFor(const Wallpaper &w) const { return pathFor(m_directory, w); }
    bool fresh(const Wallpaper &w) const;
    // Queues every wallpaper whose thumbnail is missing or older than it.
    void ensure(const QList<Wallpaper> &all);
    bool busy() const { return m_process.state() != QProcess::NotRunning || !m_queue.isEmpty(); }

signals:
    void ready(const QString &id, const QString &path);
    void idle();

private:
    void startNext();

    QString m_directory;
    QList<Wallpaper> m_queue;
    Wallpaper m_working;
    QString m_tempPath;
    QProcess m_process;
};

} // namespace Tides
