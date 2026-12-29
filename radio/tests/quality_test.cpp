// The quality line's fields (issue #9), each against a synthetic broadcast
// built to move it: a station off frequency, a tone at a known deviation, the
// converter overdriven, noise at known levels, an echo, SCA subcarriers, an
// IBOC station's digital sidebands (as band-limited noise) and a neighbour.

#include "fmbroadcast.h"
#include "gaincontrol.h"

#include <complex>
#include <memory>

namespace {

struct Measured
{
    double usn = 0, wam = 0, offset = 0, dev = 0, snr = 0, sbl = 0, sbu = 0;
};

// The fields averaged over every block after the first few, which the filters
// and the pilot PLL take to settle
Measured measure(const Broadcast &b)
{
    const auto bits = b.rds ? rdsBits(0x3AAB, "TEST FM ", "Testing\r", 5) : std::vector<int>();
    const auto iq = transmit(b, bits);
    fm::Receiver rx;
    std::vector<int16_t> pcm;
    Measured m;
    int seen = 0, used = 0;
    for (size_t k = 0; k < iq.size(); k += 4096) {
        rx.process(iq.data() + k, std::min<size_t>(4096, iq.size() - k), pcm);
        pcm.clear();
        if (rx.measured() == seen)
            continue;
        seen = rx.measured();
        if (seen <= 3)
            continue;
        const fm::Quality &q = rx.quality();
        m.usn += q.usnDb;
        m.wam += q.wamPct;
        m.offset += q.offsetKhz;
        m.dev += q.devKhz;
        m.snr += q.snrDb;
        m.sbl += q.sblDbc;
        m.sbu += q.sbuDbc;
        ++used;
    }
    if (used) {
        m.usn /= used;
        m.wam /= used;
        m.offset /= used;
        m.dev /= used;
        m.snr /= used;
        m.sbl /= used;
        m.sbu /= used;
    }
    return m;
}

Broadcast plain(double seconds = 0.8)
{
    Broadcast b;
    b.seconds = seconds;
    return b;
}

std::string fmt(const char *f, double v)
{
    char s[64];
    std::snprintf(s, sizeof s, f, v);
    return s;
}

// A low-pass for the test's own noise, written apart from the receiver's
struct Lowpass
{
    std::vector<double> h;
    std::vector<std::complex<double>> buf;
    size_t pos = 0;

