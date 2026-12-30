#pragma once

#include "mounting.h"

#include <QObject>
#include <QQmlEngine>
#include <QThread>

class ImuWorker;

// The vehicle's g-forces from the Bosch BNO055 on the same I2C bus as the GNSS
// receiver (address 0x28 or 0x29, header pins 3 and 5), 50 times a second. Its
// own thread sets the sensor up, in RAM, and reads it. The sensor's own fusion
// is left off: it takes a long steady acceleration for a tilt. mounting.h
// works out which way the sensor sits instead, with the speed from setSpeed.
//
// GODWIT_IMU_DEVICE overrides /dev/gnss-i2c. Where it or the sensor does not
// exist, state stays "off".
class Imu : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // off: no sensor. zero: waiting for the vehicle to stand still. learn:
    // waiting to see it speed up or brake, to know which way is forward. ready.
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)

public:
    struct Reading {
        bool ok = false;
        double t = 0;                       // seconds, monotonic
        Mounting::Vec accel {}, gyro {};    // m/s², deg/s
    };

    explicit Imu(QObject *parent = nullptr);
    ~Imu() override;

    QString state() const { return m_state; }
    // From GNSS, mph, as each position comes
    Q_INVOKABLE void setSpeed(double mph, bool fix);

signals:
    void stateChanged();
    // g, 50 times a second while ready: positive to the right, and speeding up
    void updated(double lateral, double forward);

private:
    void take(const Reading &r);
    void settle();
    void save();

    Mounting m_mounting;
    Mounting::Vec m_savedFwd {};
    double m_savedScale = 1;
    QString m_state = QStringLiteral("off");
    bool m_ok = false;
    QThread m_thread;
    ImuWorker *m_worker = nullptr;
};

Q_DECLARE_METATYPE(Imu::Reading)
