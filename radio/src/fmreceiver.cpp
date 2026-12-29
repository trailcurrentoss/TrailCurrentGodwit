#include "fmreceiver.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

namespace fm {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr float kTwoPi = float(2 * kPi);

// Quality is measured over this many multiplex samples: 80 ms
constexpr int kBlock = kMpxRate * 80 / 1000;
// Multiplex scale: 75 kHz of deviation is 1.0
const float kDiscGain = float(kMpxRate / (2 * kPi * 75000.0));
// Taking frequency as the phase step between samples averages it over one
// sample, which scales a tone at f by sinc(f / rate): 0.955 at 38 kHz, while
// L+R loses almost nothing. Unless L-R is lifted back to match, the two no
// longer cancel and separation stops near 33 dB
const float kDiffGain = float((kPi * 38000.0 / kMpxRate) / std::sin(kPi * 38000.0 / kMpxRate));
// Pilot PLL: per sample, with a bandwidth of about 15 Hz
const float kPllOmega = float(2 * kPi * 15.0 / kMpxRate);
const float kPllAlpha = 2 * 0.707f * kPllOmega;
const float kPllBeta = kPllOmega * kPllOmega;
const float kPllCenter = float(2 * kPi * 19000.0 / kMpxRate);
const float kPllLimit = float(2 * kPi * 50.0 / kMpxRate);
// A pilot at the standard 9% of deviation reads 0.045 here
constexpr float kPilotNominal = 0.045f;
constexpr float kPilotOn = 0.018f;
constexpr float kPilotOff = 0.010f;
// Follows the lock detector over about 50 ms
const float kLockCoef = 1.0f / (kMpxRate * 0.05f);
// The stereo blend moves a little every audio sample, halving the distance to
// where it is heading every 80 ms block, as it did when it moved once a block.
// Moving once a block was a step in the level of L-R, heard as a click
const float kBlendCoef = float(1 - std::pow(0.5, 1.0 / (kAudioRate * 80 / 1000)));

// The noise band, 100 to 112 kHz: nothing a station sends reaches it. The 57 kHz
// RDS subcarrier ends near 60, and North American SCA subcarriers, often at 67
// and 92 kHz, end near 99. The multiplex is moved down by its centre, 106 kHz,
// which is 53/114 of the rate, so the mix repeats every 114 samples.
constexpr int kUsnPeriod = 114;
constexpr int kUsnCycles = 53;
// Then low-passed to +-6 kHz, falling to the stopband by 8: clear of an SCA's
// top at -7, and of the band's mirror, which the rate's Nyquist folds to 10..22
constexpr int kUsnTaps = 251;
constexpr double kUsnCutoffHz = 6500;
constexpr int kUsnDecimate = 8;

struct UsnMix
{
    float c[kUsnPeriod], s[kUsnPeriod];
    UsnMix()
    {
        for (int k = 0; k < kUsnPeriod; ++k) {
            const double a = 2 * kPi * kUsnCycles * k / kUsnPeriod;
            c[k] = float(std::cos(a));
            s[k] = float(-std::sin(a));
        }
    }
};
const UsnMix kUsnMix;

// The sidebands, 130 to 200 kHz from the station on each side: centred 165 kHz
// out, which is 11/76 of the I/Q rate. Low-passed to +-35 kHz and well down by
// 50, so the station's own signal, within about 115 kHz of it, stays out.
constexpr int kSbPeriod = 76;
constexpr int kSbCycles = 11;
constexpr int kSbTaps = 127;
constexpr double kSbCutoffHz = 35000;
// Only the power is wanted, which any rate of looking measures without bias
constexpr int kSbDecimate = 48;

struct SbMix
{
    float c[kSbPeriod], s[kSbPeriod];
    SbMix()
    {
        for (int k = 0; k < kSbPeriod; ++k) {
            const double a = 2 * kPi * kSbCycles * k / kSbPeriod;
            c[k] = float(std::cos(a));
            s[k] = float(std::sin(a));
        }
    }
};
const SbMix kSbMix;

// RDS block check: the generator polynomial and each block's offset word
constexpr uint32_t kRdsPoly = 0x5B9;
constexpr uint16_t kOffA = 0x0FC, kOffB = 0x198, kOffC = 0x168, kOffCp = 0x350, kOffD = 0x1B4;

uint32_t syndrome(uint32_t word)
{
    uint32_t rem = word & 0x3FFFFFF;
    for (int i = 25; i >= 10; --i)
        if ((rem >> i) & 1)
            rem ^= kRdsPoly << (i - 10);
    return rem & 0x3FF;
}

// Which block of a group this word is (C' counts as C), or -1
int blockIndex(uint32_t syn)
{
    switch (syn) {
    case kOffA: return 0;
    case kOffB: return 1;
    case kOffC:
    case kOffCp: return 2;
    case kOffD: return 3;
    default: return -1;
    }
}

// A character as sent, kept as RDS codes it until the whole name or text is
// in; anything that is not a character is a space
char rdsChar(unsigned c)
{
    return c >= 0x20 && c != 0x7F && c != 0xFF ? char(c) : ' ';
}

// The top half of RDS's character set, as ETSI TS 101 756 V1.6.1 Annex C lists it
// (identical, it says, to IEC 62106's basic RDS set). It was laid out by the EBU
// before Unicode and follows no other code page. FF is unassigned.
constexpr uint16_t kRdsHigh[128] = {
    0x00E1, 0x00E0, 0x00E9, 0x00E8, 0x00ED, 0x00EC, 0x00F3, 0x00F2, 0x00FA, 0x00F9, 0x00D1, 0x00C7, 0x015E, 0x00DF, 0x00A1, 0x0132,
    0x00E2, 0x00E4, 0x00EA, 0x00EB, 0x00EE, 0x00EF, 0x00F4, 0x00F6, 0x00FB, 0x00FC, 0x00F1, 0x00E7, 0x015F, 0x011F, 0x0131, 0x0133,
    0x00AA, 0x03B1, 0x00A9, 0x2030, 0x011E, 0x011B, 0x0148, 0x0151, 0x03C0, 0x20AC, 0x00A3, 0x0024, 0x2190, 0x2191, 0x2192, 0x2193,
    0x00BA, 0x00B9, 0x00B2, 0x00B3, 0x00B1, 0x0130, 0x0144, 0x0171, 0x00B5, 0x00BF, 0x00F7, 0x00B0, 0x00BC, 0x00BD, 0x00BE, 0x00A7,
    0x00C1, 0x00C0, 0x00C9, 0x00C8, 0x00CD, 0x00CC, 0x00D3, 0x00D2, 0x00DA, 0x00D9, 0x0158, 0x010C, 0x0160, 0x017D, 0x00D0, 0x013F,
    0x00C2, 0x00C4, 0x00CA, 0x00CB, 0x00CE, 0x00CF, 0x00D4, 0x00D6, 0x00DB, 0x00DC, 0x0159, 0x010D, 0x0161, 0x017E, 0x0111, 0x0140,
    0x00C3, 0x00C5, 0x00C6, 0x0152, 0x0177, 0x00DD, 0x00D5, 0x00D8, 0x00DE, 0x014A, 0x0154, 0x0106, 0x015A, 0x0179, 0x0166, 0x00F0,
    0x00E3, 0x00E5, 0x00E6, 0x0153, 0x0175, 0x00FD, 0x00F5, 0x00F8, 0x00FE, 0x014B, 0x0155, 0x0107, 0x015B, 0x017A, 0x0167, 0x0020,
};

void appendUtf8(std::string &out, unsigned cp)
{
    if (cp < 0x80) {
        out += char(cp);
    } else if (cp < 0x800) {
        out += char(0xC0 | (cp >> 6));
        out += char(0x80 | (cp & 0x3F));
    } else {
        out += char(0xE0 | (cp >> 12));
        out += char(0x80 | ((cp >> 6) & 0x3F));
        out += char(0x80 | (cp & 0x3F));
    }
}

std::string trimmed(const char *s, int n)
{
    int start = 0;
    while (start < n && s[start] == ' ')
        ++start;
    while (n > start && s[n - 1] == ' ')
        --n;
    return std::string(s + start, size_t(n - start));
}

} // namespace

