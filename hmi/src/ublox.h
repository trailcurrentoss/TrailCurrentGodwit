#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QList>

// u-blox's UBX protocol, as much of it as the NEO-M9N driver (gnss.cpp) needs:
// building a message, finding messages in a stream of bytes, and reading the
// one that carries the position (UBX-NAV-PVT).
namespace Ublox {

struct Message {
    quint8 cls = 0;
    quint8 id = 0;
    QByteArray payload;
};

// A message ready to send: header, length, payload and checksum
QByteArray frame(quint8 cls, quint8 id, const QByteArray &payload);

// Sets the receiver to one UBX-NAV-PVT a period, on I2C, UBX only, tuned for a
// road vehicle. Kept in RAM: sent again each time the receiver starts.
QByteArray setup(int periodMs);

// One UBX-NAV-PVT
struct Pvt {
    bool fix = false;              // a 2D or 3D fix within the receiver's limits
    double lat = 0, lon = 0;       // degrees
    double altitude = 0;           // metres above sea level
    double speed = 0;              // mph over the ground
    double course = 0;             // degrees from north, of travel
    int satellites = 0;            // used in the fix
    QDateTime utc;                 // to the millisecond; invalid until known
};

inline bool isPvt(const Message &m) { return m.cls == 0x01 && m.id == 0x07 && m.payload.size() >= 92; }
Pvt pvt(const Message &m);

// Takes bytes as they come and gives back the whole messages in them. Bytes
// that are no part of one, and messages that fail their checksum, are dropped.
class Parser
{
public:
    QList<Message> feed(const QByteArray &bytes);

private:
    QByteArray m_buf;
};

}
