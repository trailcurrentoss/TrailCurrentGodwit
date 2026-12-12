#pragma once

// The FM band: North America's channels, 87.9 to 107.9 MHz every 200 kHz.
// The one definition, used by godwit-radio and by the HMI (its dial, the
// tuning knob and the voice assistant), so that nothing offers a frequency
// the tuner will not go to. The HMI includes this file from ../radio, so it
// needs nothing else from here.

namespace fm {

constexpr int kBandLoHz = 87900000;
constexpr int kBandHiHz = 107900000;
constexpr int kBandStepHz = 200000;

// One of the band's channels
constexpr bool onChannel(int hz)
{
    return hz >= kBandLoHz && hz <= kBandHiHz && (hz - kBandLoHz) % kBandStepHz == 0;
}

static_assert((kBandHiHz - kBandLoHz) % kBandStepHz == 0, "the top of the band is a channel");
static_assert(onChannel(87900000) && onChannel(101100000) && onChannel(107900000));
static_assert(!onChannel(87500000) && !onChannel(88000000) && !onChannel(108000000));

} // namespace fm