std::string rdsToUtf8(const std::string &bytes)
{
    std::string out;
    out.reserve(bytes.size() * 2);
    for (const char ch : bytes) {
        const auto c = static_cast<unsigned char>(ch);
        unsigned cp;
        if (c < 0x20 || c == 0x7F)
            cp = ' ';
        else if (c >= 0x80)
            cp = kRdsHigh[c - 0x80];
        // Where RDS differs from ASCII
        else if (c == 0x24)
            cp = 0x00A4;
        else if (c == 0x5E)
            cp = 0x2015;
        else if (c == 0x60)
            cp = 0x2551;
        else if (c == 0x7E)
            cp = 0x00AF;
        else
            cp = c;
        appendUtf8(out, cp);
    }
    return out;
}

// ---------------------------------------------------------------- Fir

Fir::Fir(int taps, double cutoffHz, double rateHz)
    : m_n(taps), m_taps(size_t(taps)), m_buf(size_t(taps) * 2, 0.f)
{
    // Windowed sinc, Hamming; symmetric, so the delay line can run either way
    double sum = 0;
    const double fc = cutoffHz / rateHz;
    std::vector<double> h(static_cast<size_t>(taps));
    for (int i = 0; i < taps; ++i) {
        const double x = i - (taps - 1) / 2.0;
        const double sinc = std::abs(x) < 1e-9 ? 2 * fc : std::sin(2 * kPi * fc * x) / (kPi * x);
        h[size_t(i)] = sinc * (0.54 - 0.46 * std::cos(2 * kPi * i / (taps - 1)));
        sum += h[size_t(i)];
    }
    for (int i = 0; i < taps; ++i)
        m_taps[size_t(i)] = float(h[size_t(i)] / sum);
}

