// When a station's PS may be shown as its name (stationname.h). First the rules
// alone, timed exactly in RDS bits, then whole synthetic broadcasts through the
// receiver.

#include "fmbroadcast.h"
#include "stationname.h"

#include <utility>

namespace {

constexpr double kBitRate = fm::StationName::kBitsPerSecond;

// A station sending its PS: each frame for so many seconds, a whole PS
// assembled every 0.35 s (four 0A groups among others), as the receiver would
// hand them over. What the name was at each moment asked about.
struct Air
{
    fm::StationName name;
    double t = 0;

    void send(const std::string &ps, double seconds)
    {
        const double end = t + seconds;
        for (; t < end; t += 0.35)
            name.heard(ps, uint64_t(t * kBitRate));
    }
};

void rules()
{
    {
        Air a;
        a.send("THE BAY", 14.5);
        check(a.name.name().empty(), "a fixed PS is not the name before 15 s");
        a.send("THE BAY", 1.5);
        check(a.name.name() == "THE BAY", "a fixed PS is the name after 15 s: '" + a.name.name() + "'");
        check(!a.name.changing(), "and the station is not changing it");
    }
    {
        // Song titles a frame at a time, 3 s each
        Air a;
        const char *frames[] = { "NOW", "PLAYING", "HARBOUR", "LIGHTS", "BY", "THE", "SEA" };
        for (int round = 0; round < 3; ++round)
            for (const char *f : frames)
                a.send(f, 3);
        check(a.name.changing(), "a scrolling PS is seen changing");
        check(a.name.name().empty(), "and is never the name");
    }
    {
        // Two whole names, each fitting the PS, alternating every 8 s
        Air a;
        for (int k = 0; k < 6; ++k)
            a.send(k % 2 ? "THE GOAT" : "KOOL FM", 8);
        check(a.name.changing(), "two names alternating are seen changing");
        check(a.name.name().empty(), "and neither is the name");
    }
    {
        // Scrolling, then one frame for good
        Air a;
        for (const char *f : { "SING", "ALONG", "WITH", "US" })
            a.send(f, 3);
        a.send("KJQX", 120);
        check(a.name.name().empty(), "a station seen scrolling has no name, even once its PS holds still");
    }
    {
        // A fragment of a song holding through a long ad break, then more song
        Air a;
        for (const char *f : { "HARBOUR", "LIGHTS", "BY", "THE" })
            a.send(f, 3);
        a.send("SEA", 90);
        a.send("NEXT UP", 3);
        check(a.name.name().empty(), "a fragment held through a break is not the name");
    }
    {
        // Twice in a minute is not changing: a station rebrands, or corrects its PS
        Air a;
        a.send("KJQX FM", 20);
        check(a.name.name() == "KJQX FM", "a steady PS is the name");
        a.send("THE BAY", 10);
        check(a.name.name() == "KJQX FM", "a new PS is not the name until it holds 15 s, and the old one stays");
        a.send("THE BAY", 6);
        check(a.name.name() == "THE BAY", "then it is: '" + a.name.name() + "'");
        check(!a.name.changing(), "one change is not changing");
    }
    {
        // Changes far enough apart are not changing either
        Air a;
        for (const char *f : { "ONE", "TWO", "THREE", "FOUR" })
            a.send(f, 40);
        check(!a.name.changing(), "a change every 40 s is not changing");
        check(a.name.name() == "FOUR", "and each PS that holds 15 s is the name");
    }
    {
        // A frame assembled while the PS changes is half old, half new; heard
        // once, it is not a frame of its own
        Air a;
        a.send("KOOL FM", 20);
        a.name.heard("KOOLOAT", uint64_t(a.t * kBitRate));
        a.t += 0.35;
        a.send("THE GOAT", 20);
        check(!a.name.changing(), "a frame heard once does not count as a change");
        check(a.name.name() == "THE GOAT", "and is never the name");
    }
    {
        // A block that passes its check by chance, in a steady name
        Air a;
        a.send("THE BAY", 10);
        a.name.heard("THE BAZ", uint64_t(a.t * kBitRate));
        a.t += 0.35;
        a.send("THE BAY", 10);
        check(a.name.name().empty(), "a stray frame starts the 15 s again");
        a.send("THE BAY", 6);
        check(a.name.name() == "THE BAY", "and then the name holds");
        check(!a.name.changing(), "without counting as a change");
    }
    {
        Air a;
        for (const char *f : { "A", "B", "C", "D" })
            a.send(f, 3);
        a.name.reset();
        a.t = 0;
        a.send("THE BAY", 16);
        check(!a.name.changing() && a.name.name() == "THE BAY", "a retune starts afresh");
    }
}

// The PS alone, each frame for about this long: four 0A groups a round
std::vector<int> psBits(uint16_t pi, const std::vector<std::pair<const char *, double>> &frames)
{
    std::vector<int> bits;
    for (const auto &[ps, seconds] : frames) {
        char name[9] = "        ";
        for (int k = 0; k < 8 && ps[k]; ++k)
            name[k] = ps[k];
        const int rounds = int(seconds * kBitRate / 416 + 0.5);
        for (int r = 0; r < rounds; ++r)
            for (int seg = 0; seg < 4; ++seg)
                for (uint32_t w : { blockWord(pi, 0x0FC), blockWord(uint16_t((9 << 5) | seg), 0x198),
                                    blockWord(0xE0CD, 0x168),
                                    blockWord(uint16_t((uint8_t(name[seg * 2]) << 8) | uint8_t(name[seg * 2 + 1])), 0x1B4) })
                    for (int i = 25; i >= 0; --i)
                        bits.push_back((w >> i) & 1);
    }
    return bits;
}

// What the receiver had at the end of each second of this broadcast
struct Heard
{
    std::string name;
    bool changing;
    uint16_t pi;
};

std::vector<Heard> listen(const std::vector<int> &bits, int seconds)
{
    Broadcast b;
    b.seconds = seconds;
    const auto iq = transmit(b, bits);
    fm::Receiver rx;
    std::vector<int16_t> pcm;
    std::vector<Heard> heard;
    const size_t second = size_t(fm::kIqRate) * 2;
    for (size_t k = 0; k + second <= iq.size(); k += second) {
        pcm.clear();
        for (size_t c = 0; c < second; c += 16384)
            rx.process(iq.data() + k + c, std::min<size_t>(16384, second - c), pcm);
        heard.push_back({ rx.rds().name(), rx.rds().changingPs(), rx.rds().pi() });
    }
    return heard;
}

void broadcasts()
{
    {
        // A steady name, then another station takes over the frequency
        auto bits = psBits(0x3AAB, { { "THE BAY", 18 } });
        const auto second = psBits(0x7106, { { "WKTI", 4 } });
        bits.insert(bits.end(), second.begin(), second.end());
        const auto h = listen(bits, 21);
        int first = 0;
        while (first < int(h.size()) && h[size_t(first)].name.empty())
            ++first;
        std::printf("a fixed PS on the air is the name %d s in\n", first + 1);
        check(h[11].name.empty(), "on the air: a fixed PS is not the name 12 s in");
        check(h[16].name == "THE BAY" && !h[16].changing, "on the air: it is 17 s in: '" + h[16].name + "'");
        check(h[20].pi == 0x7106, "on the air: the new station's PI");
        check(h[20].name.empty(), "on the air: another station's PI forgets the last one's name");
    }
    {
        const auto bits = psBits(0x3AAB, { { "NOW", 2 }, { "PLAYING", 2 }, { "HARBOUR", 2 }, { "LIGHTS", 2 },
                                           { "BY", 2 }, { "THE SEA", 2 } });
        const auto h = listen(bits, 12);
        check(h.back().changing && h.back().name.empty(), "on the air: a scrolling PS is seen changing, and is not the name");
    }
}

} // namespace

int main()
{
    rules();
    broadcasts();
    std::printf("%s\n", failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}
