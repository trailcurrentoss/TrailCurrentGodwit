#include "gnss.h"
#include "ublox.h"

#include <QFile>
#include <QLoggingCategory>
#include <QTimer>

#include <algorithm>

#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

Q_LOGGING_CATEGORY(lcGnss, "godwit.gnss")

namespace {

constexpr quint16 Address = 0x42;
constexpr quint8 RegWaiting = 0xfd;  // two bytes, high first: how much is waiting
constexpr quint8 RegStream = 0xff;   // the messages themselves
constexpr int ReadChunk = 256;

constexpr int PeriodMs = 40;         // 25 fixes a second, the most the M9N gives
constexpr int RestMs = 30;           // nothing new for this long after a fix
constexpr int LookMs = 5;            // then look this often, so a fix is read soon after it is made
constexpr int QuietMs = 1500;        // no fix message for this long: set the receiver up (again)
constexpr int RetryMs = 1000;        // no receiver: try again

QString devicePath()
{
    return qEnvironmentVariable("GODWIT_GNSS_DEVICE", QStringLiteral("/dev/gnss-i2c"));
}

} // namespace

class GnssWorker : public QObject
{
    Q_OBJECT
public:
    void start()
    {
        m_timer = new QTimer(this);
        m_timer->setSingleShot(true);
        m_timer->setTimerType(Qt::PreciseTimer);
        connect(m_timer, &QTimer::timeout, this, [this] { m_timer->start(poll()); });
        m_timer->start(0);
    }
    ~GnssWorker() override
    {
        if (m_fd >= 0)
            ::close(m_fd);
    }

signals:
    void reading(const Gnss::Reading &r);

private:
    bool open()
    {
        if (m_fd >= 0)
            return true;
        const QByteArray path = QFile::encodeName(devicePath());
        struct stat st;
        if (::stat(path.constData(), &st) != 0)
            return false;
        m_replay = S_ISREG(st.st_mode);
        m_fd = ::open(path.constData(), (m_replay ? O_RDONLY : O_RDWR) | O_CLOEXEC);
        if (m_fd < 0 && !m_warned) {
            qCWarning(lcGnss) << "cannot open" << path << ::strerror(errno);
            m_warned = true;
        }
        return m_fd >= 0;
    }

    bool transfer(i2c_msg *msgs, quint32 n)
    {
        i2c_rdwr_ioctl_data xfer = { msgs, n };
        return ::ioctl(m_fd, I2C_RDWR, &xfer) == int(n);
    }

    bool readReg(quint8 reg, char *buf, int len)
    {
        i2c_msg msgs[2] = {
            { Address, 0, 1, &reg },
            { Address, I2C_M_RD, quint16(len), reinterpret_cast<quint8 *>(buf) },
        };
        return transfer(msgs, 2);
    }

    bool send(QByteArray bytes)
    {
        i2c_msg msg = { Address, 0, quint16(bytes.size()), reinterpret_cast<quint8 *>(bytes.data()) };
        return transfer(&msg, 1);
    }

    // What the receiver has waiting; false if it does not answer
    bool readWaiting(QByteArray &out)
    {
        quint8 n[2];
        if (!readReg(RegWaiting, reinterpret_cast<char *>(n), 2))
            return false;
        int left = (n[0] << 8) | n[1];
        if (left == 0xffff)
            left = 0;
        while (left > 0) {
            char buf[ReadChunk];
            const int len = std::min(left, ReadChunk);
            if (!readReg(RegStream, buf, len))
                return false;
            out.append(buf, len);
            left -= len;
        }
        return true;
    }

    // The next message of a recording, from the top again at its end
    int replay()
    {
        char buf[100];               // a UBX-NAV-PVT, whole
        ssize_t n = ::read(m_fd, buf, sizeof buf);
        if (n <= 0) {
            ::lseek(m_fd, 0, SEEK_SET);
            n = ::read(m_fd, buf, sizeof buf);
        }
        if (n > 0)
            take(QByteArray(buf, n));
        return PeriodMs;
    }

    // Reads the receiver; returns how long to wait before the next time, ms
    int poll()
    {
        if (!open())
            return RetryMs;
        if (m_replay)
            return replay();

        QByteArray bytes;
        if (!readWaiting(bytes)) {
            // One failed read is not a lost receiver
            if (++m_failures < 5)
                return LookMs;
            m_sinceFix.invalidate();
            lost();
            return RetryMs;
        }
        m_failures = 0;
        const bool got = take(bytes);
        if (got)
            m_sinceFix.start();
        // New here, or started again and back to its own settings
        if (!m_sinceFix.isValid() || m_sinceFix.elapsed() > QuietMs) {
            if (m_sinceFix.isValid())
                lost();
            if (!send(Ublox::setup(PeriodMs)))
                qCWarning(lcGnss) << "the receiver did not take its settings";
            m_sinceFix.start();
        }
        return got ? RestMs : LookMs;
    }

    // Reports each position in BYTES; true if there was one
    bool take(const QByteArray &bytes)
    {
        bool got = false;
        for (const Ublox::Message &m : m_parser.feed(bytes)) {
            if (m.cls == 0x05 && m.id == 0x00)
                qCWarning(lcGnss) << "the receiver refused its settings";
            if (!Ublox::isPvt(m))
                continue;
            got = true;
            const Ublox::Pvt p = Ublox::pvt(m);
            Gnss::Reading r;
            r.available = true;
            r.fix = p.fix;
            r.lat = p.lat;
            r.lon = p.lon;
            r.altitude = p.altitude;
            r.speed = p.speed;
            r.course = p.course;
            r.satellites = p.satellites;
            r.utc = p.utc;
            if (!m_wasAvailable)
                qCInfo(lcGnss) << "receiver sending";
            if (r.fix != m_hadFix)
                qCInfo(lcGnss) << (r.fix ? "fix" : "no fix") << r.satellites << "satellites";
            m_wasAvailable = true;
            m_hadFix = r.fix;
            emit reading(r);
        }
        return got;
    }

    void lost()
    {
        if (!m_wasAvailable)
            return;
        qCWarning(lcGnss) << "receiver stopped sending";
        m_wasAvailable = m_hadFix = false;
        emit reading({});
    }

    QTimer *m_timer = nullptr;
    Ublox::Parser m_parser;
    QElapsedTimer m_sinceFix;        // since a fix message, or since it was last set up
    int m_fd = -1;
    int m_failures = 0;
    bool m_replay = false;
    bool m_warned = false;
    bool m_wasAvailable = false;
    bool m_hadFix = false;
};

Gnss::Gnss(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<Gnss::Reading>();
    m_worker = new GnssWorker;
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::started, m_worker, &GnssWorker::start);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_worker, &GnssWorker::reading, this, [this](const Gnss::Reading &r) {
        const bool found = r.fix != m_r.fix || r.available != m_r.available;
        const bool status = found || r.satellites != m_r.satellites;
        m_r = r;
        if (status)
            emit statusChanged();
        emit updated();
        // A little under a second, so that it falls on every 25th reading
        if (found || !m_sinceSecond.isValid() || m_sinceSecond.elapsed() >= 980) {
            m_sinceSecond.start();
            emit second();
        }
    });
    m_thread.setObjectName(QStringLiteral("gnss"));
    m_thread.start();
}

Gnss::~Gnss()
{
    m_thread.quit();
    m_thread.wait();
}

#include "gnss.moc"
