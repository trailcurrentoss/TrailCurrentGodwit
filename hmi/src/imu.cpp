#include "imu.h"
#include "music.h"

#include <QFile>
#include <QLoggingCategory>
#include <QTimer>

#include <algorithm>
#include <chrono>

#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <sys/ioctl.h>
#include <unistd.h>

Q_LOGGING_CATEGORY(lcImu, "godwit.imu")

namespace {

constexpr quint8 RegChipId = 0x00;
constexpr quint8 ChipId = 0xa0;
constexpr quint8 RegPage = 0x07;
constexpr quint8 RegAccel = 0x08;     // six bytes: x, y, z, low byte first
constexpr quint8 RegGyro = 0x14;      // the same
constexpr quint8 RegUnits = 0x3b;
constexpr quint8 RegMode = 0x3d;
constexpr quint8 RegAccelSetup = 0x08; // on page 1
constexpr quint8 ModeConfig = 0x00;
constexpr quint8 ModeAccelGyro = 0x05;
constexpr quint8 Accel4g31Hz = 0x09;  // +-4 g, and nothing faster than 50 readings a second can show
constexpr double PerMs2 = 100, PerDps = 16;

constexpr int PeriodMs = 20;
constexpr int RetryMs = 5000;         // no sensor: look again

double now()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

} // namespace

class ImuWorker : public QObject
{
    Q_OBJECT
public:
    void start()
    {
        m_timer = new QTimer(this);
        m_timer->setTimerType(Qt::PreciseTimer);
        connect(m_timer, &QTimer::timeout, this, &ImuWorker::poll);
        m_timer->start(0);
    }
    ~ImuWorker() override
    {
        if (m_fd >= 0)
            ::close(m_fd);
    }

signals:
    void reading(const Imu::Reading &r);

private:
    bool readReg(quint8 reg, quint8 *buf, int len)
    {
        i2c_msg msgs[2] = { { m_address, 0, 1, &reg }, { m_address, I2C_M_RD, quint16(len), buf } };
        i2c_rdwr_ioctl_data xfer = { msgs, 2 };
        return ::ioctl(m_fd, I2C_RDWR, &xfer) == 2;
    }

    bool writeReg(quint8 reg, quint8 value)
    {
        quint8 bytes[2] = { reg, value };
        i2c_msg msg = { m_address, 0, 2, bytes };
        i2c_rdwr_ioctl_data xfer = { &msg, 1 };
        return ::ioctl(m_fd, I2C_RDWR, &xfer) == 1;
    }

    bool setUp()
    {
        if (m_fd < 0) {
            const QByteArray path = QFile::encodeName(qEnvironmentVariable("GODWIT_IMU_DEVICE", QStringLiteral("/dev/gnss-i2c")));
            m_fd = ::open(path.constData(), O_RDWR | O_CLOEXEC);
            if (m_fd < 0)
                return false;
        }
        for (const quint8 address : { 0x28, 0x29 }) {
            m_address = address;
            quint8 id = 0;
            if (!readReg(RegChipId, &id, 1) || id != ChipId)
                continue;
            // Settings are only taken in its configuration mode, which it
            // needs a moment to change to and from
            bool ok = writeReg(RegMode, ModeConfig);
            QThread::msleep(25);
            ok = ok && writeReg(RegPage, 1) && writeReg(RegAccelSetup, Accel4g31Hz);
            ok = writeReg(RegPage, 0) && ok;
            ok = ok && writeReg(RegUnits, 0) && writeReg(RegMode, ModeAccelGyro);
            QThread::msleep(25);
            if (ok)
                return true;
        }
        return false;
    }

    void poll()
    {
        if (!m_up) {
            m_up = setUp();
            m_failures = 0;
            m_timer->start(m_up ? PeriodMs : RetryMs);
            return;
        }
        quint8 a[6], g[6];
        // All zeros: it started again, and waits in its configuration mode
        if (!readReg(RegAccel, a, 6) || !readReg(RegGyro, g, 6) || std::all_of(a, a + 6, [](quint8 b) { return b == 0; })) {
            // One failed read is not a lost sensor
            if (++m_failures >= 10) {
                m_up = false;
                emit reading({});
            }
            return;
        }
        m_failures = 0;
        Imu::Reading r;
        r.ok = true;
        r.t = now();
        for (int i = 0; i < 3; ++i) {
            r.accel[i] = qint16(a[2 * i] | a[2 * i + 1] << 8) / PerMs2;
            r.gyro[i] = qint16(g[2 * i] | g[2 * i + 1] << 8) / PerDps;
        }
        emit reading(r);
    }

    QTimer *m_timer = nullptr;
    int m_fd = -1;
    quint16 m_address = 0x28;
    int m_failures = 0;
    bool m_up = false;
};

Imu::Imu(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<Imu::Reading>();
    const QVariantMap s = loadSettings(QStringLiteral("imu"));
    const auto vec = [&s](const char *k) {
        const QVariantList l = s.value(QLatin1String(k)).toList();
        return l.size() == 3 ? Mounting::Vec { l[0].toDouble(), l[1].toDouble(), l[2].toDouble() } : Mounting::Vec {};
    };
    m_mounting.restore(vec("forward"), vec("up"), s.value("scale", 1.0).toDouble());
    m_savedFwd = m_mounting.forwardAxis();
    m_savedScale = m_mounting.scale();

    m_worker = new ImuWorker;
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::started, m_worker, &ImuWorker::start);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_worker, &ImuWorker::reading, this, &Imu::take);
    m_thread.setObjectName(QStringLiteral("imu"));
    m_thread.start();
}

Imu::~Imu()
{
    m_thread.quit();
    m_thread.wait();
}

void Imu::take(const Reading &r)
{
    m_ok = r.ok;
    if (r.ok)
        m_mounting.addImu(r.t, r.accel, r.gyro);
    settle();
    if (r.ok && m_mounting.ready())
        emit updated(m_mounting.lateral(), m_mounting.forward());
}

void Imu::setSpeed(double mph, bool fix)
{
    if (!m_ok)
        return;
    m_mounting.addSpeed(now(), mph * 0.44704, fix);
    settle();
    // Keep what it learned, once it has moved by more than a degree or so,
    // or the scale by a fiftieth
    if (m_mounting.ready() && (Mounting::dot(m_savedFwd, m_mounting.forwardAxis()) < 0.9998
                               || std::abs(m_mounting.scale() - m_savedScale) > 0.02))
        save();
}

void Imu::settle()
{
    const QString state = !m_ok ? QStringLiteral("off") : !m_mounting.zeroed() ? QStringLiteral("zero")
        : !m_mounting.ready() ? QStringLiteral("learn") : QStringLiteral("ready");
    if (state == m_state)
        return;
    m_state = state;
    qCInfo(lcImu).noquote() << "state" << state;
    emit stateChanged();
}

void Imu::save()
{
    m_savedFwd = m_mounting.forwardAxis();
    m_savedScale = m_mounting.scale();
    const Mounting::Vec f = m_savedFwd, u = m_mounting.upAxis();
    qCInfo(lcImu) << "forward is" << f[0] << f[1] << f[2] << "up is" << u[0] << u[1] << u[2] << "scale" << m_savedScale;
    saveSettings(QStringLiteral("imu"), { { "forward", QVariantList { f[0], f[1], f[2] } }, { "up", QVariantList { u[0], u[1], u[2] } }, { "scale", m_savedScale } });
}

#include "imu.moc"