float Fir::output() const
{
    const float *t = m_taps.data();
    const float *b = m_buf.data() + m_pos;
    float s = 0;
    for (int i = 0; i < m_n; ++i)
        s += t[i] * b[i];
    return s;
}

void Fir::reset()
{
    std::fill(m_buf.begin(), m_buf.end(), 0.f);
    m_pos = 0;
}

// ---------------------------------------------------------------- Rds

void Rds::reset()
{
    *this = Rds();
}

// One complex sample at 8 per symbol. RDS is differentially coded biphase
// BPSK, locked to the pilot, so the carrier's phase holds still: squaring
// removes the data and gives the phase directly, with no loop to settle. The
// pi ambiguity left over does not matter to differential coding.
void Rds::sample(float i, float q)
{
    const float leak = 1.0f - 1.0f / (kRdsRate * 0.2f);
    m_ai = leak * m_ai + (i * i - q * q) * (1 - leak);
    m_aq = leak * m_aq + (2 * i * q) * (1 - leak);
    const float phase = 0.5f * std::atan2(m_aq, m_ai);
    const float r = i * std::cos(phase) + q * std::sin(phase);

    // Correlate the last symbol's worth with the biphase shape, + then -
    const int slot = m_n & 7;
    m_hist[slot] = r;
    float mf = 0;
    for (int k = 0; k < 4; ++k)
        mf += m_hist[(slot - k) & 7] * -1.0f + m_hist[(slot - k - 4) & 7];
    // Symbol timing: whichever of the 8 phases carries the most energy
    m_energy[slot] = 0.998f * m_energy[slot] + std::abs(mf);
    int best = 0;
    for (int k = 1; k < 8; ++k)
        if (m_energy[k] > m_energy[best])
            best = k;
    if (slot == best) {
        const int sym = mf > 0 ? 1 : 0;
        bit(sym ^ m_prev);
        m_prev = sym;
    }
    ++m_n;
}

void Rds::bit(int b)
{
    m_word = ((m_word << 1) | uint32_t(b)) & 0x3FFFFFF;
    ++m_bits;

    if (!m_synced) {
        // Two blocks the right distance apart and in the right order
        const int index = blockIndex(syndrome(m_word));
        if (index < 0)
            return;
        const uint64_t dist = m_bits - m_lastHit;
        if (m_lastIndex >= 0 && dist % 26 == 0 && dist <= 26 * 8
            && (m_lastIndex + int(dist / 26)) % 4 == index) {
            m_synced = true;
            m_bad = 0;
            m_left = 26;
            m_expect = (index + 1) % 4;
            std::memset(m_ok, 0, sizeof m_ok);
            if (index == 3)
                std::memset(m_ok, 0, sizeof m_ok);
        }
        m_lastHit = m_bits;
        m_lastIndex = index;
        return;
    }

    if (--m_left > 0)
        return;
    m_left = 26;
    const int index = m_expect;
    m_expect = (m_expect + 1) % 4;
    const uint32_t syn = syndrome(m_word);
    const bool good = blockIndex(syn) == index;
    m_ok[index] = good;
    if (good) {
        block(m_word, index);
        m_bad = std::max(0, m_bad - 1);
    } else if (++m_bad > 40) {
        m_synced = false;
        m_lastIndex = -1;
    }
    if (index == 3) {
        group();
        std::memset(m_ok, 0, sizeof m_ok);
    }
}

void Rds::block(uint32_t word, int index)
{
    m_blocks[index] = uint16_t(word >> 10);
    if (index == 0) {
        const uint16_t pi = m_blocks[0];
        // Twice running, as a block can pass its check by chance
        if (pi == m_piCandidate && pi != m_pi) {
            if (m_pi)
                forgetStation();
            m_pi = pi;
        }
        m_piCandidate = pi;
    }
}

void Rds::forgetStation()
{
    m_pty = -1;
    m_psSeen = 0;
    m_ps.clear();
    m_name.reset();
    m_textSeen = 0;
    m_textAb = -1;
    m_lastAddr = -1;
    m_text.clear();
}

