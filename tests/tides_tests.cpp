#include <QDir>
#include <QFile>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "model.h"
#include "paths.h"
#include "theme.h"
#include "translator.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

// A desktop in a temp folder: one theme with three videos and a still, and
// paths for Tides' own files. No daemon runs, so commands go nowhere.
Tides::Paths fakePaths(const QString &root) {
    Tides::Paths p;
    p.config = root + "/config/tides/config.json";
    p.state = root + "/state/tides/state.json";
    p.status = root + "/state/tides/status.json";
    p.socket = root + "/tides.sock";
    p.thumbs = root + "/thumbs";
    p.themes = root + "/themes";
    p.current = root + "/current";
    p.weather = root + "/weather.json";
    p.shell = root + "/shell.json";
    QDir().mkpath(p.themes + "/reef/backgrounds");
    QDir().mkpath(p.current);
    for (const char *f : {"10-animated-sea-turtle.mp4", "12-animated-cliff-sunset.mp4", "21-animated-aurora.mp4", "09-still.png"})
        write(p.themes + "/reef/backgrounds/" + f, "x");
    write(p.current + "/theme.name", "reef\n");
    return p;
}

} // namespace

class TidesTests : public QObject {
    Q_OBJECT

private slots:
    // The bar's own MouseArea steps its background on a double click. The
    // plugin lays a MouseArea of its own over Omarchy's button to take left
    // clicks and double clicks, and to show the tooltip, since the hover
    // stops there. This is that stacking.
    void barDoubleClickStaysWithTheWaves_data() {
        QTest::addColumn<bool>("withOverlay");
        QTest::newRow("button alone") << false;
        QTest::newRow("with the plugin's overlay") << true;
    }
    void barDoubleClickStaysWithTheWaves() {
        QFETCH(bool, withOverlay);
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData(QByteArray(R"(
import QtQuick
Window {
    width: 200; height: 60; visible: true
    property int barCycles: 0
    property int clicks: 0
    property int opened: 0
    property bool overlay: false
    MouseArea {
        anchors.fill: parent
        onDoubleClicked: barCycles++
        Item {
            x: 80; y: 10; width: 40; height: 40
            MouseArea {
                objectName: "button"
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
                hoverEnabled: true
                onClicked: clicks++
            }
            MouseArea {
                objectName: "overlay"
                anchors.fill: parent
                enabled: overlay
                hoverEnabled: true
                acceptedButtons: Qt.LeftButton
                onClicked: clicks++
                onDoubleClicked: opened++
            }
        }
    }
}
)"), QUrl("qrc:/stacking.qml"));
        QScopedPointer<QObject> object(component.create());
        QVERIFY2(object, qPrintable(component.errorString()));
        auto *window = qobject_cast<QQuickWindow *>(object.data());
        window->setProperty("overlay", withOverlay);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        // Whichever lies on top sees the pointer, and shows the tooltip.
        QTest::mouseMove(window, QPoint(5, 5));
        QTest::mouseMove(window, QPoint(100, 30));
        QTRY_VERIFY(window->findChild<QObject *>(withOverlay ? "overlay" : "button")->property("containsMouse").toBool());
        QTest::mouseClick(window, Qt::LeftButton, {}, QPoint(100, 30));
        QTest::mouseDClick(window, Qt::LeftButton, {}, QPoint(100, 30));
        QTest::qWait(50);
        // Either way the bar must not take it; with the overlay the waves
        // see it as a double click.
        QCOMPARE(window->property("barCycles").toInt(), 0);
        if (withOverlay)
            QCOMPARE(window->property("opened").toInt(), 1);
    }

    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void backendListsOnlyMovingWallpapers() {
        QTemporaryDir dir;
        Backend backend(fakePaths(dir.path()));
        QCOMPARE(backend.library().size(), 3);
        QCOMPARE(backend.library().first().toMap().value("number").toString(), QString("10"));
        QCOMPARE(backend.library().first().toMap().value("name").toString(), QString("Sea Turtle"));
    }

    void backendEditsPresetsAndUndoes() {
        QTemporaryDir dir;
        const Tides::Paths paths = fakePaths(dir.path());
        Backend backend(paths);
        const QString id = backend.createPreset("Winter evenings", "❄️");
        QCOMPARE(id, QString("winter-evenings"));
        backend.addItems(id, Tides::AllDay, {"reef/21-animated-aurora.mp4", "reef/10-animated-sea-turtle.mp4", "reef/nope.mp4"});
        backend.addItems(id, Tides::Sunset, {"reef/12-animated-cliff-sunset.mp4"});
        backend.setItemMinutes(id, Tides::AllDay, 1, 45);
        backend.moveItem(id, Tides::AllDay, 1, 0);
        backend.setSeason(id, true, "thanksgiving+1", "01-06");

        // Saved as it goes, in the file the daemon reads.
        QJsonObject saved;
        QVERIFY(Tides::readJson(paths.config, &saved));
        const Tides::Config config = Tides::Config::fromJson(saved);
        const Tides::Preset *p = config.preset(id);
        QVERIFY(p);
        QCOMPARE(p->lists[Tides::AllDay].size(), 2);
        QCOMPARE(p->lists[Tides::AllDay][0].id, QString("reef/10-animated-sea-turtle.mp4"));
        QCOMPARE(p->lists[Tides::AllDay][0].minutes, 45);
        QCOMPARE(p->lists[Tides::Sunset].size(), 1);
        QCOMPARE(p->seasonStart, QString("thanksgiving+1"));

        // Undo steps back one edit at a time; redo goes forward again.
        backend.deletePreset(id);
        QVERIFY(backend.preset(id).isEmpty());
        backend.undo();
        QCOMPARE(backend.preset(id).value("name").toString(), QString("Winter evenings"));
        backend.redo();
        QVERIFY(backend.preset(id).isEmpty());
        QVERIFY(backend.canUndo());
    }

    void backendNamesTimesKindly() {
        QTemporaryDir dir;
        Backend backend(fakePaths(dir.path()));
        QCOMPARE(backend.minutesLabel(20), QString("20 min"));
        QCOMPARE(backend.minutesLabel(60), QString("1 h"));
        QCOMPARE(backend.minutesLabel(90), QString("1 h 30 min"));
        QCOMPARE(backend.seasonLabel(false, "", ""), QString("Only when chosen"));
        QVERIFY(backend.seasonLabel(true, "12-01", "12-31").contains("–"));
    }

    void restingOnAWallpaperPlaysIt() {
        // A real (tiny) video, so the preview's player has something to open.
        QTemporaryDir dir;
        const Tides::Paths paths = fakePaths(dir.path());
        const QString video = paths.themes + "/reef/backgrounds/10-animated-sea-turtle.mp4";
        QFile::remove(video);
        QCOMPARE(QProcess::execute("ffmpeg", {"-v", "error", "-y", "-f", "lavfi", "-i", "testsrc=size=160x90:rate=10",
                                              "-t", "2", "-pix_fmt", "yuv420p", video}), 0);
        Translator translator(dir.path() + "/language");
        Theme theme(dir.path());
        Backend backend(paths);
        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->setProperty("page", 2);

        QQuickItem *loader = nullptr;
        QQuickItem *grid = item(window->contentItem(), "libraryGrid");
        QVERIFY(grid);
        QTRY_VERIFY((loader = item(grid, "preview")) != nullptr);
        loader->setProperty("active", true);
        QTRY_VERIFY(loader->property("item").value<QQuickItem *>() != nullptr);
        QObject *player = loader->property("item").value<QQuickItem *>()->property("player").value<QObject *>();
        QVERIFY(player);
        // Playing, and without an error.
        QTRY_COMPARE_WITH_TIMEOUT(player->property("playbackState").toInt(), 1, 5000);
        QCOMPARE(player->property("error").toInt(), 0);
        loader->setProperty("active", false);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowLoadsAndAnswersTheKeyboard() {
        // A temp language and theme, so the test never depends on the desktop's.
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend(fakePaths(dir.path()));

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        // No daemon: the window says so, and still lets presets be edited.
        auto *banner = item(window->contentItem(), "notRunningBanner");
        QVERIFY(banner);
        QVERIFY(banner->isVisible());

        // Down opens the first preset; L the library; H back to now.
        QTest::keyClick(window, Qt::Key_Down);
        QCOMPARE(window->property("page").toInt(), 1);
        QCOMPARE(window->property("presetId").toString(), backend.presets().first().toMap().value("id").toString());
        QTest::keyClick(window, Qt::Key_L);
        QCOMPARE(window->property("page").toInt(), 2);
        QTest::keyClick(window, Qt::Key_H);
        QCOMPARE(window->property("page").toInt(), 0);

        // Ctrl+N asks for a name; typing doesn't trigger the single-key shortcuts.
        auto *newDialog = window->findChild<QObject *>("newDialog");
        QVERIFY(newDialog);
        QTest::keyClick(window, Qt::Key_N, Qt::ControlModifier);
        QTRY_VERIFY(newDialog->property("opened").toBool());
        for (const char c : QByteArray("Lanai"))
            QTest::keyClick(window, c);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(!newDialog->property("visible").toBool());
        QCOMPARE(window->property("page").toInt(), 1);
        QCOMPARE(backend.preset("lanai").value("name").toString(), QString("Lanai"));

        // A in a preset opens the picker of wallpapers for its list.
        auto *addDialog = window->findChild<QObject *>("addDialog");
        QVERIFY(addDialog);
        QTest::keyClick(window, Qt::Key_A);
        QTRY_VERIFY(addDialog->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!addDialog->property("visible").toBool());

        auto *help = window->findChild<QObject *>("help");
        QTest::keyClick(window, '?');
        QTRY_VERIFY(help->property("opened").toBool());
        // A Material popup animates out: `opened` drops at once, `visible` after.
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }

    // A tiled window can be much narrower than the minimum it asks for. The
    // "Coming up" cards once took their width from their own grid, which fed
    // back into the grid's size: below about 1200 px the window spun on its
    // layout forever and Hyprland called it not responding.
    void nowPageSettlesAtAnyWidth() {
        QTemporaryDir dir;
        const Tides::Paths paths = fakePaths(dir.path());
        QJsonArray next;
        // One card, as when the hang was seen: it leaves the grid room to grow.
        next.append(QJsonObject{{"id", "reef/21-animated-aurora.mp4"}, {"at", "2026-12-07T20:37:30"}});
        QDir().mkpath(QFileInfo(paths.status).absolutePath());
        QVERIFY(write(paths.status, QJsonDocument(QJsonObject{
            {"state", "playing"}, {"mode", "auto"}, {"next", next},
            {"current", QJsonObject{{"id", "reef/10-animated-sea-turtle.mp4"}, {"startedAt", "2026-12-07T19:30:00"}, {"endsAt", "2026-12-07T19:50:00"}}},
            {"showing", QJsonObject{{"id", "reef/10-animated-sea-turtle.mp4"}}}}).toJson()));

        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend(paths);

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->setMinimumSize(QSize(0, 0)); // as a tiling compositor would
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *grid = item(window->contentItem(), "upNextGrid");
        QVERIFY(grid);
        QTRY_VERIFY(grid->isVisible());

        for (const int width : {1600, 1200, 1100, 1000, 900, 760, 700, 600}) {
            window->resize(width, 820);
            // A layout loop keeps the event loop from ever coming back here.
            QElapsedTimer settled;
            settled.start();
            QTest::qWait(150);
            QVERIFY2(settled.elapsed() < 3000, qPrintable(QString("stuck at %1 px").arg(width)));
            // Nothing runs off the right edge.
            for (const char *name : {"upNextGrid", "keepButton", "heroThumb"}) {
                auto *it = item(window->contentItem(), name);
                QVERIFY(it);
                const qreal right = it->mapToItem(window->contentItem(), QPointF(it->width(), 0)).x();
                QVERIFY2(right <= width + 0.5, qPrintable(QString("%1 ends at %2 in %3 px").arg(name).arg(right).arg(width)));
            }
        }
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(TidesTests)
#include "tides_tests.moc"
