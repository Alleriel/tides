// The rotation's rules and the daemon, against a made-up desktop in a temp
// folder: fake themes, a background link the fake applier repoints the way
// the shell does, and a clock the tests move.

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QtTest>

#include "engine.h"
#include "model.h"
#include "schedule.h"
#include "sun.h"

using namespace Tides;

namespace {

void touch(const QString &path) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("x");
}

QDateTime at(int y, int mo, int d, int h, int mi) { return QDateTime(QDate(y, mo, d), QTime(h, mi)); }

// A home with two themes: "reef" (videos 10..14 and a still) and "rain".
struct FakeDesktop {
    QTemporaryDir dir;
    Paths paths;
    QDateTime now;
    bool gaming = false;
    QStringList applied;
    Engine *engine = nullptr;

    FakeDesktop() {
        paths.config = dir.path() + "/config/tides/config.json";
        paths.state = dir.path() + "/state/tides/state.json";
        paths.status = dir.path() + "/state/tides/status.json";
        paths.socket = dir.path() + "/tides.sock";
        paths.thumbs = dir.path() + "/cache/thumbs";
        paths.themes = dir.path() + "/themes";
        paths.current = dir.path() + "/current";
        paths.weather = dir.path() + "/weather.json";
        for (const char *f : {"10-animated-sea-turtle.mp4", "11-animated-beach.mp4", "12-animated-cliff-sunset.mp4",
                              "13-animated-mountain-sunrise.mp4", "14-animated-starry-night.mp4", "09-still.png"}) {
            touch(paths.themes + "/reef/backgrounds/" + f);
            touch(paths.current + "/theme/backgrounds/" + f);
        }
        touch(paths.themes + "/rain/backgrounds/01-cottage-rain.mp4");
        QFile name(paths.current + "/theme.name");
        QVERIFY(name.open(QIODevice::WriteOnly));
        name.write("reef\n");
        name.close();
        // Berlin, in a known config: Beach all day with its own sunset and
        // night lists, and a short Christmas season.
        Config c;
        c.settings.latitude = 52.52;
        c.settings.longitude = 13.40;
        c.settings.locationSet = true;
        Preset beach;
        beach.id = "beach";
        beach.name = "Beach";
        beach.lists[AllDay] = {{"reef/10-animated-sea-turtle.mp4", 20}, {"reef/11-animated-beach.mp4", 30}};
        beach.lists[Sunset] = {{"reef/12-animated-cliff-sunset.mp4", 15}};
        beach.lists[Night] = {{"reef/14-animated-starry-night.mp4", 45}};
        c.presets << beach;
        Preset rain;
        rain.id = "rain";
        rain.name = "Rain";
        rain.seasonal = true;
        rain.seasonStart = "12-01";
        rain.seasonEnd = "12-03";
        rain.lists[AllDay] = {{"rain/01-cottage-rain.mp4", 10}};
        c.presets << rain;
        QVERIFY(writeJson(paths.config, c.toJson()));
        setBackground(paths.current + "/theme/backgrounds/10-animated-sea-turtle.mp4");
        now = at(2026, 7, 1, 12, 0);
    }
    ~FakeDesktop() { delete engine; }

    void setBackground(const QString &path) {
        QFile::remove(paths.current + "/background");
        QVERIFY(QFile::link(path, paths.current + "/background"));
    }
    QString background() const { return QFileInfo(paths.current + "/background").symLinkTarget(); }

    Engine *start() {
        engine = new Engine(paths);
        engine->clock = [this] { return now; };
        engine->gameRunning = [this] { return gaming; };
        engine->fetchLocation = false;
        engine->applier = [this](const QString &path) {
            applied << QFileInfo(path).fileName();
            setBackground(path);
        };
        engine->shuffler = [](QStringList &) {};
        QString error;
        if (!engine->start(&error))
            qWarning() << error;
        return engine;
    }
    void advance(int minutes) {
        now = now.addSecs(60 * minutes);
        engine->evaluate();
    }
    // A pick in the background picker: the link moves under the daemon.
    void pick(const QString &file) {
        setBackground(paths.current + "/theme/backgrounds/" + file);
        engine->backgroundChanged();
    }
    QString showing() const { return engine->status().value("showing").toObject().value("file").toString(); }
};

} // namespace

