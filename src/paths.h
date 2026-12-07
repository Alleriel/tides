#pragma once

#include <QDir>
#include <QString>

namespace Tides {

// Where everything lives. TIDES_ROOT moves the lot under one folder, which
// is how the tests (and a dry run) keep away from the real desktop.
struct Paths {
    QString config;      // ~/.config/tides/config.json        (the app writes it)
    QString state;       // ~/.local/state/tides/state.json     (the daemon writes it)
    QString status;      // ~/.local/state/tides/status.json    (the daemon writes it; the bar reads it)
    QString socket;      // $XDG_RUNTIME_DIR/tides.sock
    QString thumbs;      // ~/.cache/tides/thumbs
    QString themes;      // ~/.config/omarchy/themes
    QString current;     // ~/.local/state/omarchy/current
    QString weather;     // ~/.local/state/omarchy/settings/weather.json
    QString shell;       // ~/.config/omarchy/shell.json (the bar clock's format)

    static Paths standard() {
        const QString root = qEnvironmentVariable("TIDES_ROOT");
        const QString home = root.isEmpty() ? QDir::homePath() : root;
        QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
        if (!root.isEmpty() || runtime.isEmpty())
            runtime = root.isEmpty() ? QDir::tempPath() : root;
        Paths p;
        p.config = home + "/.config/tides/config.json";
        p.state = home + "/.local/state/tides/state.json";
        p.status = home + "/.local/state/tides/status.json";
        p.socket = runtime + "/tides.sock";
        p.thumbs = home + "/.cache/tides/thumbs";
        p.themes = home + "/.config/omarchy/themes";
        p.current = home + "/.local/state/omarchy/current";
        p.weather = home + "/.local/state/omarchy/settings/weather.json";
        p.shell = home + "/.config/omarchy/shell.json";
        return p;
    }
};

} // namespace Tides
