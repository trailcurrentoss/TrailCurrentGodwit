#pragma once

#include <QByteArray>
#include <QtGlobal>

#include <algorithm>
#include <cmath>

// EXPERIMENTAL: the Ambient Lighting app's frame, for the Tributary dev board.
//
// Tributary is a development module. Its LED command is deliberately NOT in
// TrailCurrent.dbc, so it is built here by hand. A dedicated ambient lighting
// module will replace it, with its own name and messages; when it does, this
// file is the only thing that changes. The app's setting (on, brightness,
// rainbow, hue, saturation) stays the same.
//
// TributaryLedCommand, 0x6F0 + the board's address (0-2, set when its firmware
// is built), DLC 5 (TrailCurrentTributary main/tributary_can_ids.h):
//   byte 0  mode: 0 solid, 1 rainbow spread over the strip
//   byte 1  red     } solid only; 0 for rainbow
//   byte 2  green   }
//   byte 3  blue    }
//   byte 4  brightness, 0 = off
// Tributary sends nothing back.
namespace Tributary {

constexpr quint32 LedCommandBase = 0x6F0;
constexpr int Address = 0;
constexpr quint32 LedCommandId = LedCommandBase + Address;

struct Rgb { quint8 r, g, b; };

// A hue (degrees, red at 0) and saturation (0 white - 1 full colour) at full
// value. Brightness is sent on its own.
inline Rgb hsv(double hue, double sat)
{
    const double h = std::fmod(std::fmod(hue, 360.0) + 360.0, 360.0) / 60.0;
    const double s = std::clamp(sat, 0.0, 1.0);
    const double x = s * (1 - std::abs(std::fmod(h, 2.0) - 1)), m = 1 - s;
    double r = 0, g = 0, b = 0;
    switch (int(h)) {
    case 0: r = s; g = x; break;
    case 1: r = x; g = s; break;
    case 2: g = s; b = x; break;
    case 3: g = x; b = s; break;
    case 4: r = x; b = s; break;
    default: r = s; b = x; break;
    }
    const auto byte = [m](double v) { return quint8(std::lround((v + m) * 255)); };
    return { byte(r), byte(g), byte(b) };
}

// The five data bytes for the setting. Off is all zeros.
inline QByteArray ledCommand(bool on, int percent, bool rainbow, double hue, double sat)
{
    const int level = on ? int(std::lround(std::clamp(percent, 0, 100) * 255 / 100.0)) : 0;
    if (level == 0)
        return QByteArray(5, '\0');
    const Rgb c = rainbow ? Rgb { 0, 0, 0 } : hsv(hue, sat);
    QByteArray d(5, '\0');
    d[0] = char(rainbow ? 1 : 0);
    d[1] = char(c.r);
    d[2] = char(c.g);
    d[3] = char(c.b);
    d[4] = char(level);
    return d;
}

}