class EngineTests : public QObject {
    Q_OBJECT

private slots:
    void thanksgivingIsTheFourthThursday() {
        QCOMPARE(thanksgiving(2026), QDate(2026, 11, 26));
        QCOMPARE(thanksgiving(2027), QDate(2027, 11, 25));
        QCOMPARE(seasonDate("thanksgiving+1", 2026), QDate(2026, 11, 27));
        QCOMPARE(seasonDate("12-24", 2026), QDate(2026, 12, 24));
        QCOMPARE(seasonDate("02-29", 2027), QDate(2027, 2, 28));
        QVERIFY(!seasonDate("soon", 2026).isValid());
    }

    void namesKeepTheirHawaiianSpelling() {
        QCOMPARE(prettyName("12-animated-napali-sunset.mp4"), QString("Nā Pali Sunset"));
        QCOMPARE(prettyName("06-mokolii-at-dawn.mp4"), QString("Mokoliʻi At Dawn"));
        QCOMPARE(prettyName("28-animated-snowy-cabin.mp4"), QString("Snowy Cabin"));
        QCOMPARE(fileNumber("01b-fish-slow.mp4"), QString("1b"));
        QCOMPARE(fileNumber("cottage.mp4"), QString());
    }

    void seasonsWrapOverNewYear() {
        QVERIFY(inSeason("thanksgiving+1", "01-06", QDate(2026, 12, 7)));
        QVERIFY(inSeason("thanksgiving+1", "01-06", QDate(2027, 1, 6)));
        QVERIFY(!inSeason("thanksgiving+1", "01-06", QDate(2027, 1, 7)));
        QVERIFY(!inSeason("thanksgiving+1", "01-06", QDate(2026, 11, 26)));
        QVERIFY(inSeason("11-01", "thanksgiving", QDate(2026, 11, 26)));
    }

    void defaultSeasonsPickTheRightPreset() {
        const QStringList ids{"reef/10-animated-sea-turtle.mp4", "reef/24-animated-snowy-village.mp4",
                              "reef/09-still.png", "rain/01-animated-rain.mp4"};
        Config c = Config::defaults(ids);
        // Every moving wallpaper plays every day; a still never rotates.
        QCOMPARE(c.preset("every-day")->lists[AllDay].size(), 3);
        QCOMPARE(c.settings.fallbackPreset, QString("every-day"));
        // The seasons start empty and are passed over until they hold something.
        QCOMPARE(seasonalPreset(c, QDate(2026, 12, 7)), QString("every-day"));
        c.preset("christmas")->lists[AllDay] = {{"reef/24-animated-snowy-village.mp4", 20}};
        c.preset("thanksgiving")->lists[Sunset] = {{"reef/10-animated-sea-turtle.mp4", 20}};
        c.preset("fall")->lists[AllDay] = {{"reef/10-animated-sea-turtle.mp4", 20}};
        QCOMPARE(seasonalPreset(c, QDate(2026, 12, 7)), QString("christmas"));
        QCOMPARE(seasonalPreset(c, QDate(2027, 1, 2)), QString("christmas"));
        QCOMPARE(seasonalPreset(c, QDate(2026, 11, 26)), QString("thanksgiving"));
        QCOMPARE(seasonalPreset(c, QDate(2026, 11, 27)), QString("christmas"));
        QCOMPARE(seasonalPreset(c, QDate(2026, 10, 5)), QString("fall"));
        QCOMPARE(seasonalPreset(c, QDate(2026, 7, 1)), QString("every-day"));
    }

    void theShorterSeasonWins() {
        Config c;
        Preset winter;
        winter.id = "winter";
        winter.seasonal = true;
        winter.seasonStart = "12-01";
        winter.seasonEnd = "02-28";
        Preset eve;
        eve.id = "eve";
        eve.seasonal = true;
        eve.seasonStart = "12-24";
        eve.seasonEnd = "12-26";
        winter.lists[AllDay] = eve.lists[AllDay] = {{"reef/11-animated-beach.mp4", 20}};
        c.presets << winter << eve;
        QCOMPARE(seasonalPreset(c, QDate(2026, 12, 25)), QString("eve"));
        QCOMPARE(seasonalPreset(c, QDate(2026, 12, 27)), QString("winter"));
        QCOMPARE(seasonalPreset(c, QDate(2027, 2, 1)), QString("winter"));
    }

