#pragma once

#include "stationname.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Broadcast FM from raw I/Q: stereo audio, RDS and a measure of signal quality.
//
// Rates are chosen so every clock in the signal lands on a whole number of
// samples. The stereo pilot is 19 kHz and RDS symbols are pilot / 16, so at
// 228 kHz the pilot is 12 samples and at 9.5 kHz a symbol is 8.
//
//   1.14 MS/s I/Q -> (mix by fs/4, channel filter, / 5) -> 228 kHz
//   228 kHz       -> discriminator                      -> multiplex
//   multiplex     -> (/ 4)  -> 57 kHz stereo audio
//   multiplex     -> (/ 24) -> 9.5 kHz RDS
namespace fm {

constexpr int kIqRate = 1140000;
constexpr int kMpxRate = kIqRate / 5;
constexpr int kAudioRate = kMpxRate / 4;
constexpr int kRdsRate = kMpxRate / 24;
// The tuner sits this far below the station, clear of its DC spike
constexpr int kOffsetHz = kIqRate / 4;

// De-emphasis time constants: 75 us in the Americas and South Korea, 50 us
// elsewhere. Only 75 us is in use.
constexpr double kDeemphasis75us = 75e-6;
constexpr double kDeemphasis50us = 50e-6;

// The de-emphasis filter: one pole and one zero at the audio rate, fitted to
// the analog curve 1 / sqrt(1 + (2 pi f tau)^2) across the audio band.
// y = a y' + g (x - b x')
struct Deemphasis
{
    float a = 0, b = 0, g = 1;

    static Deemphasis fit(double tauSeconds, double rateHz);
    // How far its gain at hz is from the analog curve's, in dB
    double errorDb(double tauSeconds, double rateHz, double hz) const;
};

class Fir
{
public:
    Fir(int taps, double cutoffHz, double rateHz);
    void push(float x)
    {
        m_pos = m_pos == 0 ? m_n - 1 : m_pos - 1;
        m_buf[m_pos] = x;
        m_buf[m_pos + m_n] = x;
    }
    float output() const;
    void reset();

private:
    int m_n;
    int m_pos = 0;
    std::vector<float> m_taps;
    std::vector<float> m_buf;
};

// The call sign a North American PI code encodes, or empty when it encodes none.
// Many U.S. stations' PI codes don't follow their call letters (NRSC-G300-C
// 5.1), so this is a guess to fall back on, not a station's name.
std::string callSignFromPi(uint16_t pi);

// Decodes RDS (RBDS in North America) from the 57 kHz subcarrier moved to baseband
class Rds
{
public:
    void reset();
    void sample(float i, float q);

    uint16_t pi() const { return m_pi; }
    int pty() const { return m_pty; }
    // The PS as last received. Many stations scroll text through it, so this
    // is not a name to show: see name().
    const std::string &ps() const { return m_ps; }
    // The PS once it has held still (stationname.h), or empty
    const std::string &name() const { return m_name.name(); }
    // The station has been seen changing its PS
    bool changingPs() const { return m_name.changing(); }
    const std::string &text() const { return m_text; }
    // The call sign a North American station's PI encodes, or empty
    std::string callSign() const;
    uint64_t groups() const { return m_groups; }

private:
    void bit(int b);
    void block(uint32_t word, int index);
    void group();
    void publishText(int length);
    // A different station on the same frequency: what the last one sent is not its
    void forgetStation();

    // Carrier phase and symbol timing
    float m_ai = 0, m_aq = 0;
    float m_hist[8] = {};
    int m_n = 0;
    float m_energy[8] = {};
    int m_prev = 0;

    // Block sync
    uint32_t m_word = 0;
    uint64_t m_bits = 0;
    uint64_t m_lastHit = 0;
    int m_lastIndex = -1;
    bool m_synced = false;
    int m_left = 0;
    int m_expect = 0;
    int m_bad = 0;

    // The group being collected: blocks A, B, C, D
    uint16_t m_blocks[4] = {};
    bool m_ok[4] = {};

