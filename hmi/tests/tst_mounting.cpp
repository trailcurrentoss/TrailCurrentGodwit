// Drives a simulated vehicle with the IMU mounted at odd angles
#include "mounting.h"

#include <QTest>

#include <functional>
#include <random>

using Vec = Mounting::Vec;

namespace {

constexpr double G = 9.80665;
constexpr double D2R = 3.14159265358979 / 180;

// Rows: the vehicle's right, forward and up, as the sensor sees them
struct Mount {
    Vec right, fwd, up;
    Vec see(double r, double f, double u) const
    {
        Vec o;
        for (int i = 0; i < 3; ++i)
            o[i] = right[i] * r + fwd[i] * f + up[i] * u;
        return o;
    }
};

Mount mounted(double yaw, double pitch, double roll)
{
    const auto turn = [&](Vec v) {
        const double y = yaw * D2R, p = pitch * D2R, r = roll * D2R;
        v = { v[0] * cos(y) - v[1] * sin(y), v[0] * sin(y) + v[1] * cos(y), v[2] };
        v = { v[0], v[1] * cos(p) - v[2] * sin(p), v[1] * sin(p) + v[2] * cos(p) };
        return Vec { v[0] * cos(r) + v[2] * sin(r), v[1], -v[0] * sin(r) + v[2] * cos(r) };
    };
    return { turn({ 1, 0, 0 }), turn({ 0, 1, 0 }), turn({ 0, 0, 1 }) };
}

// 50 readings and 25 speeds a second, with noise on both
struct Drive {
    Mounting &m;
    Mount mount;
    double gain = 1;        // what the sensor makes of 1
    double slope = 0;       // degrees, nose up
    bool fix = true;
    double t = 1, speed = 0;
    std::mt19937 rng { 7 };
    std::normal_distribution<double> noise { 0, 1 };

    // Acceleration (m/s²) and turn rate to the left (deg/s)
    void go(double seconds, double accel, double turn = 0)
    {
        for (int i = 0; i < int(seconds * 50 + 0.5); ++i) {
            t += 0.02;
            speed = std::max(0.0, speed + accel * 0.02);
            const bool moving = speed > 0 || accel > 0;
            const double buzz = moving ? 0.4 : 0.03;
            const double left = speed * turn * D2R;
            Vec a = mount.see(-left, accel * moving + G * sin(slope * D2R), G * cos(slope * D2R));
            Vec g = mount.see(0, 0, turn);
            for (int k = 0; k < 3; ++k) {
                a[k] = a[k] * gain + buzz * noise(rng);
                g[k] += (moving ? 0.5 : 0.1) * noise(rng);
            }
            m.addImu(t, a, g);
            if (i % 2)
                m.addSpeed(t, std::abs(speed + 0.05 * noise(rng)), fix);
        }
    }
    // The mean of what it reports over a stretch
    std::pair<double, double> mean(double accel, double turn = 0)
    {
        go(0.6, accel, turn);
        double lat = 0, fwd = 0;
        for (int i = 0; i < 50; ++i) {
            go(0.02, accel, turn);
            lat += m.lateral() / 50;
            fwd += m.forward() / 50;
        }
        return { lat, fwd };
    }
    void learn()
    {
        go(3, 0);
        go(6, 2.5);
        go(6.5, -2.5); // to a stop
    }
};

bool close(double a, double b, double by = 0.03) { return std::abs(a - b) < by; }

} // namespace