    void sunTimesMatchTheAlmanac() {
        // Berlin: 21 June 2026, sunrise 04:43, sunset 21:33 (CEST);
        // 21 December 2026, 08:15 and 15:54 (CET). Within three minutes.
        const SunTimes june = sunTimes(QDate(2026, 6, 21), 52.52, 13.40);
        QVERIFY(qAbs(june.sunrise.secsTo(at(2026, 6, 21, 4, 43))) < 180);
        QVERIFY(qAbs(june.sunset.secsTo(at(2026, 6, 21, 21, 33))) < 180);
        const SunTimes dec = sunTimes(QDate(2026, 12, 21), 52.52, 13.40);
        QVERIFY(qAbs(dec.sunrise.secsTo(at(2026, 12, 21, 8, 15))) < 180);
        QVERIFY(qAbs(dec.sunset.secsTo(at(2026, 12, 21, 15, 54))) < 180);
        // Tromsø in December: the sun stays down.
        QVERIFY(sunTimes(QDate(2026, 12, 21), 69.65, 18.96).polarNight);
        QVERIFY(sunTimes(QDate(2026, 6, 21), 69.65, 18.96).polarDay);
    }

    void thePartsOfTheDayFollowTheSun() {
        Settings s;
        s.latitude = 52.52;
        s.longitude = 13.40;
        // 21 December: sunrise 08:15 -> sunrise list 07:45..09:15, sunset
        // 15:54 -> 14:54..16:24, night from 22:00.
        QCOMPARE(slotAt(s, at(2026, 12, 21, 3, 0)).slot, int(Night));
        QCOMPARE(slotAt(s, at(2026, 12, 21, 8, 0)).slot, int(Sunrise));
        QCOMPARE(slotAt(s, at(2026, 12, 21, 12, 0)).slot, int(AllDay));
        QCOMPARE(slotAt(s, at(2026, 12, 21, 15, 30)).slot, int(Sunset));
        QCOMPARE(slotAt(s, at(2026, 12, 21, 19, 0)).slot, int(AllDay));
        QCOMPARE(slotAt(s, at(2026, 12, 21, 23, 0)).slot, int(Night));
        const SlotNow noon = slotAt(s, at(2026, 12, 21, 12, 0));
        QVERIFY(qAbs(noon.until.secsTo(at(2026, 12, 21, 14, 54))) < 180);
        // In June the sun sets at 21:33, so night waits for sunset + 30.
        const SlotNow late = slotAt(s, at(2026, 6, 21, 21, 50));
        QCOMPARE(late.slot, int(Sunset));
        QVERIFY(qAbs(late.until.secsTo(at(2026, 6, 21, 22, 3))) < 180);

        const QList<Interval> day = dayIntervals(s, QDate(2026, 12, 21));
        QCOMPARE(day.first().slot, int(Night));
        QCOMPARE(day.first().start, at(2026, 12, 21, 0, 0));
        QCOMPARE(day.last().end, at(2026, 12, 22, 0, 0));
        QCOMPARE(day.size(), 6);
    }

    void inOrderCarriesOnAndSkipsWhatIsGone() {
        const QList<Item> items{{"a", 5}, {"b", 5}, {"c", 5}};
        auto all = [](const QString &) { return true; };
        auto noB = [](const QString &id) { return id != "b"; };
        QCOMPARE(nextId(items, "a", false, nullptr, "a", all, nullptr), QString("b"));
        QCOMPARE(nextId(items, "c", false, nullptr, "c", all, nullptr), QString("a"));
        QCOMPARE(nextId(items, "a", false, nullptr, "a", noB, nullptr), QString("c"));
        QCOMPARE(nextId(items, "gone", false, nullptr, "", all, nullptr), QString("a"));
        QCOMPARE(upcoming(items, "b", false, {}, all, 5), QStringList({"c", "a"}));
    }

