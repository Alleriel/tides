#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

namespace Tides {

// Every moving wallpaper in the Omarchy themes. Still pictures are left out:
// Tides only rotates video wallpapers.
struct Wallpaper {
    QString id;      // "<theme>/<file name>"
    QString theme;
    QString file;    // file name
    QString path;    // in the theme's own folder
    QString name;    // "Napali Sunset"
    QString number;  // "12", "1b", or ""
    qint64 size = 0;
    qint64 modified = 0; // msecs since epoch, for thumbnail freshness
};

class Library {
public:
    // themesDir is ~/.config/omarchy/themes; currentDir is
    // ~/.local/state/omarchy/current (its theme/ is a copy of the applied
    // theme, and its theme.name names it).
    Library(const QString &themesDir, const QString &currentDir);

    void scan();
    const QList<Wallpaper> &all() const { return m_all; }
    QStringList ids() const;
    const Wallpaper *find(const QString &id) const;
    // The library entry a played path belongs to: a file in a theme folder,
    // or its copy in the applied theme.
    const Wallpaper *fromPath(const QString &path) const;
    // What to hand to omarchy-theme-bg-set: the applied theme's copy when
    // this wallpaper belongs to the applied theme (that is where the picker
    // points too), and otherwise the theme folder's file.
    QString playPath(const Wallpaper &w) const;
    QString currentTheme() const;

private:
    QString m_themesDir;
    QString m_currentDir;
    QList<Wallpaper> m_all;
    QHash<QString, int> m_byId;
};

} // namespace Tides