void Rds::group()
{
    if (!m_ok[1])
        return;
    ++m_groups;
    const uint16_t b = m_blocks[1];
    const int type = b >> 12;
    const bool versionB = (b >> 11) & 1;
    m_pty = (b >> 5) & 31;

    // The station's name, two characters a group
    if (type == 0 && m_ok[3]) {
        const int seg = b & 3;
        m_psBuf[seg * 2] = rdsChar(m_blocks[3] >> 8);
        m_psBuf[seg * 2 + 1] = rdsChar(m_blocks[3] & 0xFF);
        m_psSeen |= 1u << seg;
        // A whole name at a time: stations that scroll text through it would
        // otherwise show a mix of the old and the new
        if (m_psSeen == 0xF) {
            m_ps = rdsToUtf8(trimmed(m_psBuf, 8));
            m_psSeen = 0;
            m_name.heard(m_ps, m_bits);
        }
    }

    // Radio text: what is on, four characters a group (two in version B)
    if (type == 2) {
        const int ab = (b >> 4) & 1;
        if (ab != m_textAb) {
            std::memset(m_textBuf, ' ', sizeof m_textBuf);
            m_textSeen = 0;
            m_textAb = ab;
            m_lastAddr = -1;
        }
        const int addr = b & 15;
        const int width = versionB ? 2 : 4;
        const int pos = addr * width;
        char chars[4];
        int have = 0;
        if (!versionB && m_ok[2]) {
            chars[0] = char(m_blocks[2] >> 8);
            chars[1] = char(m_blocks[2] & 0xFF);
            have = 2;
        }
        if (m_ok[3] && (versionB || have == 2)) {
            chars[have++] = char(m_blocks[3] >> 8);
            chars[have++] = char(m_blocks[3] & 0xFF);
        }
        if (have != width)
            return;
        // A carriage return ends the text early
        int end = -1;
        for (int k = 0; k < width; ++k) {
            const auto c = static_cast<unsigned char>(chars[k]);
            if (c == 0x0D) {
                end = pos + k;
                break;
            }
            m_textBuf[pos + k] = rdsChar(c);
            m_textSeen |= uint64_t(1) << (pos + k);
        }
        const bool wrapped = m_lastAddr >= 0 && addr <= m_lastAddr;
        const int lastEnd = (m_lastAddr + 1) * width;
        m_lastAddr = addr;
        if (end >= 0)
            publishText(end);
        else if (wrapped)
            publishText(lastEnd);
    }
}

void Rds::publishText(int length)
{
    length = std::min(length, 64);
    // Only once every character up to the end has arrived
    for (int k = 0; k < length; ++k)
        if (!((m_textSeen >> k) & 1))
            return;
    if (length > 0)
        m_text = rdsToUtf8(trimmed(m_textBuf, length));
}

std::string Rds::callSign() const
{
    return callSignFromPi(m_pi);
}