    void shuffleDealsEveryOneBeforeRepeating() {
        const QList<Item> items{{"a", 5}, {"b", 5}, {"c", 5}, {"d", 5}};
        auto all = [](const QString &) { return true; };
        auto reverse = [](QStringList &l) { std::reverse(l.begin(), l.end()); };
        QStringList bag;
        QString last = "a";
        QStringList dealt;
        for (int i = 0; i < 8; ++i) {
            const QString id = nextId(items, last, true, &bag, last, all, reverse);
            QVERIFY2(id != last, "never the same one twice in a row");
            dealt << id;
            last = id;
        }
        QCOMPARE(QSet<QString>(dealt.begin(), dealt.begin() + 4).size(), 4);
    }

    void startCarriesOnWithWhatIsShowing() {
        FakeDesktop d;
        d.start();
        QVERIFY(d.applied.isEmpty());
        QCOMPARE(d.engine->state().currentId, QString("reef/10-animated-sea-turtle.mp4"));
        QCOMPARE(d.engine->status().value("state").toString(), QString("playing"));
        // 20 minutes for 10, then 11 for its 30, then 10 again.
        d.advance(19);
        QVERIFY(d.applied.isEmpty());
        d.advance(1);
        QCOMPARE(d.applied, QStringList({"11-animated-beach.mp4"}));
        d.advance(29);
        QCOMPARE(d.applied.size(), 1);
        d.advance(1);
        QCOMPARE(d.applied.last(), QString("10-animated-sea-turtle.mp4"));
        // It plays the applied theme's copy, as the picker does.
        QVERIFY(d.background().startsWith(d.paths.current + "/theme/backgrounds/"));
    }

    void aWallpaperPickedByHandStaysAnHour() {
        FakeDesktop d;
        d.start();
        d.advance(5);
        d.pick("13-animated-mountain-sunrise.mp4");
        QCOMPARE(d.engine->status().value("state").toString(), QString("holding"));
        QCOMPARE(d.showing(), QString("13-animated-mountain-sunrise.mp4"));
        d.advance(59);
        QVERIFY(d.applied.isEmpty());
        d.advance(1);
        QCOMPARE(d.engine->status().value("state").toString(), QString("playing"));
        QCOMPARE(d.applied, QStringList({"11-animated-beach.mp4"}));
    }

    void aStillPictureWaitsUntilAMovingOneComesBack() {
        FakeDesktop d;
        d.start();
        d.pick("09-still.png");
        QCOMPARE(d.engine->status().value("state").toString(), QString("still"));
        d.advance(24 * 60);
        QVERIFY(d.applied.isEmpty());
        // Picking a moving one starts the usual hour.
        d.pick("12-animated-cliff-sunset.mp4");
        QCOMPARE(d.engine->status().value("state").toString(), QString("holding"));
        d.advance(61);
        QCOMPARE(d.engine->status().value("state").toString(), QString("playing"));
        QCOMPARE(d.applied.size(), 1);
    }

    void keepHoldsAndKeepsLonger() {
        FakeDesktop d;
        d.start();
        d.engine->handle({{"cmd", "keep"}});
        QCOMPARE(d.engine->state().holdUntil, d.now.addSecs(3600));
        d.engine->handle({{"cmd", "keep"}, {"minutes", 30}});
        QCOMPARE(d.engine->state().holdUntil, d.now.addSecs(5400));
        d.engine->handle({{"cmd", "release"}});
        QCOMPARE(d.engine->status().value("state").toString(), QString("playing"));
        QCOMPARE(d.applied, QStringList({"11-animated-beach.mp4"}));
    }

    void playShowsOneNowThenGoesBack() {
        FakeDesktop d;
        d.start();
        const QJsonObject reply = d.engine->handle({{"cmd", "play"}, {"id", "rain/01-cottage-rain.mp4"}});
        QVERIFY(reply.value("ok").toBool());
        // Another theme's wallpaper plays from that theme's folder.
        QCOMPARE(d.background(), d.paths.themes + "/rain/backgrounds/01-cottage-rain.mp4");
        // Its own change of the link isn't mistaken for a pick.
        d.engine->backgroundChanged();
        QCOMPARE(d.engine->state().holdReason, QString("kept"));
        d.advance(60);
        QCOMPARE(d.engine->status().value("state").toString(), QString("playing"));
        QCOMPARE(d.applied.last(), QString("11-animated-beach.mp4"));
    }

