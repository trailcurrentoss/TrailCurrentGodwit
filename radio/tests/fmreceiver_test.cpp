// Builds a complete FM broadcast from scratch (stereo, pilot and RDS, frequency
// modulated onto I/Q at the tuner's rate) and checks what the receiver makes
// of it. Also checks that noise alone is not taken for a station.

#include "fmbroadcast.h"

namespace {

// ---- PI codes the way stations are given them, written independently of the receiver

// NRSC-4-B D.7: a U.S. 4-letter call, with the two exceptions for codes
// European receivers would misread
uint16_t usPi(const std::string &call)
{
    const int val = (call[1] - 'A') * 676 + (call[2] - 'A') * 26 + (call[3] - 'A');
    int pi = val + (call[0] == 'K' ? 4096 : 21672);
    if ((pi & 0x0F00) == 0)                     // P1 0 P3 P4 -> A P1 P3 P4
        pi = 0xA000 | ((pi & 0xF000) >> 4) | (pi & 0xFF);
    if ((pi & 0xFF) == 0)                       // P1 P2 0 0 -> A F P1 P2
        pi = 0xAF00 | (pi >> 8);
    return uint16_t(pi);
}

// The CBC calculator ISED publishes: CF, CH, CI, CJ, CK calls of 3 or 4 letters,
// counted up from C101, skipping codes that end in 00
uint16_t canadaPi(const std::string &call)
{
    const std::string prefixes = "FHIJK";
    const int p = int(prefixes.find(call[1]));
    const int b = call[2] - 'A';
    const int c = call.size() == 4 ? call[3] - 'A' + 1 : 0;
    const int n = p * 702 + b * 27 + c + 257;
    return uint16_t(0xC000 + n + (n - 257) / 255);
}

void callSignTests()
{
    // Every U.S. 4-letter call comes back from its PI
    int usWrong = 0;
    std::string firstWrong;
    for (const char first : { 'K', 'W' })
        for (int n = 0; n < 26 * 26 * 26; ++n) {
            const std::string call = { first, char('A' + n / 676), char('A' + n / 26 % 26), char('A' + n % 26) };
            if (fm::callSignFromPi(usPi(call)) != call && usWrong++ == 0)
                firstWrong = call;
        }
    check(usWrong == 0, "every K and W call comes back from its PI" + (usWrong ? ", but not " + firstWrong : std::string()));

    // And every Canadian one
    int caWrong = 0;
    for (const char second : std::string("FHIJK"))
        for (int b = 0; b < 26; ++b)
            for (int c = -1; c < 26; ++c) {
                std::string call = { 'C', second, char('A' + b) };
                if (c >= 0)
                    call += char('A' + c);
                if (fm::callSignFromPi(canadaPi(call)) != call && caWrong++ == 0)
                    firstWrong = call;
            }
    check(caWrong == 0, "every CF, CH, CI, CJ and CK call comes back from its PI" + (caWrong ? ", but not " + firstWrong : std::string()));

    struct Case { uint16_t pi; const char *call; const char *why; };
    const Case cases[] = {
        // The standard's own examples
        { 0x21C7, "KGTB", "NRSC-4-B example" },
        { 0x7106, "WKTI", "NRSC-4-B example" },
        { 0xAFA1, "KAAA", "1000 mapped twice, to A100 then AFA1" },
        // From the 3-letter table, NRSC-4-B Table D.7
        { 0x9950, "KEX", "first 3-letter call" },
        { 0x996B, "KYW", "3-letter call" },
        { 0x9988, "WWJ", "3-letter call" },
        { 0x99B9, "WRC", "last 3-letter call" },
        { 0x9970, "", "unused code in the 3-letter range" },
        // The calculator's own sample rows
        { 0xCC03, "CJZZ", "calculator sample" },
        { 0xCC04, "CKA", "calculator sample" },
        { 0xCEC3, "CKZZ", "calculator sample" },
        { 0xCEC4, "VOAR", "calculator special case" },
        { 0xCEC5, "VOCM", "calculator special case" },
        // Codes that name no call
        { 0x0000, "", "no PI" },
        { 0x0ABC, "", "reserved range" },
        { 0x1045, "", "should have been sent as A145" },
        { 0x1C00, "", "should have been sent as AF1C" },
        { 0xC000, "", "Canadian code below the calculator's range" },
        { 0xC200, "", "Canadian code ending in 00" },
        { 0xCEC6, "", "Canadian low-power code, not reversible" },
        // Other ranges the calculator reserves in Canada
        { 0xAC01, "", "Canadian low-power range AC01..ACFF" },
        { 0xAFC1, "", "CBC FM station range AFC1..AFCF" },
        { 0xC001, "", "Canadian range C001..C0FF" },
        { 0xB102, "", "CBC Radio One network code" },
        { 0xF123, "", "Mexico, which has no published method" },
    };
    for (const Case &c : cases) {
        const std::string got = fm::callSignFromPi(c.pi);
        char hex[8];
        std::snprintf(hex, sizeof hex, "%04X", c.pi);
        check(got == c.call, std::string(hex) + " -> '" + got + "' (" + c.why + ")");
    }
}

} // namespace

