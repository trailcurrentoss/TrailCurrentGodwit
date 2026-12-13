#pragma once

// godwit-radio's gain. The R820T's own automatic gain lowers the level at
// which it overloads by about 10 dB (HB9AJG's 2013 measurements), so the tuner
// runs at a fixed gain from its table, and this picks which from how hard the
// 8-bit converter is being driven: down at once when it clips or runs hot, up
// one step only after a while of running quiet.
//
// The thresholds are starting points from the literature, to be checked on
// the air.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace fm {

// How hard the converter was driven over some run of raw I/Q bytes
struct Drive
{
    uint64_t bytes = 0;
    uint64_t clipped = 0;   // at 0 or 255
    double sumSq = 0;       // of each byte as -1..1

    void add(const uint8_t *iq, size_t n)
    {
        for (size_t k = 0; k < n; ++k) {
            const uint8_t b = iq[k];
            clipped += (b == 0 || b == 255);
            const double v = (b - 127.5) / 127.5;
            sumSq += v * v;
        }
        bytes += n;
    }

    // Another run's count, so one count can feed more than one reader
    void add(const Drive &other)
    {
        bytes += other.bytes;
        clipped += other.clipped;
        sumSq += other.sumSq;
    }

    double clipFraction() const { return bytes ? double(clipped) / double(bytes) : 0.0; }

    // 0 dBFS is every byte at full scale
    double rmsDbfs() const { return bytes && sumSq > 0 ? 10 * std::log10(sumSq / double(bytes)) : -100.0; }

    // The quality line's level: rmsDbfs() less the tuner's gain, so that one
    // station can be compared with another; as it is when the gain is not
    // known (gainTenths < 0)
    double levelDb(int gainTenths) const { return rmsDbfs() - (gainTenths >= 0 ? gainTenths / 10.0 : 0.0); }
};

class GainControl
{
public:
    // Over this fraction of bytes clipped, or this hot, the gain comes down
    static constexpr double kClipLimit = 1e-4;
    static constexpr double kHotDbfs = -10;
    // By about this much at a time, so a strong station is out of overload in
    // a step or two
    static constexpr int kDownTenths = 60;
    // Up one step after this long with nothing clipped, this quiet
    static constexpr double kQuietDbfs = -25;
    static constexpr int kQuietMs = 2500;

    // gains: the tuner's table in tenths of a dB (rtlsdr_get_tuner_gains);
    // starts at the entry nearest startTenths
    GainControl(std::vector<int> gains, int startTenths)
        : m_gains(std::move(gains))
    {
        std::sort(m_gains.begin(), m_gains.end());
        for (size_t k = 0; k < m_gains.size(); ++k)
            if (std::abs(m_gains[k] - startTenths) < std::abs(m_gains[m_at] - startTenths))
                m_at = k;
    }

    bool empty() const { return m_gains.empty(); }
    // In tenths of a dB
    int gain() const { return m_gains.empty() ? 0 : m_gains[m_at]; }

    // Every 100 to 250 ms, with what the converter saw since the last call and
    // how long that was. True when the gain has changed: set the tuner to
    // gain(), and start the next Drive afresh.
    bool update(const Drive &d, int ms)
    {
        if (m_gains.empty() || d.bytes == 0)
            return false;
        // What came in since a change was partly at the old gain
        if (m_settling) {
            m_settling = false;
            return false;
        }

        if (d.clipFraction() > kClipLimit || d.rmsDbfs() > kHotDbfs) {
            m_quietMs = 0;
            size_t to = m_at;
            while (to > 0 && m_gains[m_at] - m_gains[to] < kDownTenths)
                --to;
            return moveTo(to);
        }

        if (d.clipped == 0 && d.rmsDbfs() < kQuietDbfs) {
            m_quietMs += ms;
            if (m_quietMs >= kQuietMs) {
                m_quietMs = 0;
                return moveTo(std::min(m_at + 1, m_gains.size() - 1));
            }
        } else {
            m_quietMs = 0;
        }
        return false;
    }

private:
    bool moveTo(size_t to)
    {
        if (to == m_at)
            return false;
        m_at = to;
        m_settling = true;
        return true;
    }

    std::vector<int> m_gains;
    size_t m_at = 0;
    int m_quietMs = 0;
    bool m_settling = false;
};

} // namespace fm
