#pragma once

// Which of the names a station sends in its PS can be shown as its name.
//
// The PS was meant to be a station's fixed 8-character name: IEC 62106 forbids
// changing it, and NRSC-4-B does not support song data in it (NRSC-G300-C
// 6.9). Many U.S. stations scroll song titles or slogans through it all the
// same, a frame at a time. A name that keeps changing draws the driver's eye,
// so a PS is shown only once it has held still, and a station seen changing
// its PS never has it shown, even if a frame later holds still (a fragment of
// a song can sit through a long ad break).
//
// Time is counted in RDS bits, 1187.5 a second, so the rules can be tested
// exactly.

#include <cstdint>
#include <deque>
#include <string>

namespace fm {

class StationName
{
public:
    static constexpr double kBitsPerSecond = 19000.0 / 16;
    // A PS this long unchanged is the station's name
    static constexpr uint64_t kSteadyBits = uint64_t(15 * kBitsPerSecond);
    // More changes than this in this long, and the station is changing its PS
    static constexpr uint64_t kWindowBits = uint64_t(60 * kBitsPerSecond);
    static constexpr int kMaxChanges = 2;

    void reset() { *this = StationName(); }

    // A complete PS, as just assembled, at this time
    void heard(const std::string &ps, uint64_t bit)
    {
        // A frame counts once it arrives the same twice running, as NRSC-G300-C
        // asks of receivers. A block can pass its check by chance, and a frame
        // assembled while the station changes its PS is half old, half new.
        const bool confirmed = ps == m_last;
        m_last = ps;
        if (ps != m_candidate) {
            // Anything else heard means the candidate has not held still
            m_since = bit;
            if (!confirmed)
                return;
            if (!m_candidate.empty()) {
                m_changes.push_back(bit);
                while (!m_changes.empty() && bit - m_changes.front() > kWindowBits)
                    m_changes.pop_front();
                if (int(m_changes.size()) > kMaxChanges) {
                    m_changing = true;
                    m_name.clear();
                }
            }
            m_candidate = ps;
            return;
        }
        if (!m_changing && !ps.empty() && bit - m_since >= kSteadyBits)
            m_name = ps;
    }

    // The station's name: a PS that has held still, or empty
    const std::string &name() const { return m_name; }
    // The station has been seen changing its PS, so it has no name from it
    bool changing() const { return m_changing; }

private:
    std::string m_last;        // the frame assembled last
    std::string m_candidate;   // the frame confirmed last
    uint64_t m_since = 0;      // when it was first heard, or anything else last was
    std::deque<uint64_t> m_changes;
    bool m_changing = false;
    std::string m_name;
};

} // namespace fm
