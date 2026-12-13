// A complete FM broadcast built from scratch for the tests (stereo, pilot and
// RDS, frequency modulated onto I/Q at the tuner's rate) and what's needed to
// measure what the receiver makes of it. No pre-emphasis is applied, so a tone
// comes out of the receiver shaped by its de-emphasis.

#pragma once

#include "fmreceiver.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <random>
#include <string>
#include <vector>

namespace {

constexpr double kPi = 3.14159265358979323846;
int failures = 0;

void check(bool ok, const std::string &what)
{
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok)
        ++failures;
}

// ---- The RDS encoder: blocks with their check words, differential, biphase

uint32_t blockWord(uint16_t info, uint16_t offset)
{
    uint32_t rem = uint32_t(info) << 10;
    for (int i = 25; i >= 10; --i)
        if ((rem >> i) & 1)
            rem ^= 0x5B9u << (i - 10);
    return (uint32_t(info) << 10) | ((rem & 0x3FF) ^ offset);
}

std::vector<int> rdsBits(uint16_t pi, const char *ps, const char *text, int pty)
{
    std::vector<int> bits;
    auto group = [&](uint16_t a, uint16_t b, uint16_t c, uint16_t d) {
        const uint32_t words[4] = { blockWord(a, 0x0FC), blockWord(b, 0x198), blockWord(c, 0x168), blockWord(d, 0x1B4) };
        for (uint32_t w : words)
            for (int i = 25; i >= 0; --i)
                bits.push_back((w >> i) & 1);
    };
    const uint16_t common = uint16_t(pty << 5);
    for (int round = 0; round < 12; ++round) {
        for (int seg = 0; seg < 4; ++seg)
            group(pi, uint16_t(common | seg), 0xE0CD,
                  uint16_t((uint8_t(ps[seg * 2]) << 8) | uint8_t(ps[seg * 2 + 1])));
        const int len = int(std::char_traits<char>::length(text));
        for (int seg = 0; seg * 4 < len; ++seg) {
            char c[4] = { ' ', ' ', ' ', ' ' };
            for (int k = 0; k < 4 && seg * 4 + k < len; ++k)
                c[k] = text[seg * 4 + k];
            group(pi, uint16_t((2u << 12) | common | seg),
                  uint16_t((uint8_t(c[0]) << 8) | uint8_t(c[1])),
                  uint16_t((uint8_t(c[2]) << 8) | uint8_t(c[3])));
        }
    }
    return bits;
}

// ---- The transmitter

struct Broadcast
{
    double seconds;
    double left = 1000, right = 3000;   // tone frequencies; 0 for silence
    bool stereo = true;                 // the pilot and the L-R subcarrier
    bool rds = true;
    double noise = 0.004;
    // The pilot, which the L-R subcarrier (twice it), RDS (three times it) and
    // the RDS symbol rate (a sixteenth of it) are all locked to. Stations may
    // be up to 2 Hz off
    double pilotHz = 19000;
    // How far the station is above the frequency tuned
    double offsetHz = 0;
    // The carrier's amplitude, 1 being the converter's full scale, and each
    // tone's, 1 being full deviation before the 0.9 share the audio gets
    double carrier = 0.4;
    double tone = 0.8;
    // An SCA subcarrier at this frequency, 0 for none: 10% injection, a 1 kHz
    // tone at 6 kHz deviation, as subsidiary services are sent
    double scaHz = 0;
    // Anything else on the air, added to each I/Q sample (as -1..1, the
    // station at +fs/4) before the converter: an echo, a neighbour
    std::function<void(size_t k, double &i, double &q)> extra;
};

std::vector<uint8_t> transmit(const Broadcast &b, const std::vector<int> &bits)
{
    const int rate = fm::kIqRate;
    const size_t n = size_t(b.seconds * rate);
    std::vector<uint8_t> iq(n * 2);
    std::mt19937 rng(1234);
    std::normal_distribution<float> gauss(0.f, 1.f);

    double phase = 0;
    int prev = 0;
    int sym = -1;
    double level = 0;
    for (size_t k = 0; k < n; ++k) {
        const double t = double(k) / rate;
        const double w = 2 * kPi * b.pilotHz * t;
        const double l = b.left > 0 ? b.tone * std::sin(2 * kPi * b.left * t) : 0;
        const double r = b.right > 0 ? b.tone * std::sin(2 * kPi * b.right * t) : 0;
        double mpx = 0.9 * (l + r) / 2;
        if (b.stereo) {
            mpx += 0.09 * std::sin(w);
            mpx += 0.9 * (l - r) / 2 * std::sin(2 * w);
        }
        if (b.rds && !bits.empty()) {
            // A symbol is 16 pilot cycles; biphase flips halfway through it
            const double cycles = b.pilotHz * t / 16;
            const int s = int(cycles);
            if (s != sym) {
                sym = s;
                prev ^= bits[size_t(s) % bits.size()];
                level = prev ? 1 : -1;
            }
            const double half = cycles - s < 0.5 ? level : -level;
            // In quadrature with the pilot's third harmonic
            mpx += 0.04 * half * std::cos(3 * w);
        }
        if (b.scaHz > 0)
            mpx += 0.1 * std::sin(2 * kPi * b.scaHz * t + 6 * std::sin(2 * kPi * 1000 * t));
        phase += 2 * kPi * 75000.0 * mpx / rate;
        // The station sits at +fs/4 from the tuner
        const double carrier = 2 * kPi * (fm::kOffsetHz + b.offsetHz) * t + phase;
        double i = b.carrier * std::cos(carrier) + b.noise * gauss(rng);
        double q = b.carrier * std::sin(carrier) + b.noise * gauss(rng);
        if (b.extra)
            b.extra(k, i, q);
        iq[k * 2] = uint8_t(std::lround(std::clamp(i * 127.5 + 127.5, 0.0, 255.0)));
        iq[k * 2 + 1] = uint8_t(std::lround(std::clamp(q * 127.5 + 127.5, 0.0, 255.0)));
    }
    return iq;
}

// The amplitude of one frequency in one channel, 1 being full scale
double toneLevel(const std::vector<int16_t> &pcm, int channel, double hz, size_t skipFrames)
{
    double re = 0, im = 0;
    size_t count = 0;
    for (size_t f = skipFrames; f * 2 + 1 < pcm.size(); ++f, ++count) {
        const double a = 2 * kPi * hz * double(f) / fm::kAudioRate;
        const double x = pcm[f * 2 + size_t(channel)] / 32768.0;
        re += x * std::cos(a);
        im += x * std::sin(a);
    }
    return count ? 2 * std::sqrt(re * re + im * im) / double(count) : 0;
}

void run(fm::Receiver &rx, const std::vector<uint8_t> &iq, std::vector<int16_t> &pcm)
{
    for (size_t k = 0; k < iq.size(); k += 16384)
        rx.process(iq.data() + k, std::min<size_t>(16384, iq.size() - k), pcm);
}

} // namespace
