// godwit-radio: an FM tuner on an RTL-SDR dongle.
//
// Raw s16le stereo audio at 57 kHz goes to stdout, for pw-play. Commands come
// in on stdin, a line each, and the tuner's state goes out on stderr, a line
// each. The HMI runs it only while the radio is what is heard, and stdin
// closing ends it.
//
//   in:   tune <hz>         listen to this frequency
//         seek <1|-1>       the next station up or down, wrapping around
//         scan              report every station in the band
//
//   out:  ready             the tuner is open
//         error no-tuner    no dongle, or no permission to open it
//         tuned <hz>        now on this frequency; everything below is reset
//         status <snr dB> <rms> <pilot> <stereo 0..1>
//         quality level=<dB> clip=<fraction> usn=<dB> wam=<%> offset=<kHz> dev=<kHz> sbl=<dBc> sbu=<dBc>
//                           with each status line. Keys may come in any order,
//                           and more may be added: a reader ignores keys it
//                           does not know.
//                           level: the converter's RMS in dBFS, less the tuner's
//                             gain while the loop sets it (as is with --gain or
//                             a tuner with no gain table)
//                           clip: the share of I/Q bytes at full scale
//                           usn: noise, the multiplex between 100 and 112 kHz,
//                             in dB relative to 75 kHz deviation
//                           wam: multipath, the envelope's ripple, % of its mean
//                           offset: the station above the frequency tuned
//                           dev: peak deviation
//                           sbl, sbu: the power 130 to 200 kHz below and above
//                             the station, relative to it: an IBOC station's
//                             digital sidebands, or a neighbour reaching in.
//                             Inner sidebands of an extended hybrid station
//                             raise usn, which these tell apart from noise.
//         pi <hex>          from RDS: the station's PI code, which tells one
//                             station from another
//         call <KXYZ>       the call sign its PI encodes, if any: a guess, as
//                             many U.S. PI codes don't follow the call letters
//         name <name>       its PS, once that has held still for 15 s
//         scrolling         the station has been seen changing its PS, so it
//                             will send no name
//         ps <text>         the PS as last received, which may be a frame of
//                             scrolling text: never shown as the name
//         pty <n>           the kind of programme
//         rt <text>         what is on
//         seekdone <hz>     landed; the same frequency when the band is empty
//         station <hz> <snr dB>
//         scandone

#include "fmband.h"
#include "fmreceiver.h"
#include "gaincontrol.h"
#include "samplewatch.h"

#include <rtl-sdr.h>

#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <unistd.h>

