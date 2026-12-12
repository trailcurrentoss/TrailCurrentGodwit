// Mixer: volume changes reach PipeWire while they are being made. A fake
// wpctl on PATH logs each command and takes a while, like the real one on a
// head unit, so changes arrive faster than they can be applied.
#include "mixer.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

class TestMixer : public QObject
{
    Q_OBJECT

    QTemporaryDir bin;
    QString log;

    // "set-volume <id> <value>" lines the fake wpctl ran for one sink
    QStringList sent(const QString &id) const
    {
        QFile f(log);
        if (!f.open(QIODevice::ReadOnly))
            return {};
        QStringList out;
        const QString head = QStringLiteral("set-volume ") + id + QLatin1Char(' ');
        for (const QByteArray &line : f.readAll().split('\n')) {
            const QString l = QString::fromUtf8(line);
            if (l.startsWith(head))
                out << l.mid(head.size());
        }
        return out;
    }

    QStringList lines() const
    {
        QFile f(log);
        if (!f.open(QIODevice::ReadOnly))
            return {};
        return QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    }

private slots:
    void initTestCase()
    {
        QVERIFY(bin.isValid());
        log = bin.filePath(QStringLiteral("wpctl.log"));
        QFile f(bin.filePath(QStringLiteral("wpctl")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("#!/bin/sh\n"
                "case \"$1\" in\n"
                "status)\n"
                "  echo ' |  51. input.loopback.sink.role.multimedia [vol: 1.00]'\n"
                "  echo ' |  52. input.loopback.sink.role.navigation [vol: 1.00]'\n"
                "  echo ' |  53. input.loopback.sink.role.communication [vol: 1.00]' ;;\n"
                "*)\n"
                "  echo \"$*\" >> \"$WPCTL_LOG\"\n"
                "  sleep 0.05 ;;\n"
                "esac\n");
        f.close();
        QVERIFY(f.setPermissions(f.permissions() | QFile::ExeOwner));
        qputenv("PATH", bin.path().toUtf8() + ':' + qgetenv("PATH"));
        qputenv("WPCTL_LOG", log.toUtf8());
        qputenv("GODWIT_MIXER", "1");
    }

    // Holding a knob panel's volume arrow (or spinning the knob, or dragging
    // the Settings slider): the media volume changes faster than wpctl runs,
    // and guidance and calls follow it, as Hmi.qml does
    void heardWhileHeld()
    {
        QFile::remove(log);
        Mixer mixer;
        QVERIFY(mixer.available());

        int v = 10;
        for (int i = 0; i < 60; ++i, ++v) {
            mixer.setVolume(QStringLiteral("multimedia"), v);
            mixer.setVolume(QStringLiteral("navigation"), v);
            mixer.setVolume(QStringLiteral("communication"), v);
            QTest::qWait(10);
        }
        // Still held: every sink has been following along, not only one
        for (const char *id : { "51", "52", "53" }) {
            const QStringList got = sent(QLatin1String(id));
            QVERIFY2(got.size() >= 3, qPrintable(QStringLiteral("sink %1 got %2 changes while held")
                                                     .arg(QLatin1String(id)).arg(got.size())));
        }
        // Let go: each sink ends on the last value, having only ever gone up
        const QString last = QString::number((v - 1) / 100.0, 'f', 2);
        for (const char *id : { "51", "52", "53" }) {
            QTRY_COMPARE_WITH_TIMEOUT(sent(QLatin1String(id)).value(sent(QLatin1String(id)).size() - 1), last, 3000);
            const QStringList got = sent(QLatin1String(id));
            for (int i = 1; i < got.size(); ++i)
                QVERIFY2(got[i].toDouble() > got[i - 1].toDouble(), qPrintable(got.join(QLatin1Char(' '))));
        }
    }

    // A volume and a mute for the same sink both end on the latest asked for
    void muteAndVolumeBothApply()
    {
        QFile::remove(log);
        Mixer mixer;
        mixer.setVolume(QStringLiteral("multimedia"), 40);
        mixer.setMuted(QStringLiteral("multimedia"), true);
        mixer.setVolume(QStringLiteral("multimedia"), 41);
        mixer.setMuted(QStringLiteral("multimedia"), false);
        QTRY_COMPARE_WITH_TIMEOUT(sent(QStringLiteral("51")).value(sent(QStringLiteral("51")).size() - 1),
                                  QStringLiteral("0.41"), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(lines().contains(QStringLiteral("set-mute 51 0")), 3000);
        const QStringList all = lines();
        QVERIFY(all.lastIndexOf(QStringLiteral("set-mute 51 0")) > all.lastIndexOf(QStringLiteral("set-mute 51 1")));
    }
};

QTEST_MAIN(TestMixer)
#include "tst_mixer.moc"
