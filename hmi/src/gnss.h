#pragma once

#include <QDateTime>
#include <QElapsedTimer>
#include <QObject>
#include <QQmlEngine>
#include <QThread>

class GnssWorker;

// The vehicle's position from the u-blox NEO-M9N GNSS receiver on I2C (address
// 0x42, header pins 3 and 5, /dev/gnss-i2c by udev rule), 25 times a second.
// Its own thread sets the receiver up and reads it; the protocol is in ublox.h.
//
// GODWIT_GNSS_DEVICE overrides /dev/gnss-i2c. Where it does not exist (the
// simulator), available stays false. A regular file is taken as a recording
// of the receiver's UBX-NAV-PVT messages and played round and round at the
// same rate, to try the HMI on the move without moving.
class Gnss : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // The receiver is sending
    Q_PROPERTY(bool available READ available NOTIFY statusChanged)
    // It has a position
    Q_PROPERTY(bool fix READ fix NOTIFY statusChanged)
    Q_PROPERTY(int satellites READ satellites NOTIFY statusChanged)
    // These change 25 times a second: bind only what is cheap to work out to
    // them, and take the rest from second()
    Q_PROPERTY(double lat READ lat NOTIFY updated)
    Q_PROPERTY(double lon READ lon NOTIFY updated)
    Q_PROPERTY(double altitude READ altitude NOTIFY updated)       // metres
    Q_PROPERTY(double speed READ speed NOTIFY updated)             // mph
    Q_PROPERTY(double course READ course NOTIFY updated)           // degrees from north
    Q_PROPERTY(QDateTime utc READ utc NOTIFY updated)

public:
    struct Reading {
        bool available = false;
        bool fix = false;
        double lat = 0, lon = 0, altitude = 0, speed = 0, course = 0;
        int satellites = 0;
        QDateTime utc;
    };

    explicit Gnss(QObject *parent = nullptr);
    ~Gnss() override;

    bool available() const { return m_r.available; }
    bool fix() const { return m_r.fix; }
    double lat() const { return m_r.lat; }
    double lon() const { return m_r.lon; }
    double altitude() const { return m_r.altitude; }
    double speed() const { return m_r.speed; }
    double course() const { return m_r.course; }
    int satellites() const { return m_r.satellites; }
    QDateTime utc() const { return m_r.utc; }

signals:
    // Every reading, 25 times a second while the receiver sends
    void updated();
    // Once a second while the receiver sends, and as a fix is found or lost:
    // for whatever has no use for more
    void second();
    void statusChanged();

private:
    Reading m_r;
    QElapsedTimer m_sinceSecond;
    QThread m_thread;
    GnssWorker *m_worker = nullptr;
};

Q_DECLARE_METATYPE(Gnss::Reading)