    // Decoded
    uint16_t m_pi = 0, m_piCandidate = 0;
    int m_pty = -1;
    char m_psBuf[8] = {};
    unsigned m_psSeen = 0;
    std::string m_ps;
    StationName m_name;
    char m_textBuf[64] = {};
    uint64_t m_textSeen = 0;
    int m_textAb = -1;
    int m_lastAddr = -1;
    std::string m_text;
    uint64_t m_groups = 0;
};

// Text in RDS's own 8-bit character set (the EBU Latin set of IEC 62106,
// listed in ETSI TS 101 756 Annex C) as UTF-8. Control codes and unassigned
// codes become spaces.
std::string rdsToUtf8(const std::string &bytes);

struct Quality
{
    float snrDb = 0;    // carrier to noise, from how steady the envelope is
    float mpxRms = 0;   // modulation; 1 is full deviation
    bool pilot = false;
    float blend = 0;    // 0 mono .. 1 full stereo

    // For the quality line, each over the last block. Physical units only, so
    // a change of rate leaves them as they are.
    // Noise: the multiplex's RMS between 100 and 112 kHz, above everything a
    // station sends, in dB relative to 75 kHz deviation (NXP's USN)
    float usnDb = -100;
    // Multipath: the envelope's ripple, as a percentage of its mean (NXP's WAM)
    float wamPct = 0;
    // Positive when the station is above the frequency tuned
    float offsetKhz = 0;
    // Peak deviation
    float devKhz = 0;
    // The power 130 to 200 kHz below and above the station, before the channel
    // filter, in dB relative to the channel: where an IBOC station's digital
    // sidebands are, and where a neighbour 200 kHz away reaches in. Nothing
    // is decoded.
    float sblDbc = -100, sbuDbc = -100;
};

class Receiver
{
public:
    // tauSeconds: the de-emphasis time constant
    explicit Receiver(double tauSeconds = kDeemphasis75us);

    // After a retune: forget the old station and ignore this many samples,
    // which were already on their way when the tuner moved
    void retune(int discardIqSamples);

    // After a change of the tuner's gain: start the measurement afresh and
    // leave out this many samples, so the step in the envelope is not read as
    // a poor signal. The audio carries on, as FM does not depend on the level.
    void holdMeasurement(int iqSamples);

    // Interleaved unsigned 8-bit I/Q in; interleaved s16 stereo appended to pcm
    void process(const uint8_t *iq, size_t bytes, std::vector<int16_t> &pcm);

    // Silences the audio without stopping it, while seeking
    void setSilent(bool silent) { m_silent = silent; }

    const Quality &quality() const { return m_quality; }
    const Rds &rds() const { return m_rds; }
    // Blocks of quality measured since the last retune
    int measured() const { return m_measured; }

private:
    void mpxSample(float zi, float zq);
    void endBlock();

    Fir m_chanI, m_chanQ;
    int m_mix = 0;
    int m_decIq = 0;
    int m_discard = 0;

    float m_prevI = 0, m_prevQ = 0;

    // Signal measurement
    double m_sumMag = 0, m_sumPow = 0, m_sumMpx = 0, m_sumMpx2 = 0;
    float m_mpxMax = 0, m_mpxMin = 0;
    // The noise band: the multiplex moved down by 106 kHz, low-passed to
    // +-6 kHz, taken every 8th sample
    Fir m_usnI, m_usnQ;
    int m_usnPhase = 0, m_decUsn = 0;
    double m_sumUsn = 0;
    int m_usnN = 0;
    // The sideband bands: the I/Q moved by 165 kHz each way, low-passed to
    // +-35 kHz, taken now and then (their power is all that's wanted)
    Fir m_sblI, m_sblQ, m_sbuI, m_sbuQ;
    int m_sbPhase = 0, m_decSb = 0;
    double m_sumSbl = 0, m_sumSbu = 0;
    int m_sbN = 0;
    int m_blockN = 0;
    int m_measured = 0;
    int m_hold = 0;         // multiplex samples still to leave out
    Quality m_quality;

    // Pilot: a narrow bandpass, then a PLL
    float m_bp1 = 0, m_bp2 = 0, m_bpy1 = 0, m_bpy2 = 0;
    float m_theta = 0, m_freq = 0;
    float m_lockI = 0, m_lockQ = 0;

    // Audio
    Fir m_sum, m_diff;
    int m_decAudio = 0;
    Deemphasis m_de;
    float m_deL = 0, m_deR = 0, m_deInL = 0, m_deInR = 0;
    float m_dcInL = 0, m_dcInR = 0, m_dcOutL = 0, m_dcOutR = 0;
    float m_blendNow = 0, m_blendTarget = 0, m_gainNow = 0, m_gainTarget = 0;
    bool m_silent = false;

    // RDS
    Fir m_rdsI, m_rdsQ;
    int m_decRds = 0;
    Rds m_rds;
};

} // namespace fm
