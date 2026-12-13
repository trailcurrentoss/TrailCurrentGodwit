// RDS's own character set: the table itself, and accented names and text sent
// end to end through a complete FM broadcast built from scratch.

#include "fmbroadcast.h"

namespace {

// RDS's character set, spot-checked by hand against ETSI TS 101 756 Annex C
void charsetTests()
{
    // Plain ASCII passes through, apart from four codes RDS defines differently
    std::string ascii;
    for (int c = 0x20; c < 0x7F; ++c)
        if (c != 0x24 && c != 0x5E && c != 0x60 && c != 0x7E)
            ascii += char(c);
    check(fm::rdsToUtf8(ascii) == ascii, "ASCII letters, digits and punctuation pass through");

    struct Case { unsigned code; const char *utf8; const char *what; };
    const Case cases[] = {
        { 0x24, "\xC2\xA4", "currency sign" },
        { 0x5E, "\xE2\x80\x95", "horizontal bar" },
        { 0x60, "\xE2\x95\x91", "double vertical line" },
        { 0x7E, "\xC2\xAF", "macron" },
        { 0x80, "\xC3\xA1", "a acute" },
        { 0x82, "\xC3\xA9", "e acute" },
        { 0x8B, "\xC3\x87", "C cedilla" },
        { 0x8D, "\xC3\x9F", "sharp s (not Greek beta)" },
        { 0x9A, "\xC3\xB1", "n tilde" },
        { 0x9D, "\xC4\x9F", "g breve" },
        { 0xA4, "\xC4\x9E", "G breve" },
        { 0xA9, "\xE2\x82\xAC", "euro sign" },
        { 0xAB, "$", "dollar sign" },
        { 0xC2, "\xC3\x89", "E acute" },
        { 0xCE, "\xC3\x90", "capital eth" },
        { 0xDE, "\xC4\x91", "d stroke" },
        { 0xEF, "\xC3\xB0", "eth" },
        { 0xFE, "\xC5\xA7", "t stroke" },
        { 0x0A, " ", "line feed, shown as a space" },
        { 0x1F, " ", "soft hyphen, shown as a space" },
        { 0x7F, " ", "unassigned 7F" },
        { 0xFF, " ", "unassigned FF" },
    };
    for (const Case &c : cases) {
        char hex[8];
        std::snprintf(hex, sizeof hex, "%02X", c.code);
        check(fm::rdsToUtf8(std::string(1, char(c.code))) == c.utf8, std::string(hex) + " is the " + c.what);
    }
}

} // namespace

int main()
{
    charsetTests();

    {
        // Names and text past plain ASCII, in RDS's own character set
        // (ETSI TS 101 756 Annex C): 0x82 is e acute, 0x81 a grave, 0x9A n tilde,
        // 0xA9 the euro sign
        const auto accented = rdsBits(0x3AAB, "D\x82J\x81 VU", "Pi\x9A" "a Colada \xA9" "5\r", 5);
        Broadcast b;
        b.seconds = 4;
        fm::Receiver rx;
        std::vector<int16_t> pcm;
        run(rx, transmit(b, accented), pcm);
        check(rx.rds().ps() == "D\xC3\xA9J\xC3\xA0 VU", "accented station name: '" + rx.rds().ps() + "'");
        check(rx.rds().text() == "Pi\xC3\xB1" "a Colada \xE2\x82\xAC" "5", "accented radio text: '" + rx.rds().text() + "'");
    }

    std::printf("%s\n", failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}
