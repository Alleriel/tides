#include "thumbnails.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

namespace Tides {

Thumbnails::Thumbnails(const QString &directory, QObject *parent) : QObject(parent), m_directory(directory) {
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        const QString target = pathFor(m_working);
        if (status == QProcess::NormalExit && code == 0 && QFileInfo(m_tempPath).size() > 0) {
            QFile::remove(target);
            if (QFile::rename(m_tempPath, target))
                emit ready(m_working.id, target);
        }
        QFile::remove(m_tempPath);
        startNext();
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            QFile::remove(m_tempPath);
            startNext();
        }
    });
}

Thumbnails::~Thumbnails() {
    if (m_process.state() != QProcess::NotRunning) {
        m_process.disconnect(this);
        m_process.kill();
        m_process.waitForFinished(1000);
        QFile::remove(m_tempPath);
    }
}

QString Thumbnails::pathFor(const QString &directory, const Wallpaper &w) {
    return directory + "/" + w.theme + "__" + QFileInfo(w.file).completeBaseName() + ".jpg";
}

bool Thumbnails::fresh(const Wallpaper &w) const {
    const QFileInfo info(pathFor(w));
    return info.exists() && info.size() > 0 && info.lastModified().toMSecsSinceEpoch() >= w.modified;
}

void Thumbnails::ensure(const QList<Wallpaper> &all) {
    for (const Wallpaper &w : all) {
        if (fresh(w))
            continue;
        bool queued = m_working.id == w.id && m_process.state() != QProcess::NotRunning;
        for (const Wallpaper &q : m_queue)
            queued = queued || q.id == w.id;
        if (!queued)
            m_queue.append(w);
    }
    if (m_process.state() == QProcess::NotRunning)
        startNext();
}

void Thumbnails::startNext() {
    if (m_queue.isEmpty()) {
        emit idle();
        return;
    }
    m_working = m_queue.takeFirst();
    QDir().mkpath(m_directory);
    m_tempPath = pathFor(m_working) + ".part.jpg";
    // nice 19 keeps a game or a render smooth while these are made.
    QStringList args{"-n", "19"};
    if (!QStandardPaths::findExecutable("ffmpegthumbnailer").isEmpty())
        args << "ffmpegthumbnailer" << "-i" << m_working.path << "-o" << m_tempPath << "-s" << "480"
             << "-t" << "25%" << "-q" << "8" << "-c" << "jpeg";
    else
        args << "ffmpeg" << "-v" << "error" << "-y" << "-ss" << "8" << "-i" << m_working.path << "-frames:v"
             << "1" << "-vf" << "scale=480:-2" << m_tempPath;
    m_process.start("nice", args);
}

} // namespace Tides
