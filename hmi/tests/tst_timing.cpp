// Timing from 25 fixes a second, against drives whose true times are known
#include "timing.h"
#include "music.h"

#include <QElapsedTimer>
#include <QTest>

#include <cmath>
#include <functional>

// Settings kept in memory
static QVariantMap saved;
QVariantMap loadSettings(const QString &) { return saved; }
void saveSettings(const QString &, const QVariantMap &values) { saved = values; }

class TestTiming : public QObject
{
    Q_OBJECT

    static constexpr double Lat = 40, Lon = -110;
    static constexpr double MsPerMph = 0.44704;
    static constexpr double Start = 1.8e12;     // ms

    static double lonAt(double m) { return Lon + m / (111320.0 * std::cos(Lat * M_PI / 180)); }

    // Drives east. AT gives metres and metres a second at each second; the
    // speed carries the small error a real receiver's does.
    static void drive(Timing &t, double from, double to, const std::function<std::pair<double, double>(double)> &at)
    {
        int i = 0;
        for (double ms = from * 1000; ms <= to * 1000; ms += 40, ++i) {
            const auto [m, v] = at(ms / 1000);
            const double noise = 0.12 * std::sin(i * 2.1);
            t.setFix(Lat, lonAt(m), std::max(0.0, v / MsPerMph + noise), true, Start + ms);
        }
    }

private slots:
    void init() { saved.clear(); }

    void zeroToSixty_data()
    {
        QTest::addColumn<double>("accel");
        QTest::addColumn<double>("leaves");
        QTest::newRow("quick") << 5.0 << 4.013;
        QTest::newRow("brisk") << 3.0 << 4.027;
        QTest::newRow("a loaded van") << 1.6 << 4.0;
    }
    void zeroToSixty()
    {
        QFETCH(double, accel);
        QFETCH(double, leaves);
        Timing t;
        t.setMode("zero60");
        drive(t, 0, 1, [](double) { return std::pair { 0.0, 0.0 }; });
        t.press();
        const double truth = 60 * MsPerMph / accel;
        drive(t, 1.04, leaves + truth + 1, [&](double s) {
            const double d = std::max(0.0, s - leaves);
            return std::pair { 0.5 * accel * d * d, accel * d };
        });
        QCOMPARE(t.state(), "done");
        const QVariantMap run = t.runs().first().toMap();
        qInfo() << "true" << truth << "timed" << run.value("ms").toDouble() / 1000;
        QVERIFY(std::abs(run.value("ms").toDouble() / 1000 - truth) < 0.09);
        // Ten points a second, not twenty-five
        const QVariantList trace = run.value("trace").toList();
        QVERIFY(trace.size() > truth * 8 && trace.size() < truth * 13);
        QVERIFY(trace.last().toList().value(1).toDouble() >= 60);
    }

    // Speeding up at ACCEL from LEAVES, after standing still
    static std::pair<double, double> launch(double s, double leaves, double accel)
    {
        const double d = std::max(0.0, s - leaves);
        return { 0.5 * accel * d * d, accel * d };
    }

    // With the app open nothing has to be pressed, for one run or the next
    void zeroToSixtyArmsItself()
    {
        Timing t;
        t.setMode("zero60");
        t.setOpen(true);
        const double accel = 3, truth = 60 * MsPerMph / accel;
        drive(t, 0, 2 + truth + 1, [&](double s) { return launch(s, 2, accel); });
        QCOMPARE(t.state(), "done");
        QCOMPARE(t.runs().size(), 1);
        QVERIFY(std::abs(t.runs().first().toMap().value("ms").toDouble() / 1000 - truth) < 0.09);
        QVERIFY(!t.standing());
        // Stopped: the last run stays up, and the next launch is timed
        drive(t, 20, 22, [](double) { return std::pair { 200.0, 0.0 }; });
        QVERIFY(t.standing());
        QCOMPARE(t.state(), "done");
        QVERIFY(t.live().contains("ms"));
        drive(t, 22.04, 23 + truth + 1, [&](double s) { return launch(s, 23, accel); });
        QCOMPARE(t.runs().size(), 2);
        QVERIFY(std::abs(t.runs().first().toMap().value("ms").toDouble() / 1000 - truth) < 0.09);
    }

