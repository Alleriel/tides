#pragma once

#include <QJsonObject>
#include <QString>

namespace Tides {

// Sends one command to the running daemon and waits briefly for its answer.
// For the command line only: the app talks to the daemon asynchronously.
QJsonObject sendCommand(const QString &socketPath, const QJsonObject &command, QString *error, int timeoutMs = 3000);

// The command-line interface; returns the exit code.
int runCli(const QStringList &args);

} // namespace Tides