    void gamesPutChangesOff() {
        FakeDesktop d;
        d.start();
        d.gaming = true;
        d.advance(25);
        QVERIFY(d.applied.isEmpty());
        QCOMPARE(d.engine->status().value("state").toString(), QString("gaming"));
        // Asking for it still works.
        d.engine->handle({{"cmd", "next"}});
        QCOMPARE(d.applied.size(), 1);
        d.gaming = false;
        d.advance(31);
        QCOMPARE(d.applied.size(), 2);
    }

    void sunsetAndNightHaveTheirOwnLists() {
        FakeDesktop d;
        d.now = at(2026, 12, 21, 12, 0);
        d.start();
        d.now = at(2026, 12, 21, 15, 0);
        d.engine->evaluate();
        QCOMPARE(d.applied.last(), QString("12-animated-cliff-sunset.mp4"));
        QCOMPARE(d.engine->status().value("slot").toString(), QString("sunset"));
        // One sunset wallpaper: it plays again for the rest of sunset.
        d.advance(15);
        QCOMPARE(d.showing(), QString("12-animated-cliff-sunset.mp4"));
        // After sunset the day list carries on where it left off.
        d.now = at(2026, 12, 21, 16, 30);
        d.engine->evaluate();
        QCOMPARE(d.applied.last(), QString("11-animated-beach.mp4"));
        d.now = at(2026, 12, 21, 22, 1);
        d.engine->evaluate();
        QCOMPARE(d.applied.last(), QString("14-animated-starry-night.mp4"));
    }

    void aPresetCanBorrowTheTimesOfDay() {
        FakeDesktop d;
        QJsonObject o;
        QVERIFY(readJson(d.paths.config, &o));
        Config c = Config::fromJson(o);
        c.settings.borrowTimesFrom = "beach";
        QVERIFY(writeJson(d.paths.config, c.toJson()));
        // Rain has no sunset list: at sunset it borrows Beach's.
        d.now = at(2026, 12, 2, 12, 0);
        d.setBackground(d.paths.themes + "/rain/backgrounds/01-cottage-rain.mp4");
        d.start();
        QCOMPARE(d.engine->status().value("preset").toObject().value("id").toString(), QString("rain"));
        d.now = at(2026, 12, 2, 15, 30);
        d.engine->evaluate();
        QCOMPARE(d.applied.last(), QString("12-animated-cliff-sunset.mp4"));
        QCOMPARE(d.engine->status().value("borrowedFrom").toObject().value("id").toString(), QString("beach"));
        // Off again: it keeps to its own day list.
        c.settings.borrowTimesFrom.clear();
        QVERIFY(writeJson(d.paths.config, c.toJson()));
        d.engine->reloadConfig();
        QCOMPARE(d.applied.last(), QString("01-cottage-rain.mp4"));
    }

    void theSeasonsChangeThePreset() {
        FakeDesktop d;
        d.now = at(2026, 12, 1, 12, 0);
        d.start();
        // Not in the season's list on the first start: taken as picked.
        QCOMPARE(d.engine->status().value("state").toString(), QString("holding"));
        d.advance(60);
        QCOMPARE(d.applied.last(), QString("01-cottage-rain.mp4"));
        QCOMPARE(d.engine->status().value("preset").toObject().value("id").toString(), QString("rain"));
        // Choosing a preset by hand overrides the season.
        d.engine->handle({{"cmd", "mode"}, {"mode", "beach"}});
        QCOMPARE(d.applied.last(), QString("10-animated-sea-turtle.mp4"));
        d.engine->handle({{"cmd", "mode"}, {"mode", "auto"}});
        QCOMPARE(d.applied.last(), QString("01-cottage-rain.mp4"));
        QVERIFY(!d.engine->handle({{"cmd", "mode"}, {"mode", "nope"}}).value("ok").toBool());
    }

    void pauseStopsTheRotation() {
        FakeDesktop d;
        d.start();
        d.engine->handle({{"cmd", "pause"}});
        d.advance(120);
        QVERIFY(d.applied.isEmpty());
        QCOMPARE(d.engine->status().value("state").toString(), QString("paused"));
        // Resuming gives what is up its full time again.
        d.engine->handle({{"cmd", "resume"}});
        d.advance(19);
        QVERIFY(d.applied.isEmpty());
        d.advance(1);
        QCOMPARE(d.applied.size(), 1);
    }

