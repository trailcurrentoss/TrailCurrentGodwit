#include "ublox.h"

#include <QTimeZone>
#include <QtEndian>

#include <cmath>

namespace Ublox {

namespace {

constexpr int MaxPayload = 1024;      // longer than anything the setup asks for: a false start
constexpr double MphPerMmS = 1 / 447.04;

// The two checksum bytes, over the class, id, length and payload
std::pair<char, char> checksum(const char *p, qsizetype n)
{
    quint8 a = 0, b = 0;
    for (qsizetype i = 0; i < n; ++i) {
        a += quint8(p[i]);
        b += a;
    }
    return { char(a), char(b) };
}

template<typename T>
void put(QByteArray &out, T v)
{
    char b[sizeof(T)];
    qToLittleEndian(v, b);
    out.append(b, sizeof(T));
}

template<typename T>
T at(const QByteArray &p, int offset)
{
    return qFromLittleEndian<T>(p.constData() + offset);
}

}

QByteArray frame(quint8 cls, quint8 id, const QByteArray &payload)
{
    QByteArray out("\xb5\x62", 2);
    out.append(char(cls)).append(char(id));
    put<quint16>(out, quint16(payload.size()));
    out.append(payload);
    const auto [a, b] = checksum(out.constData() + 2, out.size() - 2);
    out.append(a).append(b);
    return out;
}

QByteArray setup(int periodMs)
{
    // UBX-CFG-VALSET: version 0, RAM layer, then key and value pairs
    QByteArray p("\x00\x01\x00\x00", 4);
    put<quint32>(p, 0x10720001); p.append('\x01');               // CFG-I2COUTPROT-UBX on
    put<quint32>(p, 0x10720002); p.append('\x00');               // CFG-I2COUTPROT-NMEA off
    put<quint32>(p, 0x20910006); p.append('\x01');               // CFG-MSGOUT-UBX_NAV_PVT_I2C every fix
    put<quint32>(p, 0x30210001); put<quint16>(p, quint16(periodMs)); // CFG-RATE-MEAS
    put<quint32>(p, 0x30210002); put<quint16>(p, 1);             // CFG-RATE-NAV: a fix from every measurement
    put<quint32>(p, 0x20110021); p.append('\x04');               // CFG-NAVSPG-DYNMODEL automotive
    return frame(0x06, 0x8a, p);
}

Pvt pvt(const Message &m)
{
    const QByteArray &p = m.payload;
    Pvt r;
    const quint8 type = at<quint8>(p, 20), flags = at<quint8>(p, 21), valid = at<quint8>(p, 11);
    r.fix = type >= 2 && type <= 4 && (flags & 0x01);
    r.satellites = at<quint8>(p, 23);
    r.lon = at<qint32>(p, 24) * 1e-7;
    r.lat = at<qint32>(p, 28) * 1e-7;
    r.altitude = at<qint32>(p, 36) / 1000.0;
    r.speed = at<qint32>(p, 60) * MphPerMmS;
    r.course = at<qint32>(p, 64) * 1e-5;
    // Date, time, and the leap seconds all known
    if ((valid & 0x07) == 0x07) {
        const QDateTime t(QDate(at<quint16>(p, 4), at<quint8>(p, 6), at<quint8>(p, 7)),
                          QTime(at<quint8>(p, 8), at<quint8>(p, 9), std::min<int>(at<quint8>(p, 10), 59)), QTimeZone::UTC);
        // The fraction runs a little either side of the second
        if (t.isValid())
            r.utc = t.addMSecs(qRound64(at<qint32>(p, 16) / 1e6));
    }
    return r;
}

QList<Message> Parser::feed(const QByteArray &bytes)
{
    m_buf += bytes;
    QList<Message> out;
    qsizetype i = 0;
    while (true) {
        i = m_buf.indexOf('\xb5', i);
        if (i < 0) {
            m_buf.clear();
            return out;
        }
        if (m_buf.size() - i < 6)
            break;
        const quint16 len = qFromLittleEndian<quint16>(m_buf.constData() + i + 4);
        if (m_buf.at(i + 1) != '\x62' || len > MaxPayload) {
            ++i;
            continue;
        }
        if (m_buf.size() - i < len + 8)
            break;
        const auto [a, b] = checksum(m_buf.constData() + i + 2, len + 4);
        if (a != m_buf.at(i + 6 + len) || b != m_buf.at(i + 7 + len)) {
            ++i;
            continue;
        }
        out.append({ quint8(m_buf.at(i + 2)), quint8(m_buf.at(i + 3)), m_buf.mid(i + 6, len) });
        i += len + 8;
    }
    m_buf.remove(0, i);
    return out;
}

}
