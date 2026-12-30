// What the HMI relies on to tell a cleared route from an answer. Built without
// Valhalla, so every plan ends with an error.
#include "router.h"

#include <QSignalSpy>
#include <QTest>

class TestRouter : public QObject
{
    Q_OBJECT

private slots:
    // Guidance asks for a new route and takes the first routeChanged that
    // comes while the router is idle as the answer
    void clearedRouteIsNotAnAnswer()
    {
        Router router;
        QList<bool> busy;
        connect(&router, &Router::routeChanged, this, [&] { busy << router.busy(); });
        router.plan(47.0, -8.5, 47.1, -8.6);
        QCOMPARE(busy, QList<bool>{ true });
        QTRY_COMPARE(busy, (QList<bool>{ true, false }));
        QVERIFY(!router.error().isEmpty());
    }

    // A moving vehicle's route sets off the way it is going
    void headingIsSent()
    {
        Router router;
        QSignalSpy asked(&router, &Router::request);
        router.plan(47.0, -8.5, 47.1, -8.6);
        QVERIFY(!asked.takeFirst().at(1).toString().contains("heading"));
        router.plan(47.0, -8.5, 47.1, -8.6, 359.7);
        QVERIFY(asked.takeFirst().at(1).toString().contains("\"heading\":0"));
        router.plan(47.0, -8.5, 47.1, -8.6, 91.2);
        QVERIFY(asked.takeFirst().at(1).toString().contains("\"heading\":91"));
    }

    // A request called off says so while idle, or guidance waits for ever
    void clearEndsTheWait()
    {
        Router router;
        router.plan(47.0, -8.5, 47.1, -8.6);
        QList<bool> busy;
        connect(&router, &Router::routeChanged, this, [&] { busy << router.busy(); });
        QSignalSpy busyChanged(&router, &Router::busyChanged);
        router.clear();
        QCOMPARE(busy, QList<bool>{ false });
        QCOMPARE(busyChanged.count(), 1);
        QVERIFY(router.error().isEmpty());
        QTest::qWait(100);
        QCOMPARE(busy.size(), 1);
    }
};

QTEST_GUILESS_MAIN(TestRouter)
#include "tst_router.moc"
