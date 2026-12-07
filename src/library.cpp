#include "library.h"

#include "model.h"

#include <QCollator>
#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace Tides {

Library::Library(const QString &themesDir, const QString &currentDir)
    : m_themesDir(themesDir), m_currentDir(currentDir) {}

void Library::scan() {
    m_all.clear();
    m_byId.clear();
    QCollator collator;
    collator.setNumericMode(true);
    QStringList themes = QDir(m_themesDir).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    std::sort(themes.begin(), themes.end(), [&](const QString &a, const QString &b) { return collator.compare(a, b) < 0; });
    // The applied theme first: its wallpapers are the ones most often picked.
    const QString current = currentTheme();
    if (themes.removeOne(current))
        themes.prepend(current);
    for (const QString &theme : themes) {
        QDir dir(m_themesDir + "/" + theme + "/backgrounds");
        QFileInfoList files = dir.entryInfoList(QDir::Files);
        std::sort(files.begin(), files.end(), [&](const QFileInfo &a, const QFileInfo &b) {
            return collator.compare(a.fileName(), b.fileName()) < 0;
        });
        for (const QFileInfo &info : files) {
            if (!isVideoFile(info.fileName()))
                continue;
            Wallpaper w;
            w.theme = theme;
            w.file = info.fileName();
            w.id = theme + "/" + w.file;
            w.path = info.absoluteFilePath();
            w.name = prettyName(w.file);
            w.number = fileNumber(w.file);
            w.size = info.size();
            w.modified = info.lastModified().toMSecsSinceEpoch();
            m_byId.insert(w.id, int(m_all.size()));
            m_all.append(w);
        }
    }
}

QStringList Library::ids() const {
    QStringList out;
    for (const Wallpaper &w : m_all)
        out << w.id;
    return out;
}

const Wallpaper *Library::find(const QString &id) const {
    const auto it = m_byId.constFind(id);
    return it == m_byId.constEnd() ? nullptr : &m_all[*it];
}

const Wallpaper *Library::fromPath(const QString &path) const {
    if (path.isEmpty())
        return nullptr;
    const QFileInfo info(path);
    const QString file = info.fileName();
    const QString dir = QDir::cleanPath(info.absolutePath());
    // A copy in the applied theme belongs to that theme.
    if (dir == QDir::cleanPath(m_currentDir + "/theme/backgrounds"))
        return find(currentTheme() + "/" + file);
    for (const Wallpaper &w : m_all)
        if (w.file == file && QDir::cleanPath(QFileInfo(w.path).absolutePath()) == dir)
            return &w;
    // A symlinked themes folder: compare the real files.
    const QString real = info.canonicalFilePath();
    for (const Wallpaper &w : m_all)
        if (!real.isEmpty() && QFileInfo(w.path).canonicalFilePath() == real)
            return &w;
    return nullptr;
}

QString Library::playPath(const Wallpaper &w) const {
    if (w.theme == currentTheme()) {
        const QString copy = m_currentDir + "/theme/backgrounds/" + w.file;
        if (QFileInfo::exists(copy))
            return copy;
    }
    return w.path;
}

QString Library::currentTheme() const {
    QFile f(m_currentDir + "/theme.name");
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(f.readAll()).trimmed();
}

} // namespace Tides
