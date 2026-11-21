// How the FM receiver responds to a clean, known broadcast, measured end to end
// from I/Q to audio: the de-emphasis curve, stereo separation when the
// station's pilot is a little off frequency, how much of the pilot gets into
// the audio, and RDS from a station sending no pilot.
//
// Every figure is printed, so a change to the receiver shows what it moved.
// The limits are set from what the receiver does today, with a little room:
// they catch it getting worse, and a fix tightens them.

#include "fmbroadcast.h"

namespace {

double db(double ratio)
{
    return 20 * std::log10(std::max(ratio, 1e-9));
}

// The level of a tone sent in both channels with no pilot, in channel 0
double monoLevel(double hz)
{
    Broadcast b;
    b.seconds = 2;
    b.stereo = false;
    b.rds = false;
    b.left = b.right = hz;
    fm::Receiver rx;
    std::vector<int16_t> pcm;
    run(rx, transmit(b, {}), pcm);
    return toneLevel(pcm, 0, hz, fm::kAudioRate);
}

void deemphasis()
{
    // Tones sent with no pre-emphasis should come out following the 75 us
    // curve, 1 / sqrt(1 + (2 pi f tau)^2), relative to 1 kHz. Today the
    // one-pole filter at 57 kHz falls too slowly near the top of the band
    auto curveDb = [](double hz) { return -10 * std::log10(1 + std::pow(2 * kPi * hz * 75e-6, 2)); };
    const double ref = monoLevel(1000);
    for (const double hz : { 100.0, 2000.0, 5000.0, 10000.0, 13000.0, 15000.0 }) {
        const double err = db(monoLevel(hz) / ref) - (curveDb(hz) - curveDb(1000));
        const double limit = hz <= 5000 ? 0.15 : 1.2;
        char name[96];
        std::snprintf(name, sizeof name, "de-emphasis at %.0f Hz: %+.2f dB from the 75 us curve (limit %.2f)", hz, err,
                      limit);
        check(std::abs(err) < limit, name);
    }
}

// A tone on the left only, and how much of it leaks into the right, in dB.
// Zero if the receiver didn't go to full stereo
double separationDb(double hz, double pilotHz)
{
    Broadcast b;
    b.seconds = 3;
    b.left = hz;
    b.right = 0;
    b.rds = false;
    b.pilotHz = pilotHz;
    fm::Receiver rx;
    std::vector<int16_t> pcm;
    run(rx, transmit(b, {}), pcm);
    if (rx.quality().blend < 0.9f)
        return 0;
    return db(toneLevel(pcm, 0, hz, fm::kAudioRate) / toneLevel(pcm, 1, hz, fm::kAudioRate));
}

void separation()
{
    // Stations may run their pilot up to 2 Hz off 19 kHz. The subcarrier's
    // phase comes from the pilot, so any error in following it costs
    // separation: the limits hold with the pilot off frequency too
    for (const double hz : { 1000.0, 5000.0, 10000.0, 14000.0 })
        for (const double offset : { 0.0, 2.0, -2.0 }) {
            const double limit = hz < 2000 ? 60 : 50;
            const double sep = separationDb(hz, 19000 + offset);
            char name[96];
            std::snprintf(name, sizeof name, "stereo separation at %.0f Hz, pilot %+.0f Hz off: %.1f dB, over %.0f", hz,
                          offset, sep, limit);
            check(sep > limit, name);
        }
}

void pilotRejection()
{
    // Silence, in stereo: anything at 19 kHz in the audio is pilot let through
    const double ref = monoLevel(1000);
    for (const double offset : { 0.0, 2.0 }) {
        Broadcast b;
        b.seconds = 3;
        b.left = b.right = 0;
        b.rds = false;
        b.pilotHz = 19000 + offset;
        fm::Receiver rx;
        std::vector<int16_t> pcm;
        run(rx, transmit(b, {}), pcm);
        const double worst = std::max(toneLevel(pcm, 0, b.pilotHz, fm::kAudioRate),
                                      toneLevel(pcm, 1, b.pilotHz, fm::kAudioRate));
        char name[96];
        std::snprintf(name, sizeof name, "pilot %+.0f Hz off: %.1f dB below a 1 kHz tone in the audio, over 70", offset,
                      -db(worst / ref));
        check(-db(worst / ref) > 70, name);
    }
}

void monoRds(const std::vector<int> &bits)
{
    // Some stations are mono and still send RDS. With no pilot to take the
    // subcarrier's phase from, RDS has to find it on its own
    Broadcast b;
    b.seconds = 8;
    b.stereo = false;
    b.left = b.right = 1000;
    fm::Receiver rx;
    std::vector<int16_t> pcm;
    run(rx, transmit(b, bits), pcm);
    std::printf("mono with RDS: %llu groups\n", static_cast<unsigned long long>(rx.rds().groups()));
    check(!rx.quality().pilot && rx.quality().blend == 0.f, "a mono station with RDS shows no pilot and stays mono");
    check(rx.rds().groups() > 50, "  and its RDS is decoded");
    check(rx.rds().callSign() == "KQED", "  call sign: " + rx.rds().callSign());
    check(rx.rds().ps() == "TEST FM", "  station name: '" + rx.rds().ps() + "'");
    check(rx.rds().pty() == 5, "  programme type");
    check(rx.rds().text() == "Now playing a test tone", "  radio text: '" + rx.rds().text() + "'");
}

} // namespace

int main()
{
    // 0x3AAB is KQED under the RBDS call sign rule
    const auto bits = rdsBits(0x3AAB, "TEST FM ", "Now playing a test tone\r", 5);
    deemphasis();
    separation();
    pilotRejection();
    monoRds(bits);

    std::printf("%s\n", failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}