    // Creeping up to the line and stopping is not the launch
    void zeroToSixtyAfterCreeping()
    {
        for (const double creep : { 1.3, 3.5 }) {       // under and over the abandon speed, m/s
            saved.clear();
            Timing t;
            t.setMode("zero60");
            t.setOpen(true);
            const double accel = 3, truth = 60 * MsPerMph / accel;
            drive(t, 0, 1, [](double) { return std::pair { 0.0, 0.0 }; });
            drive(t, 1.04, 4, [&](double s) { return std::pair { creep * (s - 1), creep }; });
            drive(t, 4.04, 6, [&](double) { return std::pair { creep * 3, 0.0 }; });
            QVERIFY(t.standing());
            QCOMPARE(t.state(), "ready");
            drive(t, 6.04, 7 + truth + 1, [&](double s) { return launch(s, 7, accel); });
            QCOMPARE(t.runs().size(), 1);
            QVERIFY(std::abs(t.runs().first().toMap().value("ms").toDouble() / 1000 - truth) < 0.09);
        }
    }

    // A poor sky: the speed of a stopped car wanders and never reads zero
    void zeroToSixtyUnderAPoorSky()
    {
        Timing t;
        t.setMode("zero60");
        t.setOpen(true);
        const double accel = 3, truth = 60 * MsPerMph / accel;
        int i = 0;
        for (double s = 0; s < 3 + truth + 1; s += 0.04, ++i) {
            const auto [m, v] = launch(s, 3, accel);
            t.setFix(Lat, lonAt(m), std::hypot(v / MsPerMph, 0.75 + 0.2 * std::sin(i * 2.1)), true, Start + s * 1000);
        }
        QCOMPARE(t.runs().size(), 1);
        QVERIFY(std::abs(t.runs().first().toMap().value("ms").toDouble() / 1000 - truth) < 0.3);
    }

    // Only while the app is open, and never just driving along
    void drivingIsNotARun()
    {
        Timing t;
        t.setMode("zero60");
        drive(t, 0, 12, [](double s) { return launch(s, 1, 3); });
        QCOMPARE(t.runs().size(), 0);
        t.setOpen(true);
        drive(t, 12.04, 14, [](double) { return std::pair { 200.0, 30.0 }; });
        QCOMPARE(t.state(), "ready");
        // Away from a stop to 40 mph, and only much later past 60
        drive(t, 20, 22, [](double) { return std::pair { 200.0, 0.0 }; });
        drive(t, 22.04, 110, [](double s) { return std::pair { 200.0 + s, s < 100 ? std::min(s - 22, 18.0) : 30.0 }; });
        QCOMPARE(t.runs().size(), 0);
        QCOMPARE(t.state(), "ready");
    }

    void quarterMile()
    {
        Timing t;
        t.setMode("quarter");
        drive(t, 0, 1, [](double) { return std::pair { 0.0, 0.0 }; });
        t.press();
        const double accel = 3, truth = std::sqrt(2 * 1320 * 0.3048 / accel);
        drive(t, 1.04, 4 + truth + 1, [&](double s) {
            const double d = std::max(0.0, s - 4);
            return std::pair { 0.5 * accel * d * d, accel * d };
        });
        QCOMPARE(t.state(), "done");
        const QVariantMap run = t.runs().first().toMap();
        qInfo() << "true" << truth << "timed" << run.value("et").toDouble() / 1000;
        QVERIFY(std::abs(run.value("et").toDouble() / 1000 - truth) < 0.09);
        QVERIFY(std::abs(run.value("trap").toDouble() - accel * truth / MsPerMph) < 0.5);
    }

    // Real time, as reaction time is: a fix every 40 ms until SECS
    static void live(Timing &t, double from, double secs, const std::function<std::pair<double, double>(double)> &at)
    {
        QElapsedTimer clock;
        clock.start();
        for (double s = 0; s < secs; s += 0.04) {
            QTest::qWait(std::max(1, int(s * 1000 - clock.elapsed())));
            drive(t, from + s, from + s, at);
        }
    }