namespace {

// 3-letter calls have codes of their own: NRSC-4-B Table D.7, sorted by code
struct ThreeLetter
{
    uint16_t pi;
    char call[4];
};
constexpr ThreeLetter kThreeLetter[] = {
    { 0x9950, "KEX" }, { 0x9951, "KFH" }, { 0x9952, "KFI" }, { 0x9953, "KGA" }, { 0x9954, "KGO" }, { 0x9955, "KGU" },
    { 0x9956, "KGW" }, { 0x9957, "KGY" }, { 0x9958, "KID" }, { 0x9959, "KIT" }, { 0x995A, "KJR" }, { 0x995B, "KLO" },
    { 0x995C, "KLZ" }, { 0x995D, "KMA" }, { 0x995E, "KMJ" }, { 0x995F, "KNX" }, { 0x9960, "KOA" }, { 0x9964, "KQV" },
    { 0x9965, "KSL" }, { 0x9966, "KUJ" }, { 0x9967, "KVI" }, { 0x9968, "KWG" }, { 0x996B, "KYW" }, { 0x996D, "WBZ" },
    { 0x996E, "WDZ" }, { 0x996F, "WEW" }, { 0x9971, "WGL" }, { 0x9972, "WGN" }, { 0x9973, "WGR" }, { 0x9975, "WHA" },
    { 0x9976, "WHB" }, { 0x9977, "WHK" }, { 0x9978, "WHO" }, { 0x997A, "WIP" }, { 0x997B, "WJR" }, { 0x997C, "WKY" },
    { 0x997D, "WLS" }, { 0x997E, "WLW" }, { 0x9981, "WOC" }, { 0x9983, "WOL" }, { 0x9984, "WOR" }, { 0x9988, "WWJ" },
    { 0x9989, "WWL" }, { 0x9990, "KDB" }, { 0x9991, "KGB" }, { 0x9992, "KOY" }, { 0x9993, "KPQ" }, { 0x9994, "KSD" },
    { 0x9995, "KUT" }, { 0x9996, "KXL" }, { 0x9997, "KXO" }, { 0x9999, "WBT" }, { 0x999A, "WGH" }, { 0x999B, "WGY" },
    { 0x999C, "WHP" }, { 0x999D, "WIL" }, { 0x999E, "WMC" }, { 0x999F, "WMT" }, { 0x99A0, "WOI" }, { 0x99A1, "WOW" },
    { 0x99A2, "WRR" }, { 0x99A3, "WSB" }, { 0x99A4, "WSM" }, { 0x99A5, "KBW" }, { 0x99A6, "KCY" }, { 0x99A7, "KDF" },
    { 0x99AA, "KHQ" }, { 0x99AB, "KOB" }, { 0x99B3, "WIS" }, { 0x99B4, "WJW" }, { 0x99B5, "WJZ" }, { 0x99B9, "WRC" },
};

// The U.S. rule, NRSC-4-B D.7.1: K calls count up from 1000, W calls from 54A8.
// Codes a European receiver would misread are moved: P1 0 P3 P4 is sent as
// A P1 P3 P4, P1 P2 0 0 as A F P1 P2, and 1000..9000 take both moves, to AFA1..AFA9
std::string unitedStates(uint16_t pi)
{
    if (pi >= 0x9950 && pi <= 0x9EFF) {
        const auto *end = std::end(kThreeLetter);
        const auto *it = std::lower_bound(std::begin(kThreeLetter), end, pi,
                                          [](const ThreeLetter &t, uint16_t v) { return t.pi < v; });
        return it != end && it->pi == pi ? std::string(it->call) : std::string();
    }

    int code = pi;
    if ((pi & 0xFFF0) == 0xAFA0 && (pi & 0xF) >= 1 && (pi & 0xF) <= 9)
        code = (pi & 0xF) << 12;
    else if ((pi & 0xFF00) == 0xAF00)
        code = (pi & 0xFF) << 8;
    else if ((pi & 0xF000) == 0xA000)
        code = ((pi & 0x0F00) << 4) | (pi & 0xFF);
    // A code that should have been moved but was sent as it is follows no
    // rule, so it names no call
    else if ((pi & 0x0F00) == 0 || (pi & 0xFF) == 0)
        return {};

    char first;
    int n;
    if (code >= 0x1000 && code <= 0x54A7) {
        first = 'K';
        n = code - 0x1000;
    } else if (code >= 0x54A8 && code <= 0x994F) {
        first = 'W';
        n = code - 0x54A8;
    } else {
        return {};
    }
    const char out[4] = { first, char('A' + n / 676), char('A' + n / 26 % 26), char('A' + n % 26) };
    return std::string(out, 4);
}

// Canada has no rule in NRSC-4-B, but ISED hosts the calculator Canadian
// stations use, built by the CBC
// (ised-isde.canada.ca/site/spectrum-management-telecommunications/en/node/587).
// It counts CF, CH, CI, CJ and CK calls of 3 or 4 letters up from C101,
// skipping codes that end in 00, to CEC3; VOAR and VOCM follow. Counting back
// gives the call. Codes past VOCM go to low-power stations by their number,
// and the CBC's networks use B_02..B_09: neither names a call.
std::string canada(uint16_t pi)
{
    if (pi == 0xCEC4)
        return "VOAR";
    if (pi == 0xCEC5)
        return "VOCM";
    const int hi = pi >> 8, lo = pi & 0xFF;
    if (hi < 0xC1 || pi > 0xCEC3 || lo == 0)
        return {};
    const int k = (hi - 0xC1) * 255 + (lo - 1);
    const int r = k % 702;
    std::string call = { 'C', "FHIJK"[k / 702], char('A' + r / 27) };
    if (r % 27)
        call += char('A' + r % 27 - 1);
    return call;
}

} // namespace

std::string callSignFromPi(uint16_t pi)
{
    // Mexico's codes, F___, have no published rule
    if ((pi & 0xF000) == 0xC000)
        return canada(pi);
    return unitedStates(pi);
}

// ---------------------------------------------------------------- Receiver

Deemphasis Deemphasis::fit(double tauSeconds, double rateHz)
{
    // The pole is the analog one, sampled. Alone it falls too slowly near the
    // top of the band, about 1 dB short at 15 kHz, so a zero is placed where
    // it best evens out the error from 20 Hz to 15 kHz
    Deemphasis d;
    d.a = float(std::exp(-1 / (rateHz * tauSeconds)));
    auto worst = [&](double b) {
        Deemphasis t = d;
        t.b = float(b);
        t.g = (1 - t.a) / (1 - t.b);
        double w = 0;
        for (double hz = 20; hz <= 15000; hz += 100)
            w = std::max(w, std::abs(t.errorDb(tauSeconds, rateHz, hz)));
        return w;
    };
    double lo = -0.9, hi = 0.9;
    for (int i = 0; i < 60; ++i) {
        const double m1 = lo + (hi - lo) * 0.382, m2 = lo + (hi - lo) * 0.618;
        if (worst(m1) < worst(m2))
            hi = m2;
        else
            lo = m1;
    }
    d.b = float((lo + hi) / 2);
    d.g = (1 - d.a) / (1 - d.b);
    return d;
}