    void previousGoesBack() {
        FakeDesktop d;
        d.start();
        d.advance(20);
        QCOMPARE(d.applied.last(), QString("11-animated-beach.mp4"));
        d.engine->handle({{"cmd", "previous"}});
        QCOMPARE(d.applied.last(), QString("10-animated-sea-turtle.mp4"));
        QCOMPARE(d.engine->status().value("state").toString(), QString("playing"));
    }

    void editsToTheConfigApplyAtOnce() {
        FakeDesktop d;
        d.start();
        QJsonObject o;
        QVERIFY(readJson(d.paths.config, &o));
        Config c = Config::fromJson(o);
        // Take the playing one out of the list: the next one comes up.
        c.preset("beach")->lists[AllDay].removeFirst();
        QVERIFY(writeJson(d.paths.config, c.toJson()));
        d.engine->reloadConfig();
        QCOMPARE(d.applied, QStringList({"11-animated-beach.mp4"}));
    }

    void aChangeWhileAwayCountsAsAPick() {
        FakeDesktop d;
        d.start();
        delete d.engine;
        d.engine = nullptr;
        d.setBackground(d.paths.current + "/theme/backgrounds/13-animated-mountain-sunrise.mp4");
        d.start();
        QCOMPARE(d.engine->status().value("state").toString(), QString("holding"));
        QVERIFY(d.applied.isEmpty());
    }

    void statusSaysWhatComesNext() {
        FakeDesktop d;
        d.start();
        const QJsonObject s = d.engine->status();
        const QJsonArray next = s.value("next").toArray();
        QCOMPARE(next.size(), 1);
        QCOMPARE(next[0].toObject().value("file").toString(), QString("11-animated-beach.mp4"));
        QCOMPARE(next[0].toObject().value("at").toString(), d.now.addSecs(1200).toString(Qt::ISODate));
        QCOMPARE(s.value("presets").toArray().size(), 2);
        QVERIFY(QFile::exists(d.paths.status));
    }

    void statusListsTheWholeShuffledPreset() {
        FakeDesktop d;
        QJsonObject o;
        QVERIFY(readJson(d.paths.config, &o));
        Config c = Config::fromJson(o);
        Preset *rain = c.preset("rain");
        QVERIFY(rain);
        rain->shuffle = true;
        rain->lists[AllDay].clear();
        for (const QString &f : {"01-cottage-rain.mp4", "02-forest-rain.mp4", "03-lake-rain.mp4",
                                 "04-city-rain.mp4", "05-tent-rain.mp4", "06-porch-rain.mp4"}) {
            QFile file(d.paths.themes + "/rain/backgrounds/" + f);
            if (!file.exists()) {
                QVERIFY(file.open(QIODevice::WriteOnly));
                file.write("x");
            }
            rain->lists[AllDay].append(Item{"rain/" + QString(f), 20});
        }
        QVERIFY(writeJson(d.paths.config, c.toJson()));
        d.start();
        d.engine->handle({{"cmd", "mode"}, {"mode", "rain"}});
        // Two into a round of six: the four left are known, the two already
        // played come in the next round. Nothing is left out but what is on.
        d.engine->handle({{"cmd", "next"}});
        d.engine->handle({{"cmd", "next"}});
        const QJsonObject s = d.engine->status();
        const QJsonArray next = s.value("next").toArray();
        const QJsonArray later = s.value("later").toArray();
        QCOMPARE(next.size() + later.size(), 5);
        QVERIFY(!next.isEmpty());
        QStringList all;
        for (const QJsonValue &v : next) {
            QVERIFY(!v.toObject().value("at").toString().isEmpty());
            all << v.toObject().value("id").toString();
        }
        for (const QJsonValue &v : later)
            all << v.toObject().value("id").toString();
        all << s.value("current").toObject().value("id").toString();
        all.removeDuplicates();
        QCOMPARE(all.size(), 6);
    }
};

QTEST_GUILESS_MAIN(EngineTests)
#include "engine_tests.moc"