    // Red, ambers, green, and the time from the green to the launch
    void quarterMileReaction_data()
    {
        QTest::addColumn<double>("after");
        QTest::addColumn<bool>("red");
        QTest::newRow("quick") << 0.3 << false;
        QTest::newRow("slow") << 0.9 << false;
        QTest::newRow("too early") << -0.4 << true;
    }
    void quarterMileReaction()
    {
        QFETCH(double, after);
        QFETCH(bool, red);
        Timing t;
        t.setMode("quarter");
        t.setOpen(true);
        drive(t, 0, 1, [](double) { return std::pair { 0.0, 0.0 }; });
        QVERIFY(t.standing());
        t.press();
        QCOMPARE(t.state(), "staged");
        QCOMPARE(t.tree(), 0);
        QCOMPARE(t.elapsed(), 0.0);
        // Green comes 3.5 s after the press
        const double accel = 6, leaves = 1.04 + 3.5 + after, truth = std::sqrt(2 * 1320 * 0.3048 / accel);
        const auto at = [&](double s) { return launch(s, leaves, accel); };
        live(t, 1.04, 3.5 + after + 0.4, at);
        QCOMPARE(t.state(), "running");
        QCOMPARE(t.tree(), red ? 5 : 4);
        if (!red)
            QVERIFY(std::abs(t.elapsed() - after - 0.4) < 0.12);
        drive(t, 1.04 + 3.5 + after + 0.44, leaves + truth + 1, at);
        QCOMPARE(t.state(), "done");
        const QVariantMap run = t.runs().first().toMap();
        const double et = run.value("et").toDouble() / 1000, rt = run.value("rt").toDouble();
        qInfo() << "true rt" << after << "timed" << rt << "true et" << truth << "timed" << et;
        QCOMPARE(run.value("red").toBool(), red);
        QVERIFY(std::abs(et - truth) < 0.09);
        if (red) {
            QCOMPARE(rt, 0.0);
            QCOMPARE(run.value("total").toDouble(), 0.0);
        } else {
            QVERIFY(std::abs(rt - after) < 0.1);
            QVERIFY(std::abs(run.value("total").toDouble() / 1000 - et - rt) < 0.001);
        }
    }

    // Creeping forward during the countdown and stopping stages again
    void quarterMileAfterCreeping()
    {
        Timing t;
        t.setMode("quarter");
        t.setOpen(true);
        drive(t, 0, 1, [](double) { return std::pair { 0.0, 0.0 }; });
        t.press();
        drive(t, 1.04, 4, [](double s) { return std::pair { 1.5 * (s - 1), 1.5 }; });
        QCOMPARE(t.tree(), 5);
        drive(t, 4.04, 6, [](double) { return std::pair { 4.5, 0.0 }; });
        QCOMPARE(t.state(), "ready");
        QCOMPARE(t.tree(), 0);
        QVERIFY(t.standing());
        QCOMPARE(t.runs().size(), 0);
    }

    // Driving off without a press is not a run
    void quarterMileIsNotDriving()
    {
        Timing t;
        t.setMode("quarter");
        t.setOpen(true);
        drive(t, 0, 30, [](double s) { return launch(s, 2, 3); });
        QCOMPARE(t.runs().size(), 0);
        QCOMPARE(t.state(), "ready");
    }

    // A knock felt while waiting is not the launch
    void quarterMileAfterAKnock()
    {
        Timing t;
        t.setMode("quarter");
        drive(t, 0, 1, [](double) { return std::pair { 0.0, 0.0 }; });
        t.press();
        QTRY_COMPARE_WITH_TIMEOUT(t.tree(), 4, 5000);
        t.setImu(0, 0.4);
        QTest::qWait(1500);
        const double accel = 3, truth = std::sqrt(2 * 1320 * 0.3048 / accel);
        drive(t, 1.04, 4 + truth + 1, [&](double s) { return launch(s, 4, accel); });
        QCOMPARE(t.state(), "done");
        QVERIFY(std::abs(t.runs().first().toMap().value("et").toDouble() / 1000 - truth) < 0.09);
        QVERIFY(t.runs().first().toMap().value("rt").toDouble() > 0.9);
    }

    void laps()
    {
        // A circle of 200 m radius at 40 m/s, the line across its east side
        Timing t;
        const double r = 200, v = 40, lap = 2 * M_PI * r / v;
        const auto point = [&](double x, double y) { return QVariant(QVariantList { Lat + y / 110540.0, lonAt(x) }); };
        t.setTrack("circle", { point(r - 15, 0), point(r + 15, 0) }, {});
        t.setMode("laps");
        t.press();
        for (int i = 0; i * 0.04 < 3.4 * lap; ++i) {
            const double a = -1 + v / r * i * 0.04;
            t.setFix(Lat + r * std::sin(a) / 110540.0, lonAt(r * std::cos(a)), v / MsPerMph, true, Start + i * 40);
        }
        QCOMPARE(t.laps().size(), 4);           // the out lap and three timed
        for (int i = 0; i < 3; ++i) {
            const QVariantMap l = t.laps().at(i).toMap();
            QCOMPARE(l.value("kind").toString(), "lap");
            QVERIFY(std::abs(l.value("ms").toDouble() - lap * 1000) < 5);
        }
    }

    void fixWithoutTime()
    {
        Timing t;
        t.setFix(Lat, Lon, 30, true, qQNaN());
        QCOMPARE(t.speed(), 0.0);
    }
};

QTEST_GUILESS_MAIN(TestTiming)
#include "tst_timing.moc"
