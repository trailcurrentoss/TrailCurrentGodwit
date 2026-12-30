// godwit-radio's gain loop: how hard the converter is driven, read from raw
// bytes; the gain coming down at once on clipping or a hot signal and going up
// only after a quiet while; and the receiver not reading the step in level a
// change of gain makes as a poor signal.

#include "fmreceiver.h"
#include "gaincontrol.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const std::string &what)
{
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok)
        ++failures;
}

// The R820T's table, as librtlsdr has it
const std::vector<int> kR820t = { 0, 9, 14, 27, 37, 77, 87, 125, 144, 157, 166, 197, 207, 229, 254,
                                  280, 297, 328, 338, 364, 372, 386, 402, 421, 434, 439, 445, 480, 496 };

// A run of raw bytes: n bytes at plus and minus `amp` (of 127.5) about the middle,
// `clipped` of them at 0 or 255
fm::Drive drive(size_t n, double amp, size_t clipped = 0)
{
    std::vector<uint8_t> b(n);
    for (size_t k = 0; k < n; ++k)
        b[k] = uint8_t(std::lround(127.5 + (k & 1 ? amp : -amp)));
    for (size_t k = 0; k < clipped && k < n; ++k)
        b[k * (n / std::max<size_t>(clipped, 1))] = k & 1 ? 255 : 0;
    fm::Drive d;
    d.add(b.data(), b.size());
    return d;
}

// 200 ms of the converter, as the loop sees it
constexpr size_t kBytes200ms = size_t(fm::kIqRate) * 2 / 5;
fm::Drive hot() { return drive(kBytes200ms, 120); }          // about -0.5 dBFS
fm::Drive middling() { return drive(kBytes200ms, 25); }     // about -14 dBFS
fm::Drive quiet() { return drive(kBytes200ms, 6); }         // about -26.5 dBFS

void testDrive()
{
    const fm::Drive mid = drive(1000, 0.5);
    check(mid.clipped == 0 && mid.rmsDbfs() < -40, "bytes at the middle read as nothing, and none clipped");
    const fm::Drive full = drive(1000, 127.5);
    check(full.clipFraction() == 1.0 && std::abs(full.rmsDbfs()) < 0.1, "bytes at 0 and 255 are all clipped, at 0 dBFS");
    check(std::abs(middling().rmsDbfs() + 14.2) < 0.3, "a quarter of full scale reads about -14 dBFS");
    check(drive(100000, 25, 50).clipFraction() == 50e-5, "clipped bytes are counted");
}

void testComesDownAtOnce()
{
    fm::GainControl g(kR820t, 400);
    check(g.gain() == 402, "starts at the table's entry nearest 40 dB: " + std::to_string(g.gain()));
    check(g.update(hot(), 200) && g.gain() <= 402 - 60, "a hot signal brings it down by 6 dB or more at once: " + std::to_string(g.gain()));
    const int after = g.gain();
    check(!g.update(hot(), 200) && g.gain() == after, "the next look, partly at the old gain, is skipped");
    check(g.update(hot(), 200) && g.gain() < after, "and then it comes down again");

    fm::GainControl c(kR820t, 400);
    check(c.update(drive(kBytes200ms, 25, 200), 200), "clipping comes down even when the level is middling");
    fm::GainControl few(kR820t, 400);
    check(!few.update(drive(kBytes200ms, 25, 5), 200), "a few clipped bytes in a million do not");
}

void testGoesUpSlowly()
{
    fm::GainControl g(kR820t, 300);
    const int start = g.gain();
    int ms = 0;
    bool moved = false;
    while (!moved && ms < 10000) {
        moved = g.update(quiet(), 200);
        ms += 200;
    }
    check(moved && ms >= fm::GainControl::kQuietMs, "a quiet signal brings it up after " + std::to_string(ms) + " ms");
    check(g.gain() > start && g.gain() == *std::upper_bound(kR820t.begin(), kR820t.end(), start), "by one step");

    fm::GainControl c(kR820t, 300);
    bool up = false;
    for (int t = 0; t < 20000; t += 200)
        up |= c.update(drive(kBytes200ms, 6, 1), 200);
    check(!up, "any clipping at all keeps it from going up");

    fm::GainControl m(kR820t, 300);
    bool changed = false;
    for (int t = 0; t < 20000; t += 200)
        changed |= m.update(middling(), 200);
    check(!changed, "a middling level leaves it where it is");
}

void testEnds()
{
    fm::GainControl low(kR820t, 0);
    check(!low.update(hot(), 200) && low.gain() == 0, "at the lowest gain there is nowhere to go down to");
    fm::GainControl high(kR820t, 496);
    bool up = false;
    for (int t = 0; t < 10000; t += 200)
        up |= high.update(quiet(), 200);
    check(!up && high.gain() == 496, "at the highest there is nowhere to go up to");
    fm::GainControl none({}, 400);
    check(none.empty() && !none.update(hot(), 200), "with no table, nothing changes");
}

// A bare carrier at the station's place in the capture, a quarter of the sample
// rate up, at amp of 127.5
void carrier(std::vector<uint8_t> &out, size_t pairs, double amp, size_t &phase)
{
    static const int kI[] = { 1, 0, -1, 0 };
    static const int kQ[] = { 0, 1, 0, -1 };
    for (size_t k = 0; k < pairs; ++k, ++phase) {
        out.push_back(uint8_t(std::lround(127.5 + amp * kI[phase & 3])));
        out.push_back(uint8_t(std::lround(127.5 + amp * kQ[phase & 3])));
    }
}

enum class Step { None, Unannounced, Announced };

// The lowest signal figure read from a carrier that holds its level, or halves
// it partway through, with or without the receiver being told
float lowestAcross(Step step)
{
    fm::Receiver rx;
    std::vector<int16_t> pcm;
    std::vector<uint8_t> iq;
    size_t phase = 0;
    const size_t chunk = 1000;
    float lowest = 100;
    auto run = [&](double amp, int ms) {
        for (int n = 0; n < fm::kIqRate / 1000 * ms; n += int(chunk)) {
            iq.clear();
            carrier(iq, chunk, amp, phase);
            rx.process(iq.data(), iq.size(), pcm);
            if (rx.measured() > 0)
                lowest = std::min(lowest, rx.quality().snrDb);
        }
    };
    run(100, 300);
    // Partway through a block, as a change can come at any time
    run(100, 37);
    if (step == Step::Announced)
        rx.holdMeasurement(fm::kIqRate * 60 / 1000);
    run(step == Step::None ? 100 : 50, 400);
    return lowest;
}

void testHoldAcrossAChange()
{
    // An 8-bit carrier's own floor, from the converter's steps
    const float steady = lowestAcross(Step::None);
    const float unheld = lowestAcross(Step::Unannounced);
    const float held = lowestAcross(Step::Announced);
    // It spoils only the slice of the block it falls in
    check(std::abs(unheld - steady) < 0.5, "a step in level, unannounced, does not spoil the reading: "
          + std::to_string(unheld) + " dB against " + std::to_string(steady) + " steady");
    check(std::abs(held - steady) < 0.5, "announced, it reads as a steady carrier does: " + std::to_string(held) + " dB");
}

} // namespace

int main()
{
    testDrive();
    testComesDownAtOnce();
    testGoesUpSlowly();
    testEnds();
    testHoldAcrossAChange();
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
