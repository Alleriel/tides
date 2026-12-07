#include "client.h"

#include "engine.h"
#include "library.h"
#include "paths.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalSocket>
#include <QDeadlineTimer>
#include <QFile>
#include <QRegularExpression>
#include <QTextStream>

namespace Tides {

QJsonObject sendCommand(const QString &socketPath, const QJsonObject &command, QString *error, int timeoutMs) {
    QLocalSocket socket;
    socket.connectToServer(socketPath);
    if (!socket.waitForConnected(timeoutMs)) {
        if (error)
            *error = "Tides isn't running (start it with: systemctl --user start tides)";
        return {};
    }
    socket.write(QJsonDocument(command).toJson(QJsonDocument::Compact) + "\n");
    socket.flush();
    QByteArray reply;
    QDeadlineTimer deadline(timeoutMs);
    while (!reply.contains('\n') && !deadline.hasExpired()) {
        if (!socket.waitForReadyRead(int(std::max<qint64>(1, deadline.remainingTime()))))
            break;
        reply += socket.readAll();
    }
    const QJsonObject o = QJsonDocument::fromJson(reply).object();
    if (o.isEmpty() && error)
        *error = "Tides didn't answer";
    return o;
}

namespace {

void usage(QTextStream &out) {
    out << "Tides — rotates your moving wallpapers by season and time of day.\n\n"
           "Usage: tides [command]\n\n"
           "  open                 Open the Tides window (the default)\n"
           "  status [--json]      What is playing and what comes next\n"
           "  next                 Next wallpaper now\n"
           "  previous             Back to the one before\n"
           "  pause | resume       Stop or restart the rotation\n"
           "  toggle               Pause, or resume when paused or holding\n"
           "  keep [minutes]       Keep what is showing (default: the hold time in settings)\n"
           "  play <wallpaper> [minutes]\n"
           "                       Show one now and keep it; by number (26), file or id\n"
           "  release              End a hold and go back to the rotation\n"
           "  mode <auto|preset>   Follow the seasons, or play one preset\n"
           "  list [--json]        The moving wallpapers Tides knows\n"
           "  daemon               Run the rotation (systemd starts this)\n"
           "  --help, --version\n";
}

QString clockTime(const QString &isoTime) {
    const QDateTime t = QDateTime::fromString(isoTime, Qt::ISODate).toLocalTime();
    return t.isValid() ? t.toString("HH:mm") : QString();
}

QString label(const QJsonObject &w) {
    const QString number = w.value("number").toString();
    return number.isEmpty() ? w.value("name").toString() : "#" + number + " " + w.value("name").toString();
}

void printStatus(QTextStream &out, const QJsonObject &s) {
    const QString state = s.value("state").toString();
    const QJsonObject preset = s.value("preset").toObject();
    const QJsonObject showing = s.value("showing").toObject();
    out << "Showing:  " << label(showing) << "\n";
    out << "Preset:   " << preset.value("icon").toString() << " " << preset.value("name").toString()
        << (s.value("mode").toString() == "auto" ? " (by season)" : "") << " · " << s.value("timeSlot").toString() << "\n";
    if (state == "holding")
        out << "Holding until " << clockTime(s.value("hold").toObject().value("until").toString()) << "\n";
    else if (state == "still")
        out << "A still picture is up: the rotation waits for a moving one (or `tides resume`)\n";
    else if (state == "paused")
        out << "Paused\n";
    else if (state == "gaming")
        out << "Waiting for the game to close\n";
    else if (state == "empty")
        out << "This preset has nothing to play at this time of day\n";
    else
        out << "Next at " << clockTime(s.value("current").toObject().value("endsAt").toString()) << "\n";
    const QJsonArray next = s.value("next").toArray();
    for (const QJsonValue &n : next) {
        const QString at = n.toObject().value("at").toString();
        out << "  " << (at.isEmpty() ? QString("later") : clockTime(at)) << "  " << label(n.toObject()) << "\n";
    }
    for (const QJsonValue &n : s.value("later").toArray())
        out << "  next round  " << label(n.toObject()) << "\n";
    const QJsonObject sun = s.value("sun").toObject();
    out << "Sun:      up " << clockTime(sun.value("sunrise").toString()) << ", down "
        << clockTime(sun.value("sunset").toString()) << "\n";
}

} // namespace

int runCli(const QStringList &argsIn) {
    QTextStream out(stdout);
    QTextStream err(stderr);
    QStringList args = argsIn;
    const bool json = args.removeAll("--json") > 0;
    const QString cmd = args.value(0);
    const Paths paths = Paths::standard();

    if (cmd == "--help" || cmd == "-h" || cmd == "help") {
        usage(out);
        return 0;
    }
    if (cmd == "--version") {
        out << "tides " << QCoreApplication::applicationVersion() << "\n";
        return 0;
    }
    if (cmd == "daemon") {
        Engine *engine = new Engine(paths, QCoreApplication::instance());
        if (qEnvironmentVariableIsSet("TIDES_DRY_RUN")) {
            // Repoints the (sandboxed) link instead of changing the desktop.
            const QString link = paths.current + "/background";
            engine->applier = [link](const QString &path) {
                QTextStream(stderr) << QDateTime::currentDateTime().toString("HH:mm:ss") << " would show " << path << "\n";
                QFile::remove(link);
                QFile::link(path, link);
            };
        }
        QString error;
        if (!engine->start(&error)) {
            err << error << "\n";
            return 1;
        }
        return QCoreApplication::exec();
    }
    if (cmd == "list") {
        Library library(paths.themes, paths.current);
        library.scan();
        QJsonArray a;
        for (const Wallpaper &w : library.all()) {
            if (json)
                a.append(QJsonObject{{"id", w.id}, {"name", w.name}, {"number", w.number}, {"path", w.path}});
            else
                out << (w.number.isEmpty() ? QString("   ") : w.number.rightJustified(3)) << "  " << w.name << "  ("
                    << w.id << ")\n";
        }
        if (json)
            out << QJsonDocument(a).toJson(QJsonDocument::Indented);
        return 0;
    }

    QJsonObject command{{"cmd", cmd}};
    if (cmd == "keep" && args.size() > 1)
        command.insert("minutes", args[1].toInt());
    if (cmd == "mode") {
        if (args.size() < 2) {
            err << "Usage: tides mode <auto|preset id>\n";
            return 1;
        }
        command.insert("mode", args[1]);
    }
    if (cmd == "play") {
        if (args.size() < 2) {
            err << "Usage: tides play <number|file|id> [minutes]\n";
            return 1;
        }
        Library library(paths.themes, paths.current);
        library.scan();
        const QString want = args[1];
        QString id;
        // The applied theme's wallpapers come first, so a number means one of those.
        for (const Wallpaper &w : library.all())
            if (w.id == want || w.file == want || w.path == want || w.number == want.toLower().remove('#').remove(QRegularExpression("^0+(?=\\d)"))) {
                id = w.id;
                break;
            }
        if (id.isEmpty())
            for (const Wallpaper &w : library.all())
                if (w.name.contains(want, Qt::CaseInsensitive)) {
                    id = w.id;
                    break;
                }
        if (id.isEmpty()) {
            err << "No moving wallpaper matches \"" << want << "\" (see: tides list)\n";
            return 1;
        }
        command.insert("id", id);
        if (args.size() > 2)
            command.insert("minutes", args[2].toInt());
    }
    if (cmd.isEmpty()) {
        usage(err);
        return 1;
    }

    QString error;
    const QJsonObject reply = sendCommand(paths.socket, command, &error);
    if (reply.isEmpty()) {
        err << error << "\n";
        return 1;
    }
    if (!reply.value("ok").toBool()) {
        err << reply.value("error").toString() << "\n";
        return 1;
    }
    const QJsonObject s = reply.value("status").toObject();
    if (json)
        out << QJsonDocument(s).toJson(QJsonDocument::Indented);
    else
        printStatus(out, s);
    return 0;
}

} // namespace Tides
