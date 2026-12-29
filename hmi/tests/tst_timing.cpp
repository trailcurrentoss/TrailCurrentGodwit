// Timing from 25 fixes a second, against drives whose true times are known
#include "timing.h"
#include "music.h"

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