class TestMounting : public QObject
{
    Q_OBJECT

private slots:
    void anyWayRound_data()
    {
        QTest::addColumn<double>("yaw");
        QTest::addColumn<double>("pitch");
        QTest::addColumn<double>("roll");
        QTest::newRow("square") << 0. << 0. << 0.;
        QTest::newRow("backwards") << 180. << 0. << 0.;
        QTest::newRow("sideways") << 90. << 0. << 0.;
        QTest::newRow("on edge") << 0. << 90. << 0.;
        QTest::newRow("upside down") << 30. << 0. << 180.;
        QTest::newRow("odd") << 137. << 41. << -63.;
    }
    void anyWayRound()
    {
        QFETCH(double, yaw);
        QFETCH(double, pitch);
        QFETCH(double, roll);
        Mounting m;
        Drive d { m, mounted(yaw, pitch, roll) };
        QVERIFY(!m.zeroed());
        d.go(3, 0);
        QVERIFY(m.zeroed());
        QVERIFY(!m.ready());
        d.learn();
        QVERIFY(m.ready());
        d.go(2, 0);

        auto g = d.mean(3);
        QVERIFY2(close(g.second, 3 / G) && close(g.first, 0), qPrintable(QString("%1 %2").arg(g.first).arg(g.second)));
        g = d.mean(-3);
        QVERIFY(close(g.second, -3 / G) && close(g.first, 0));
        d.go(5, 2);
        // Turning left pushes to the left: negative
        g = d.mean(0, 15);
        QVERIFY(close(g.first, -d.speed * 15 * D2R / G) && close(g.second, 0));
        g = d.mean(0, -15);
        QVERIFY(close(g.first, d.speed * 15 * D2R / G) && close(g.second, 0));
    }

    // Standing on a hill is not a g-force
    void slope()
    {
        Mounting m;
        Drive d { m, mounted(20, 10, 0) };
        d.learn();
        d.go(2, 0);
        d.slope = 6;
        d.go(3, 0);
        QVERIFY(m.ready());
        const auto g = d.mean(0);
        QVERIFY(close(g.first, 0) && close(g.second, 0));
    }

    // A sensor that reads 17% high, as one on the bench did
    void readsHigh()
    {
        Mounting m;
        Drive d { m, mounted(40, 10, 0) };
        d.gain = 1.17;
        for (int i = 0; i < 6; ++i)
            d.learn();
        d.go(2, 0);
        QVERIFY(m.ready());
        const double s = m.scale();
        QVERIFY2(close(s, 1 / 1.17), qPrintable(QString::number(s)));
        const auto g = d.mean(4);
        QVERIFY(close(g.second, 4 / G, 0.02) && close(g.first, 0));

        Mounting again;
        again.restore(m.forwardAxis(), m.upAxis(), s);
        QVERIFY(close(again.scale(), s, 0.001));
    }

    // Only turning and cruising: which way is forward stays unknown
    void turnsTeachNothing()
    {
        Mounting m;
        Drive d { m, mounted(0, 0, 0) };
        d.go(3, 0);
        d.speed = 15;
        d.go(20, 0, 12);
        d.go(20, 0.4, -12);
        d.go(20, 0);
        QVERIFY(!m.ready());
    }

    // No GNSS: it can still find up, and nothing else
    void withoutFix()
    {
        Mounting m;
        Drive d { m, mounted(0, 0, 0) };
        d.fix = false;
        d.learn();
        QVERIFY(m.zeroed());
        QVERIFY(!m.ready());
    }

    void keptBetweenStarts()
    {
        Mounting m;
        Drive d { m, mounted(75, 20, 5) };
        d.learn();
        QVERIFY(m.ready());

        Mounting again;
        again.restore(m.forwardAxis(), m.upAxis(), m.scale());
        QVERIFY(!again.ready());
        Drive e { again, d.mount };
        e.go(3, 0);
        QVERIFY(again.ready());
        const auto g = e.mean(3);
        QVERIFY(close(g.second, 3 / G) && close(g.first, 0));
    }

    // Moved while off: tilted is noticed at once, turned on the spot by driving
    void remounted()
    {
        Mounting m;
        Drive d { m, mounted(0, 0, 0) };
        d.learn();
        QVERIFY(m.ready());

        d.go(2, 0);
        d.mount = mounted(0, 60, 0);
        d.go(3, 0);
        QVERIFY(!m.ready());
        d.learn();
        QVERIFY(m.ready());

        d.go(2, 0);
        d.mount = mounted(180, 60, 0);
        for (int i = 0; i < 6; ++i)
            d.learn();
        d.go(2, 0);
        QVERIFY(m.ready());
        const auto g = d.mean(3);
        QVERIFY2(close(g.second, 3 / G) && close(g.first, 0), qPrintable(QString("%1 %2").arg(g.first).arg(g.second)));
    }
};

QTEST_APPLESS_MAIN(TestMounting)
#include "tst_mounting.moc"