double Deemphasis::errorDb(double tauSeconds, double rateHz, double hz) const
{
    const double w = 2 * kPi * hz / rateHz;
    // |1 - b e^-jw|^2 / |1 - a e^-jw|^2
    const double num = 1 - 2 * b * std::cos(w) + double(b) * b;
    const double den = 1 - 2 * a * std::cos(w) + double(a) * a;
    const double digital = 10 * std::log10(double(g) * g * num / den);
    const double analog = -10 * std::log10(1 + std::pow(2 * kPi * hz * tauSeconds, 2));
    return digital - analog;
}

Receiver::Receiver(double tauSeconds)
    // Nearest neighbour 200 kHz away folds to 28 kHz at 228 kHz, so the stopband
    // has to start by 128 kHz
    : m_chanI(135, 114000, kIqRate)
    , m_chanQ(135, 114000, kIqRate)
    , m_usnI(kUsnTaps, kUsnCutoffHz, kMpxRate)
    , m_usnQ(kUsnTaps, kUsnCutoffHz, kMpxRate)
    , m_sblI(kSbTaps, kSbCutoffHz, kIqRate)
    , m_sblQ(kSbTaps, kSbCutoffHz, kIqRate)
    , m_sbuI(kSbTaps, kSbCutoffHz, kIqRate)
    , m_sbuQ(kSbTaps, kSbCutoffHz, kIqRate)
    // Flat to 15 kHz, and well down by the 19 kHz pilot
    , m_sum(189, 17000, kMpxRate)
    , m_diff(189, 17000, kMpxRate)
    , m_de(Deemphasis::fit(tauSeconds, kAudioRate))
    , m_rdsI(161, 2600, kMpxRate)
    , m_rdsQ(161, 2600, kMpxRate)
{
}

void Receiver::retune(int discardIqSamples)
{
    m_discard = discardIqSamples;
    m_chanI.reset();
    m_chanQ.reset();
    m_sum.reset();
    m_diff.reset();
    m_rdsI.reset();
    m_rdsQ.reset();
    m_usnI.reset();
    m_usnQ.reset();
    m_usnPhase = m_decUsn = 0;
    m_sblI.reset();
    m_sblQ.reset();
    m_sbuI.reset();
    m_sbuQ.reset();
    m_sbPhase = m_decSb = 0;
    m_rds.reset();
    m_decIq = m_decAudio = m_decRds = 0;
    m_prevI = m_prevQ = 0;
    m_sumMag = m_sumPow = m_sumMpx = m_sumMpx2 = 0;
    m_sumUsn = 0;
    m_usnN = 0;
    m_sumSbl = m_sumSbu = 0;
    m_sbN = 0;
    m_blockN = 0;
    m_measured = 0;
    m_hold = 0;
    m_quality = Quality();
    m_bp1 = m_bp2 = m_bpy1 = m_bpy2 = 0;
    m_theta = 0;
    m_freq = 0;
    m_lockI = m_lockQ = 0;
    m_deL = m_deR = m_deInL = m_deInR = 0;
    m_dcInL = m_dcInR = m_dcOutL = m_dcOutR = 0;
    m_blendNow = m_blendTarget = 0;
    m_gainNow = 0;
    m_gainTarget = 0;
}

void Receiver::holdMeasurement(int iqSamples)
{
    // A block begun at the old gain would mix the two levels
    m_sumMag = m_sumPow = m_sumMpx = m_sumMpx2 = 0;
    m_sumUsn = 0;
    m_usnN = 0;
    m_sumSbl = m_sumSbu = 0;
    m_sbN = 0;
    m_blockN = 0;
    m_hold = iqSamples / (kIqRate / kMpxRate);
}