    Lowpass(int taps, double cutoffHz, double rateHz) : h(size_t(taps)), buf(size_t(taps))
    {
        const double fc = cutoffHz / rateHz;
        for (int i = 0; i < taps; ++i) {
            const double x = i - (taps - 1) / 2.0;
            const double sinc = std::abs(x) < 1e-9 ? 2 * fc : std::sin(2 * kPi * fc * x) / (kPi * x);
            h[size_t(i)] = sinc * (0.54 - 0.46 * std::cos(2 * kPi * i / (taps - 1)));
        }
    }
    double powerGain() const
    {
        double s = 0;
        for (double v : h)
            s += v * v;
        return s;
    }
    std::complex<double> push(std::complex<double> x)
    {
        pos = pos == 0 ? buf.size() - 1 : pos - 1;
        buf[pos] = x;
        std::complex<double> y = 0;
        for (size_t i = 0; i < h.size(); ++i)
            y += h[i] * buf[(pos + i) % buf.size()];
        return y;
    }
};

// Noise in a band either side of the station, each side this far below the
// carrier: an extended hybrid station's inner sidebands, or (one side, further
// out) a neighbour's
std::function<void(size_t, double &, double &)> bands(double carrier, double dbc, double fromHz, double toHz, bool lower,
                                                      bool upper)
{
    struct State
    {
        Lowpass lo, up;
        std::mt19937 rng { 777 };
        std::normal_distribution<double> gauss { 0, 1 };
        double scale = 0;
        double centre = 0;
        bool lower = false, upper = false;
        State(double half) : lo(191, half, fm::kIqRate), up(191, half, fm::kIqRate) {}
    };
    const double half = (toHz - fromHz) / 2;
    auto s = std::make_shared<State>(half);
    s->centre = (fromHz + toHz) / 2;
    s->lower = lower;
    s->upper = upper;
    // Complex white noise of unit variance per part has power 2 before the filter
    s->scale = std::sqrt(carrier * carrier * std::pow(10, dbc / 10) / (2 * s->lo.powerGain()));
    return [s](size_t k, double &i, double &q) {
        const double t = double(k) / fm::kIqRate;
        std::complex<double> add = 0;
        if (s->upper) {
            const auto n = s->up.push({ s->gauss(s->rng), s->gauss(s->rng) });
            add += n * std::polar(1.0, 2 * kPi * (fm::kOffsetHz + s->centre) * t);
        }
        if (s->lower) {
            const auto n = s->lo.push({ s->gauss(s->rng), s->gauss(s->rng) });
            add += n * std::polar(1.0, 2 * kPi * (fm::kOffsetHz - s->centre) * t);
        }
        i += s->scale * add.real();
        q += s->scale * add.imag();
    };
}

// A second copy of everything on the air, this many samples later and this strong
std::function<void(size_t, double &, double &)> echo(int delay, double gain)
{
    auto past = std::make_shared<std::vector<std::complex<double>>>(size_t(delay), 0.0);
    auto pos = std::make_shared<size_t>(0);
    return [past, pos, gain](size_t, double &i, double &q) {
        const std::complex<double> now(i, q);
        const std::complex<double> old = (*past)[*pos];
        (*past)[*pos] = now;
        *pos = (*pos + 1) % past->size();
        i += gain * old.real();
        q += gain * old.imag();
    };
}

void offsetTests()
{
    for (const double hz : { 5000.0, -5000.0, 0.0 }) {
        Broadcast b = plain();
        b.offsetHz = hz;
        const Measured m = measure(b);
        check(std::abs(m.offset - hz / 1000) < 0.2,
              "offset reads " + fmt("%+.2f", m.offset) + " kHz for a station " + fmt("%+.0f", hz / 1000) + " kHz off");
    }
}

void deviationTests()
{
    for (const double tone : { 0.5, 1.0 }) {
        Broadcast b = plain();
        b.stereo = false;
        b.rds = false;
        b.left = b.right = 1000;
        b.tone = tone;
        const double want = 75 * 0.9 * tone;
        const Measured m = measure(b);
        check(std::abs(m.dev - want) < 1,
              "dev reads " + fmt("%.2f", m.dev) + " kHz for a tone at " + fmt("%.2f", want) + " kHz");
    }
}

void driveTests()
{
    const auto drive = [](double carrier) {
        Broadcast b = plain(0.2);
        b.carrier = carrier;
        const auto iq = transmit(b, {});
        fm::Drive d;
        d.add(iq.data(), iq.size());
        return d;
    };
    const fm::Drive clean = drive(0.4), hot = drive(1.3);
    check(clean.clipFraction() == 0, "clip reads 0 for a clean signal");
    check(hot.clipFraction() > 0.1, "clip reads " + fmt("%.3f", hot.clipFraction()) + " with the converter overdriven");
    // A carrier of amplitude a has an RMS of a / sqrt 2 in each part
    const double want = 20 * std::log10(0.4 / std::sqrt(2.0));
    check(std::abs(clean.levelDb(-1) - want) < 0.3,
          "level reads " + fmt("%.2f", clean.levelDb(-1)) + " dBFS for a carrier at " + fmt("%.2f", want));
    check(std::abs(clean.levelDb(400) - (want - 40)) < 0.3, "level leaves out a 40 dB gain: " + fmt("%.2f", clean.levelDb(400)));
}

void usnTests()
{
    // Noise raises it in step, twice the noise reading 6 dB more. Noise of 0.02
    // to 0.08 puts the carrier 30 to 18 dB above the noise in the channel.
    double last = 0;
    for (const double noise : { 0.02, 0.04, 0.08 }) {
        Broadcast b = plain();
        b.noise = noise;
        const Measured m = measure(b);
        if (noise > 0.02)
            check(std::abs(m.usn - last - 6) < 1,
                  "usn rises " + fmt("%.2f", m.usn - last) + " dB as the noise doubles, to " + fmt("%.1f", m.usn));
        last = m.usn;
    }

    // What the station sends stays out of it: a silent carrier, stereo with RDS,
    // and SCA subcarriers at 67 and 92 kHz read alike
    Broadcast quiet = plain();
    quiet.noise = 0.04;
    quiet.left = quiet.right = 0;
    quiet.stereo = quiet.rds = false;
    const double base = measure(quiet).usn;
    Broadcast full = plain();
    full.noise = 0.04;
    const double loud = measure(full).usn;
    check(std::abs(loud - base) < 1.5, "usn reads " + fmt("%.2f", loud - base) + " dB more for stereo with RDS than silence");
    for (const double sca : { 67000.0, 92000.0 }) {
        Broadcast b = full;
        b.scaHz = sca;
        const double with = measure(b).usn;
        check(std::abs(with - loud) < 1, "usn reads " + fmt("%.2f", with - loud) + " dB more with an SCA at " +
                                             fmt("%.0f", sca / 1000) + " kHz");
    }

    // With no noise at all, the stereo subcarrier's own distortion is what it
    // reads: it sets how quiet a strong stereo station can look
    Broadcast clean = plain();
    clean.noise = 0;
    const double floor = measure(clean).usn;
    check(floor < -48, "usn reads " + fmt("%.1f", floor) + " dB for stereo with RDS and no noise");
}

void wamTests()
{
    const double clean = measure(plain()).wam;
    double last = clean;
    for (const double gain : { 0.2, 0.5 }) {
        Broadcast b = plain();
        // About 5 us later: a reflection off something 1.5 km further away
        b.extra = echo(6, gain);
        const double m = measure(b).wam;
        check(m > last * 1.5, "wam reads " + fmt("%.1f", m) + "% with an echo at " + fmt("%.0f", gain * 100) +
                                  "% (" + fmt("%.1f", last) + "% before)");
        last = m;
    }
}

// Two things on the air at once
std::function<void(size_t, double &, double &)> both(std::function<void(size_t, double &, double &)> a,
                                                     std::function<void(size_t, double &, double &)> b)
{
    return [a, b](size_t k, double &i, double &q) {
        a(k, i, q);
        b(k, i, q);
    };
}

// Another FM station, this far above ours and this strong, carrying a tone
std::function<void(size_t, double &, double &)> neighbour(double aboveHz, double amplitude)
{
    auto phase = std::make_shared<double>(0);
    return [phase, aboveHz, amplitude](size_t k, double &i, double &q) {
        const double t = double(k) / fm::kIqRate;
        *phase += 2 * kPi * 75000.0 * 0.6 * std::sin(2 * kPi * 1000 * t) / fm::kIqRate;
        const double a = 2 * kPi * (fm::kOffsetHz + aboveHz) * t + *phase;
        i += amplitude * std::cos(a);
        q += amplitude * std::sin(a);
    };
}

void sidebandTests()
{
    // An analog station alone: its own signal stays out of both
    Broadcast analog = plain();
    analog.noise = 0.01;
    const Measured a = measure(analog);
    check(a.sbl < -35 && a.sbu < -35, "an analog station reads " + fmt("%.1f", a.sbl) + " and " + fmt("%.1f", a.sbu) + " dBc");

    // A hybrid station's sidebands at 130 to 200 kHz, each 23 dB below the
    // carrier, and since FCC 24-105 possibly unequal: 20 above, 26 below
    struct Case { double lo, up; };
    for (const Case c : { Case { -23, -23 }, Case { -26, -20 } }) {
        Broadcast h = analog;
        h.extra = both(bands(h.carrier, c.lo, 130000, 200000, true, false), bands(h.carrier, c.up, 130000, 200000, false, true));
        const Measured m = measure(h);
        check(std::abs(m.sbl - c.lo) < 1.5 && std::abs(m.sbu - c.up) < 1.5,
              "sidebands sent at " + fmt("%.0f", c.lo) + " and " + fmt("%.0f", c.up) + " dBc read " + fmt("%.1f", m.sbl) +
                  " and " + fmt("%.1f", m.sbu));
    }

    // A neighbour 200 kHz above, 10 dB weaker: it shows on its own side only
    Broadcast n = analog;
    n.extra = neighbour(200000, analog.carrier * std::pow(10, -10 / 20.0));
    const Measured nb = measure(n);
    check(nb.sbu > -20 && nb.sbl < -35, "a neighbour 200 kHz above reads " + fmt("%.1f", nb.sbu) + " dBc above, " +
                                            fmt("%.1f", nb.sbl) + " below");
}

// Extended hybrid stations add sidebands inward to about 100 kHz, which reach
// the multiplex where usn measures. With the same density as the main
// sidebands (23 dB below the carrier over 130 to 200 kHz), 100 to 130 kHz
// carries 3/7 as much power.
void extendedHybridTests()
{
    Broadcast analog = plain(1.2);
    analog.noise = 0.01;
    const Measured a = measure(analog);
    const double inner = -23 + 10 * std::log10(30.0 / 70.0);
    for (const bool extended : { false, true }) {
        Broadcast h = analog;
        h.extra = bands(h.carrier, -23, 130000, 200000, true, true);
        if (extended)
            h.extra = both(h.extra, bands(h.carrier, inner, 100000, 130000, true, true));
        const Measured m = measure(h);
        std::printf("note  %s hybrid: usn %.1f -> %.1f dB, wam %.1f -> %.1f%%, snr %.1f -> %.1f dB, sbl %.1f, sbu %.1f dBc\n",
                    extended ? "extended" : "plain", a.usn, m.usn, a.wam, m.wam, a.snr, m.snr, m.sbl, m.sbu);
        if (extended) {
            // The station's own digital signal reads as noise...
            check(m.usn - a.usn > 6, "extended hybrid sidebands raise usn by " + fmt("%.1f", m.usn - a.usn) + " dB");
        } else {
            // ...which plain hybrid sidebands, outside the channel, don't
            check(std::abs(m.usn - a.usn) < 1.5, "hybrid sidebands move usn by " + fmt("%.2f", m.usn - a.usn) + " dB");
        }
        // ...and either way the sideband figures say a digital signal is there
        check(m.sbl > -26 && m.sbu > -26, std::string(extended ? "extended " : "") + "hybrid sidebands read " +
                                              fmt("%.1f", m.sbl) + " and " + fmt("%.1f", m.sbu) + " dBc");
    }
}

} // namespace

int main()
{
    offsetTests();
    deviationTests();
    driveTests();
    usnTests();
    wamTests();
    sidebandTests();
    extendedHybridTests();
    std::printf("%s\n", failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}