namespace {

// Ignored after a retune: samples in the USB queue from the old frequency,
// then the tuner's settling. The queue is 6 buffers of 16 KB, about 43 ms.
constexpr int kDiscard = fm::kIqRate * 60 / 1000;
constexpr uint32_t kBufferBytes = 16384;

// The gain: where it starts, in tenths of a dB, and how often it is looked at.
// A change reaches the samples the way a retune does, so the measurement is
// held for the same time.
constexpr int kStartGain = 400;
constexpr int kGainEveryMs = 200;
constexpr uint32_t kBuffers = 6;

// What counts as a station when seeking. An empty channel reads 0 to 3 dB and
// even a weak station 9 or more. A spur from the board is steady too, but has
// no modulation on it.
constexpr float kStationSnrDb = 9.0f;
constexpr float kStationRms = 0.03f;

struct Shared
{
    rtlsdr_dev_t *dev = nullptr;
    fm::Receiver rx;
    std::mutex lock;                  // guards the receiver between the threads
    std::atomic<unsigned> retune { 0 };
    unsigned seen = 0;
    std::atomic<bool> silent { false };
    SampleWatch watch;
    fm::Drive drive;                  // the converter since the gain last looked; under lock
    fm::Drive report;                 // and since the last quality line; under lock
    // The tuner's gain in tenths of a dB while the loop sets it, which the
    // quality line's level leaves out; -1 when it is fixed or the tuner's own
    std::atomic<int> gainTenths { -1 };
    std::vector<int16_t> pcm;
    std::vector<char> carry;          // audio a full pipe would not take yet
};

// Audio is written without blocking: the USB callback must not stall, and if
// the player falls behind, a little audio is lost rather than the tuner's data
void writeAudio(Shared &s)
{
    const char *data = reinterpret_cast<const char *>(s.pcm.data());
    size_t left = s.pcm.size() * sizeof(int16_t);

    if (!s.carry.empty()) {
        const ssize_t n = write(STDOUT_FILENO, s.carry.data(), s.carry.size());
        if (n > 0)
            s.carry.erase(s.carry.begin(), s.carry.begin() + n);
        if (!s.carry.empty()) {
            if (n < 0 && errno == EPIPE)
                _exit(0);
            return;
        }
    }
    const ssize_t n = write(STDOUT_FILENO, data, left);
    if (n < 0) {
        if (errno == EPIPE)
            _exit(0);
        return;
    }
    // A partial frame has to be finished, or left and right swap from then on
    const size_t rest = left - size_t(n);
    const size_t partial = rest % 4;
    if (partial)
        s.carry.assign(data + n, data + n + partial);
}

void onSamples(unsigned char *buf, uint32_t len, void *ctx)
{
    auto &s = *static_cast<Shared *>(ctx);
    s.watch.heard();
    s.pcm.clear();
    {
        std::lock_guard<std::mutex> hold(s.lock);
        const unsigned want = s.retune.load();
        if (want != s.seen) {
            s.seen = want;
            s.rx.retune(kDiscard);
            s.report = fm::Drive();
        }
        s.rx.setSilent(s.silent.load());
        fm::Drive d;
        d.add(buf, len);
        s.drive.add(d);
        s.report.add(d);
        s.rx.process(buf, len, s.pcm);
    }
    writeAudio(s);
}

// The tuner's gain steps, in tenths of a dB; none for a tuner librtlsdr has no
// table for
std::vector<int> tunerGains(rtlsdr_dev_t *dev)
{
    const int n = rtlsdr_get_tuner_gains(dev, nullptr);
    std::vector<int> gains(n > 0 ? size_t(n) : 0);
    if (n > 0)
        rtlsdr_get_tuner_gains(dev, gains.data());
    return gains;
}

void line(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void line(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    fflush(stderr);
}

class Tuner
{
public:
    explicit Tuner(Shared &s) : m_s(s) {}

    void tune(int hz)
    {
        m_hz = hz;
        rtlsdr_set_center_freq(m_s.dev, uint32_t(hz - fm::kOffsetHz));
        ++m_s.retune;
        // The result of this tuning has not arrived until the callback has seen
        // the new request, so measure only after it has
        m_settling = true;
        m_ps.clear();
        m_rt.clear();
        m_call.clear();
        m_name.clear();
        m_pi = 0;
        m_changing = false;
        m_pty = -1;
        line("tuned %d", hz);
    }

    void listen(int hz)
    {
        m_mode = Mode::Listen;
        m_s.silent = false;
        tune(hz);
    }

    void seek(int dir)
    {
        m_mode = Mode::Seek;
        m_dir = dir < 0 ? -1 : 1;
        m_start = m_hz;
        m_s.silent = true;
        step();
    }

    void scan()
    {
        m_mode = Mode::Scan;
        m_start = m_hz;
        m_s.silent = true;
        tune(fm::kBandLoHz);
    }

    // Called about 20 times a second
    void poll()
    {
        fm::Quality q;
        int measured;
        std::string ps, rt, call, name;
        int pty;
        unsigned pi;
        bool changing;
        {
            std::lock_guard<std::mutex> hold(m_s.lock);
            if (m_s.seen != m_s.retune.load())
                return;
            q = m_s.rx.quality();
            measured = m_s.rx.measured();
            ps = m_s.rx.rds().ps();
            rt = m_s.rx.rds().text();
            call = m_s.rx.rds().callSign();
            name = m_s.rx.rds().name();
            changing = m_s.rx.rds().changingPs();
            pi = m_s.rx.rds().pi();
            pty = m_s.rx.rds().pty();
        }
        if (measured == 0)
            return;
        m_settling = false;

        const bool station = q.snrDb >= kStationSnrDb && q.mpxRms >= kStationRms;
        if (m_mode == Mode::Seek) {
            if (station || next(m_hz) == m_start) {
                const int found = station ? m_hz : m_start;
                m_mode = Mode::Listen;
                m_s.silent = false;
                if (found != m_hz)
                    tune(found);
                line("seekdone %d", found);
            } else {
                step();
            }
            return;
        }
        if (m_mode == Mode::Scan) {
            if (station)
                line("station %d %.1f", m_hz, double(q.snrDb));
            if (m_hz >= fm::kBandHiHz) {
                line("scandone");
                listen(m_start);
            } else {
                tune(m_hz + fm::kBandStepHz);
            }
            return;
        }

        if (++m_ticks >= 4) {
            m_ticks = 0;
            line("status %.1f %.3f %d %.2f", double(q.snrDb), double(q.mpxRms), q.pilot ? 1 : 0, double(q.blend));
            fm::Drive drive;
            {
                std::lock_guard<std::mutex> hold(m_s.lock);
                drive = m_s.report;
                m_s.report = fm::Drive();
            }
            line("quality level=%.1f clip=%.5f usn=%.1f wam=%.1f offset=%+.1f dev=%.1f sbl=%.1f sbu=%.1f",
                 drive.levelDb(m_s.gainTenths.load()), drive.clipFraction(), double(q.usnDb), double(q.wamPct),
                 double(q.offsetKhz), double(q.devKhz), double(q.sblDbc), double(q.sbuDbc));
        }
        // The PI first: the lines after it are about that station
        if (pi != m_pi) {
            m_pi = pi;
            // Another station on this frequency: it has not been seen changing yet
            m_changing = false;
            m_name.clear();
            line("pi %04X", pi);
        }
        if (call != m_call) {
            m_call = call;
            line("call %s", call.c_str());
        }
        if (changing && !m_changing) {
            m_changing = true;
            line("scrolling");
        }
        if (!name.empty() && name != m_name) {
            m_name = name;
            line("name %s", name.c_str());
        }
        if (ps != m_ps) {
            m_ps = ps;
            line("ps %s", ps.c_str());
        }
        if (pty != m_pty) {
            m_pty = pty;
            line("pty %d", pty);
        }
        if (rt != m_rt) {
            m_rt = rt;
            line("rt %s", rt.c_str());
        }
    }

private:
    enum class Mode { Listen, Seek, Scan };

    int next(int hz) const
    {
        hz += m_dir * fm::kBandStepHz;
        if (hz > fm::kBandHiHz)
            return fm::kBandLoHz;
        if (hz < fm::kBandLoHz)
            return fm::kBandHiHz;
        return hz;
    }
    void step() { tune(next(m_hz)); }

    Shared &m_s;
    Mode m_mode = Mode::Listen;
    int m_hz = fm::kBandLoHz;
    int m_start = fm::kBandLoHz;
    int m_dir = 1;
    int m_ticks = 0;
    bool m_settling = false;
    std::string m_ps, m_rt, m_call, m_name;
    unsigned m_pi = 0;
    bool m_changing = false;
    int m_pty = -1;
};

} // namespace

int main(int argc, char **argv)
{
    int hz = fm::kBandLoHz;
    int gainTenths = -1;    // set by the loop below
    for (int i = 1; i + 1 < argc; i += 2) {
        if (!strcmp(argv[i], "--freq"))
            hz = atoi(argv[i + 1]);
        else if (!strcmp(argv[i], "--gain"))
            gainTenths = atoi(argv[i + 1]);
    }

    // A channel of the FM band and nothing else, however it was started: the
    // tune command below holds to the same channels
    if (!fm::onChannel(hz))
        hz = fm::kBandLoHz;

    signal(SIGPIPE, SIG_IGN);
    // A short pipe, so tuning is heard promptly: about 70 ms
    fcntl(STDOUT_FILENO, F_SETPIPE_SZ, 16384);
    fcntl(STDOUT_FILENO, F_SETFL, fcntl(STDOUT_FILENO, F_GETFL) | O_NONBLOCK);

    Shared s;
    if (rtlsdr_get_device_count() == 0 || rtlsdr_open(&s.dev, 0) < 0) {
        line("error no-tuner");
        return 2;
    }
    rtlsdr_set_sample_rate(s.dev, fm::kIqRate);
    // The RTL2832's own digital gain stays off: it would scale the samples
    // after the converter, where clipping is counted
    rtlsdr_set_agc_mode(s.dev, 0);
    // A fixed gain from --gain, else the loop's. A tuner with no table of
    // gains keeps its own automatic gain.
    fm::GainControl gain(tunerGains(s.dev), kStartGain);
    const bool loop = gainTenths < 0 && !gain.empty();
    rtlsdr_set_tuner_gain_mode(s.dev, gainTenths >= 0 || loop ? 1 : 0);
    if (gainTenths >= 0)
        rtlsdr_set_tuner_gain(s.dev, gainTenths);
    else if (loop) {
        rtlsdr_set_tuner_gain(s.dev, gain.gain());
        s.gainTenths = gain.gain();
    }
    rtlsdr_reset_buffer(s.dev);

    Tuner tuner(s);
    tuner.listen(hz);
    line("ready");

    std::atomic<bool> gone { false };
    std::thread reader([&] {
        rtlsdr_read_async(s.dev, onSamples, &s, kBuffers, kBufferBytes);
        gone = true;
    });

    std::string pending;
    pollfd in { STDIN_FILENO, POLLIN, 0 };
    bool open = true;
    using Clock = std::chrono::steady_clock;
    Clock::time_point gainLooked = Clock::now();
    while (open && !gone) {
        if (s.watch.stalled()) {
            line("error no-tuner");
            _exit(2);
        }
        const Clock::time_point now = Clock::now();
        const int sinceMs = int(std::chrono::duration_cast<std::chrono::milliseconds>(now - gainLooked).count());
        if (loop && sinceMs >= kGainEveryMs) {
            gainLooked = now;
            fm::Drive drive;
            {
                std::lock_guard<std::mutex> hold(s.lock);
                drive = s.drive;
                s.drive = fm::Drive();
            }
            if (gain.update(drive, sinceMs)) {
                rtlsdr_set_tuner_gain(s.dev, gain.gain());
                std::lock_guard<std::mutex> hold(s.lock);
                s.rx.holdMeasurement(kDiscard);
                // The level starts again at the new gain, rather than mix two
                s.gainTenths = gain.gain();
                s.report = fm::Drive();
            }
        }
        const int ready = ::poll(&in, 1, 50);
        if (ready > 0) {
            char buf[256];
            const ssize_t n = read(STDIN_FILENO, buf, sizeof buf);
            if (n <= 0) {
                open = false;
                break;
            }
            pending.append(buf, size_t(n));
            size_t nl;
            while ((nl = pending.find('\n')) != std::string::npos) {
                const std::string cmd = pending.substr(0, nl);
                pending.erase(0, nl + 1);
                int value = 0;
                if (sscanf(cmd.c_str(), "tune %d", &value) == 1 && fm::onChannel(value))
                    tuner.listen(value);
                else if (sscanf(cmd.c_str(), "seek %d", &value) == 1)
                    tuner.seek(value);
                else if (cmd == "scan")
                    tuner.scan();
            }
        }
        tuner.poll();
    }

    rtlsdr_cancel_async(s.dev);
    reader.join();
    rtlsdr_close(s.dev);
    // Unplugged, as far as the HMI needs to know: look for it again
    if (gone && open) {
        line("error no-tuner");
        return 2;
    }
    return 0;
}