void Receiver::process(const uint8_t *iq, size_t bytes, std::vector<int16_t> &pcm)
{
    for (size_t k = 0; k + 1 < bytes; k += 2) {
        float i = (float(iq[k]) - 127.5f) / 127.5f;
        float q = (float(iq[k + 1]) - 127.5f) / 127.5f;

        // Multiply by e^(-j pi n / 2), bringing the station at +fs/4 to zero
        float mi, mq;
        switch (m_mix) {
        case 0: mi = i;  mq = q;  break;
        case 1: mi = q;  mq = -i; break;
        case 2: mi = -i; mq = -q; break;
        default: mi = -q; mq = i; break;
        }
        m_mix = (m_mix + 1) & 3;

        if (m_discard > 0) {
            --m_discard;
            // The audio keeps flowing, silent, so the player does not run dry
            if (++m_decIq == 20) {
                m_decIq = 0;
                pcm.push_back(0);
                pcm.push_back(0);
            }
            if (m_discard == 0)
                m_decIq = 0;
            continue;
        }

        m_chanI.push(mi);
        m_chanQ.push(mq);

        // Either side of the channel: (mi + j mq) e^(-+ j w n) brings each band to zero
        {
            const float c = kSbMix.c[m_sbPhase], s = kSbMix.s[m_sbPhase];
            m_sbuI.push(mi * c + mq * s);
            m_sbuQ.push(mq * c - mi * s);
            m_sblI.push(mi * c - mq * s);
            m_sblQ.push(mq * c + mi * s);
            if (++m_sbPhase == kSbPeriod)
                m_sbPhase = 0;
            if (++m_decSb == kSbDecimate) {
                m_decSb = 0;
                if (m_hold == 0) {
                    const float ui = m_sbuI.output(), uq = m_sbuQ.output();
                    const float li = m_sblI.output(), lq = m_sblQ.output();
                    m_sumSbu += ui * ui + uq * uq;
                    m_sumSbl += li * li + lq * lq;
                    ++m_sbN;
                }
            }
        }
        if (++m_decIq < 5)
            continue;
        m_decIq = 0;
        mpxSample(m_chanI.output(), m_chanQ.output());

        if (m_decAudio != 0)
            continue;
        const float s = m_sum.output();
        m_blendNow += (m_blendTarget - m_blendNow) * kBlendCoef;
        const float d = m_diff.output() * m_blendNow;
        float l = s + d, r = s - d;

        // De-emphasis
        m_deL = m_de.a * m_deL + m_de.g * (l - m_de.b * m_deInL);
        m_deR = m_de.a * m_deR + m_de.g * (r - m_de.b * m_deInR);
        m_deInL = l;
        m_deInR = r;

        // Any frequency error between tuner and station comes out as DC
        const float outL = m_deL - m_dcInL + 0.999f * m_dcOutL;
        const float outR = m_deR - m_dcInR + 0.999f * m_dcOutR;
        m_dcInL = m_deL;
        m_dcInR = m_deR;
        m_dcOutL = outL;
        m_dcOutR = outR;

        // Fades in and out over about 40 ms
        m_gainNow += (m_gainTarget - m_gainNow) * 0.0005f;
        const float g = m_silent ? 0.f : m_gainNow;
        pcm.push_back(int16_t(std::clamp(outL * g * 29000.f, -32767.f, 32767.f)));
        pcm.push_back(int16_t(std::clamp(outR * g * 29000.f, -32767.f, 32767.f)));
    }
}