int main()
{
    callSignTests();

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
        check(sep1 > 50 && sep2 > 50, "left and right stay apart, by over 50 dB");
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
        // Noise over a station a third of the time, in bursts of 3 ms, as the
        // sensors' bus makes
        Broadcast b;
        b.seconds = 1;
        b.noise = 0.05;
        auto iq = transmit(b, bits);
        std::mt19937 rng(7);
        std::normal_distribution<float> gauss(0.f, 60.f);
        for (size_t k = 0; k < iq.size(); ++k)
            if (k / 2 % size_t(fm::kIqRate / 100) < size_t(fm::kIqRate * 3 / 1000))
                iq[k] = uint8_t(std::clamp(float(iq[k]) + gauss(rng), 0.f, 255.f));
        fm::Receiver rx;
        std::vector<int16_t> pcm;
        run(rx, iq, pcm);
        std::printf("bursts: snr %.1f dB, rms %.3f, pilot %d\n", double(rx.quality().snrDb), double(rx.quality().mpxRms),
                    rx.quality().pilot);
        check(rx.quality().station(), "a station under bursts of noise is still a station");
    }
    {
        // Weak: under 9 dB, and known by its pilot within the blocks a seek waits
        Broadcast b;
        b.seconds = 1;
        b.noise = 0.42;
        fm::Receiver rx;
        std::vector<int16_t> pcm;
        const auto iq = transmit(b, bits);
        int at = 0;
        for (size_t k = 0; k < iq.size() && !at; k += 2048) {
            rx.process(iq.data() + k, std::min<size_t>(2048, iq.size() - k), pcm);
            if (rx.measured() && rx.quality().station())
                at = rx.measured();
        }
        std::printf("weak: snr %.1f dB, a station at block %d\n", double(rx.quality().snrDb), at);
        check(rx.quality().snrDb < fm::Quality::kClearDb, "a weak station reads under the clear level");
        check(at >= 1 && at <= 4, "and its pilot shows it is one");
    }
    {
        // A minute of empty channel: not once a station
        std::mt19937 rng(5);
        std::normal_distribution<float> gauss(0.f, 30.f);
        fm::Receiver rx;
        std::vector<int16_t> pcm;
        std::vector<uint8_t> iq(size_t(fm::kIqRate) * 2 / 50);
        int wrong = 0;
        float most = 0;
        for (int k = 0; k < 60 * 50; ++k) {
            for (auto &x : iq)
                x = uint8_t(std::clamp(127.5f + gauss(rng), 0.f, 255.f));
            pcm.clear();
            rx.process(iq.data(), iq.size(), pcm);
            most = std::max(most, rx.quality().snrDb);
            wrong += rx.measured() && rx.quality().station();
        }
        std::printf("a minute of noise: at most %.1f dB\n", double(most));
        check(wrong == 0, "noise is never taken for a station");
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
        check(rx.measured() == 0 && rx.rds().ps().empty() && rx.rds().name().empty() && !rx.rds().changingPs(),
              "retuning forgets the old station");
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
