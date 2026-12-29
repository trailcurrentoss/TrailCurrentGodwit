// The UBX messages the NEO-M9N driver sends and reads
#include "ublox.h"

#include <QTest>
#include <QTimeZone>
#include <QtEndian>

class TestUblox : public QObject
{
    Q_OBJECT

    template<typename T>
    static void set(QByteArray &p, int at, T v) { qToLittleEndian(v, p.data() + at); }

    // 47 N, 8.5 W, 13.41 m/s (30 mph) heading 271.5 degrees
    static QByteArray payload()
    {
        QByteArray p(92, '\0');
        set<quint16>(p, 4, 2027);
        p[6] = 1; p[7] = 2; p[8] = 3; p[9] = 4; p[10] = 5;
        p[11] = 0x07;
        set<qint32>(p, 16, 480000012);
        p[20] = 3; p[21] = 0x01; p[23] = 17;
        set<qint32>(p, 24, -85000000);
        set<qint32>(p, 28, 470000001);
        set<qint32>(p, 32, 1448000);
        set<qint32>(p, 36, 1400500);
        set<qint32>(p, 60, 13411);
        set<qint32>(p, 64, 27150000);
        return p;
    }

private slots:
    void frames()
    {
        // The poll for UBX-MON-VER, as u-blox documents it
        QCOMPARE(Ublox::frame(0x0a, 0x04, {}), QByteArray::fromHex("b5620a0400000e34"));
    }

    void setupMessage()
    {
        Ublox::Parser parser;
        const auto m = parser.feed(Ublox::setup(40));
        QCOMPARE(m.size(), 1);
        QCOMPARE(m[0].cls, quint8(0x06));
        QCOMPARE(m[0].id, quint8(0x8a));
        // RAM only, and a 40 ms period
        QVERIFY(m[0].payload.startsWith(QByteArray::fromHex("00010000")));
        QVERIFY(m[0].payload.contains(QByteArray::fromHex("010021302800")));
    }

    void position()
    {
        const Ublox::Pvt r = Ublox::pvt({ 1, 7, payload() });
        QVERIFY(r.fix);
        QCOMPARE(r.satellites, 17);
        QCOMPARE(r.lat, 47.0000001);
        QCOMPARE(r.lon, -8.5);
        QCOMPARE(r.altitude, 1400.5);
        QVERIFY(std::abs(r.speed - 30) < 0.01);
        QCOMPARE(r.course, 271.5);
        QCOMPARE(r.utc, QDateTime(QDate(2027, 1, 2), QTime(3, 4, 5, 480), QTimeZone::UTC));
    }

    void timeJustBeforeTheSecond()
    {
        QByteArray p = payload();
        set<qint32>(p, 16, -400000);
        QCOMPARE(Ublox::pvt({ 1, 7, p }).utc, QDateTime(QDate(2027, 1, 2), QTime(3, 4, 5), QTimeZone::UTC));
        set<qint32>(p, 16, -40000000);
        QCOMPARE(Ublox::pvt({ 1, 7, p }).utc, QDateTime(QDate(2027, 1, 2), QTime(3, 4, 4, 960), QTimeZone::UTC));
    }

    void noFixNoTime()
    {
        QByteArray p = payload();
        p[21] = 0;                          // outside its limits
        QVERIFY(!Ublox::pvt({ 1, 7, p }).fix);
        p[21] = 1; p[20] = 5;               // time only
        QVERIFY(!Ublox::pvt({ 1, 7, p }).fix);
        p[11] = 0x03;                       // leap seconds not known
        QVERIFY(!Ublox::pvt({ 1, 7, p }).utc.isValid());
    }

    void stream()
    {
        const QByteArray good = Ublox::frame(1, 7, payload());
        QByteArray bad = good;
        bad[40] = char(bad[40] ^ 1);
        const QByteArray all = QByteArray("\xff\xff\xb5\x00$GNGGA\r\n", 13) + good + bad + good + QByteArray(3, '\xff') + good;
        // Whole, and a byte at a time
        Ublox::Parser whole, single;
        QCOMPARE(whole.feed(all).size(), 3);
        int n = 0;
        for (char c : all)
            for (const auto &m : single.feed(QByteArray(1, c)))
                n += Ublox::isPvt(m) && m.payload == payload();
        QCOMPARE(n, 3);
    }
};

QTEST_GUILESS_MAIN(TestUblox)
#include "tst_ublox.moc"