void Receiver::mpxSample(float zi, float zq)
{
    // Envelope: an FM carrier's is steady, noise's is not
    const float pow = zi * zi + zq * zq;
    if (m_hold == 0) {
        m_sumPow += pow;
        m_sumMag += std::sqrt(pow);
    }

    // Frequency, as the phase step from the sample before
    const float re = zi * m_prevI + zq * m_prevQ;
    const float im = zq * m_prevI - zi * m_prevQ;
    m_prevI = zi;
    m_prevQ = zq;
    const float mpx = std::atan2(im, re) * kDiscGain;
    if (m_hold == 0) {
        m_sumMpx += mpx;
        m_sumMpx2 += mpx * mpx;
        if (m_blockN == 0)
            m_mpxMax = m_mpxMin = mpx;
        m_mpxMax = std::max(m_mpxMax, mpx);
        m_mpxMin = std::min(m_mpxMin, mpx);
    }

    // The noise band, as power: the mix keeps one side of it, so half
    m_usnI.push(mpx * kUsnMix.c[m_usnPhase]);
    m_usnQ.push(mpx * kUsnMix.s[m_usnPhase]);
    if (++m_usnPhase == kUsnPeriod)
        m_usnPhase = 0;
    if (++m_decUsn == kUsnDecimate) {
        m_decUsn = 0;
        if (m_hold == 0) {
            const float ui = m_usnI.output(), uq = m_usnQ.output();
            m_sumUsn += ui * ui + uq * uq;
            ++m_usnN;
        }
    }

    // Narrow bandpass at the pilot: 200 Hz wide, around 19 kHz
    static const double w0 = 2 * kPi * 19000.0 / kMpxRate;
    static const double al = std::sin(w0) / (2 * 95.0);
    static const float b0 = float(al / (1 + al));
    static const float a1 = float(-2 * std::cos(w0) / (1 + al));
    static const float a2 = float((1 - al) / (1 + al));
    const float bp = b0 * (mpx - m_bp2) - a1 * m_bpy1 - a2 * m_bpy2;
    m_bp2 = m_bp1;
    m_bp1 = mpx;
    m_bpy2 = m_bpy1;
    m_bpy1 = bp;

    // Pilot is A sin(phi); the PLL holds theta on phi
    const float sn = std::sin(m_theta), cs = std::cos(m_theta);
    const float err = bp * cs / kPilotNominal;
    m_freq = std::clamp(m_freq + kPllBeta * err, -kPllLimit, kPllLimit);
    m_theta += kPllCenter + m_freq + kPllAlpha * err;
    if (m_theta >= kTwoPi)
        m_theta -= kTwoPi;
    else if (m_theta < 0)
        m_theta += kTwoPi;
    m_lockI += (bp * sn - m_lockI) * kLockCoef;
    m_lockQ += (bp * cs - m_lockQ) * kLockCoef;

    // 38 and 57 kHz from the pilot's phase
    const float s2 = 2 * sn * cs, c2 = cs * cs - sn * sn;
    const float s3 = s2 * cs + c2 * sn, c3 = c2 * cs - s2 * sn;

    m_sum.push(mpx);
    m_diff.push(mpx * (2 * kDiffGain) * s2);
    m_rdsI.push(mpx * 2 * c3);
    m_rdsQ.push(mpx * -2 * s3);

    m_decAudio = (m_decAudio + 1) & 3;
    if (++m_decRds == 24) {
        m_decRds = 0;
        m_rds.sample(m_rdsI.output(), m_rdsQ.output());
    }

    if (m_hold > 0)
        --m_hold;
    else if (++m_blockN >= kBlock)
        endBlock();
}

void Receiver::endBlock()
{
    const double n = m_blockN;
    const double mean = m_sumMag / n;
    const double var = std::max(0.0, m_sumPow / n - mean * mean);
    const double cv = mean > 1e-6 ? std::sqrt(var) / mean : 1.0;
    // A carrier with noise on it: cv = 1 / sqrt(2 SNR). Noise alone reads about
    // 3 dB, as its envelope has a cv of 0.52.
    const double snr = cv > 1e-4 ? 20 * std::log10(1 / (cv * std::sqrt(2.0))) : 60.0;
    m_quality.snrDb = float(std::clamp(snr, 0.0, 60.0));

    const double mpxMean = m_sumMpx / n;
    m_quality.mpxRms = float(std::sqrt(std::max(0.0, m_sumMpx2 / n - mpxMean * mpxMean)));

    m_quality.wamPct = float(cv * 100);
    m_quality.offsetKhz = float(mpxMean * 75);
    m_quality.devKhz = float((m_mpxMax - m_mpxMin) / 2 * 75);
    const double usnPow = m_usnN ? 2 * m_sumUsn / m_usnN : 0;
    m_quality.usnDb = usnPow > 1e-10 ? float(10 * std::log10(usnPow)) : -100.f;

    // Relative to the channel's own power, which is the station's
    const double chan = m_sumPow / n;
    const auto dbc = [chan](double sum, int count) {
        const double p = count ? sum / count : 0;
        return chan > 1e-12 && p > 1e-12 ? float(std::max(-100.0, 10 * std::log10(p / chan))) : -100.f;
    };
    m_quality.sblDbc = dbc(m_sumSbl, m_sbN);
    m_quality.sbuDbc = dbc(m_sumSbu, m_sbN);

    if (!m_quality.pilot && m_lockI > kPilotOn && std::abs(m_lockQ) < 0.5f * m_lockI)
        m_quality.pilot = true;
    else if (m_quality.pilot && m_lockI < kPilotOff)
        m_quality.pilot = false;

    // As the signal weakens: blend to mono, which is far less noisy, then fade.
    // A real station's own wide peaks ripple the envelope too, so even a strong
    // one reads under 20 dB; these thresholds are set from those.
    m_blendTarget = m_quality.pilot ? std::clamp((m_quality.snrDb - 10.f) / 6.f, 0.f, 1.f) : 0.f;
    m_quality.blend = m_blendNow;
    m_gainTarget = std::clamp((m_quality.snrDb - 6.f) / 6.f, 0.03f, 1.f);

    m_sumMag = m_sumPow = m_sumMpx = m_sumMpx2 = 0;
    m_sumUsn = 0;
    m_usnN = 0;
    m_sumSbl = m_sumSbu = 0;
    m_sbN = 0;
    m_blockN = 0;
    ++m_measured;
}

} // namespace fm
