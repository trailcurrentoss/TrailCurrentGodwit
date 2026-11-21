// Builds a complete FM broadcast from scratch (stereo, pilot and RDS, frequency
// modulated onto I/Q at the tuner's rate) and checks what the receiver makes
// of it. Also checks that noise alone is not taken for a station.

#include "fmbroadcast.h"

int main()
{
    // 0x3AAB is KQED under the RBDS call sign rule
    const auto bits = rdsBits(0x3AAB, "TEST FM ", "Now playing a test tone\r", 5);

    {
        Broadcast b;
        b.seconds = 8;
        const auto iq = transmit(b, bits);
        fm::Receiver rx;
        std::vector<int16_t> pcm;
        run(rx, iq, pcm);

        const size_t skip = fm::kAudioRate;
        const double ll = toneLevel(pcm, 0, 1000, skip), lr = toneLevel(pcm, 1, 1000, skip);
        const double rr = toneLevel(pcm, 1, 3000, skip), rl = toneLevel(pcm, 0, 3000, skip);
        const double sep1 = 20 * std::log10(ll / std::max(lr, 1e-9));
        const double sep2 = 20 * std::log10(rr / std::max(rl, 1e-9));
        std::printf("levels L %.3f R %.3f; separation %.1f / %.1f dB; snr %.1f dB; rms %.3f; groups %llu\n",
                    ll, rr, sep1, sep2, double(rx.quality().snrDb), double(rx.quality().mpxRms),
                    static_cast<unsigned long long>(rx.rds().groups()));

        check(rx.quality().pilot, "finds the pilot");
        check(rx.quality().blend > 0.9f, "goes to full stereo on a clean signal");
        check(ll > 0.3 && rr > 0.2, "audio comes out at a sensible level");
        check(sep1 > 30 && sep2 > 30, "left and right stay apart, by over 30 dB");
        check(rx.quality().snrDb > 25, "reads a clean signal as strong");
        check(rx.rds().groups() > 50, "decodes RDS groups");
        check(rx.rds().callSign() == "KQED", "call sign from the PI code: " + rx.rds().callSign());
        check(rx.rds().ps() == "TEST FM", "station name: '" + rx.rds().ps() + "'");
        check(rx.rds().pty() == 5, "programme type");
        check(rx.rds().text() == "Now playing a test tone", "radio text: '" + rx.rds().text() + "'");
    }
    {
        // Blending into stereo has to be smooth. With a tone on the left only,
        // the right channel carries half of it in mono and none in stereo, so
        // as the blend opens after tuning in, the tone on the right fades out.
        // Measured over each millisecond (exactly one cycle of 1 kHz), it
        // should never drop sharply from one to the next. The first 200 ms are
        // left out, as the volume is still fading in then.
        Broadcast b;
        b.seconds = 1.5;
        b.left = 1000;
        b.right = 0;
        b.rds = false;
        fm::Receiver rx;
        std::vector<int16_t> pcm;
        run(rx, transmit(b, {}), pcm);
        const size_t win = fm::kAudioRate / 1000;
        const double full = toneLevel(pcm, 0, 1000, fm::kAudioRate);
        double prev = -1, worst = 0;
        for (size_t f = fm::kAudioRate / 5; (f + win) * 2 <= pcm.size(); f += win) {
            double re = 0, im = 0;
            for (size_t k = 0; k < win; ++k) {
                const double a = 2 * kPi * double(k) / double(win);
                const double x = pcm[(f + k) * 2 + 1] / 32768.0;
                re += x * std::cos(a);
                im += x * std::sin(a);
            }
            const double level = 2 * std::sqrt(re * re + im * im) / double(win);
            if (prev >= 0)
                worst = std::max(worst, std::abs(level - prev) / full);
            prev = level;
        }
        std::printf("blend: largest change in 1 ms is %.1f%% of full level\n", worst * 100);
        check(worst < 0.02, "stereo blend opens smoothly, with no steps");
    }
    {
        // A mono station: no pilot, no RDS
        Broadcast b;
        b.seconds = 2;
        b.stereo = false;
        b.rds = false;
        b.left = b.right = 1000;
        fm::Receiver rx;
        std::vector<int16_t> pcm;
        run(rx, transmit(b, {}), pcm);
        check(!rx.quality().pilot, "a mono station shows no pilot");
        check(rx.quality().blend == 0.f, "and stays mono");
        check(toneLevel(pcm, 0, 1000, fm::kAudioRate) > 0.3, "and is still heard");
    }
    {
        // An empty channel: only noise
        std::mt19937 rng(99);
        std::normal_distribution<float> gauss(0.f, 30.f);
        std::vector<uint8_t> iq(size_t(fm::kIqRate) * 2);
        for (auto &x : iq)
            x = uint8_t(std::clamp(127.5f + gauss(rng), 0.f, 255.f));
        fm::Receiver rx;
        std::vector<int16_t> pcm;
        run(rx, iq, pcm);
        std::printf("noise: snr %.1f dB, rms %.3f\n", double(rx.quality().snrDb), double(rx.quality().mpxRms));
        check(rx.quality().snrDb < 8, "noise reads as no signal");
        check(!rx.quality().pilot, "noise shows no pilot");
        double peak = 0;
        for (size_t k = pcm.size() / 2; k < pcm.size(); ++k)
            peak = std::max(peak, std::abs(double(pcm[k])));
        check(peak < 32768 * 0.2, "noise is faded right down");
    }
    {
        // Retuning: the receiver has to start clean after the discard
        Broadcast b;
        b.seconds = 1;
        const auto iq = transmit(b, bits);
        fm::Receiver rx;
        std::vector<int16_t> pcm;
        run(rx, iq, pcm);
        rx.retune(fm::kIqRate / 10);
        check(rx.measured() == 0 && rx.rds().ps().empty(), "retuning forgets the old station");
        pcm.clear();
        rx.process(iq.data(), 40000, pcm);
        check(pcm.size() == 2000 && rx.measured() == 0, "the discard stays silent and keeps audio flowing");
        bool silent = true;
        for (int16_t v : pcm)
            silent = silent && v == 0;
        check(silent, "with zeros");
    }

    std::printf("%s\n", failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}
