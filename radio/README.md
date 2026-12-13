# Godwit radio

What the RTL-SDR USB dongle receives: FM radio, the [aircraft](#aircraft) and
[ships](#ships) nearby, and [NOAA Weather Radio](#weather-radio). There is one
dongle, so it does one at a time.

Aircraft, Ships and Weather Radio appear only when **Settings > System > Country**
is United States, and it starts out not set: until then their icons are not shown
and their programs do not run. What may be received varies by country, and some
restrict signals like these even though they are unencrypted. Only US law has been
reviewed, and that was not legal advice.

## FM

`godwit-radio` turns the dongle's raw samples into stereo audio and reads the
station's RDS. The HMI's Radio app runs it while the radio is what is heard ([`../hmi/src/radio.cpp`](../hmi/src/radio.cpp)),
with `pw-play` carrying the sound to PipeWire's multimedia role, the same as
music. Everything happens on the head unit; no internet is involved.

### What it needs

Any RTL2832U dongle with an R820T or R820T2 tuner (tested with a Nooelec NESDR
SMArt v5) and an FM antenna. Plug it in at any time: the app says "Tuner not
connected" until it appears.

The dongle is shared by the Radio, Aircraft, Ships and Weather Radio apps, one at
a time.

- **Other dongles.** librtlsdr 2.0.2, which the image uses, also drives the R828D
  tuner in the RTL-SDR Blog V4, but that dongle has not been tried with Godwit.
- **USB IDs.** The udev rule
  ([`72-godwit-sdr.rules`](../os/meta-godwit/recipes-godwit/godwit-radio/files/72-godwit-sdr.rules))
  lets the HMI's user open dongles that report `0bda:2832` or `0bda:2838`, as
  RTL2832U dongles usually do. A dongle with another ID shows as not connected
  until a line for it is added there.
- **One at a time.** With more than one dongle plugged in, every app opens the
  first one librtlsdr finds.

AM is not available yet. The tuners stop at about 24 MHz, but some dongles can
also feed the RTL2832U directly, without the tuner (direct sampling). The NESDR
SMArt v5 is one of them: Nooelec's
[datasheet](http://www.nooelec.com/datasheets/100700) gives it 0.1 to 25 MHz
this way, through the same SMA input, with no modification, which covers the AM
broadcast band. `godwit-radio` does not use direct sampling yet, so voice
requests for AM are answered that the tuner only receives FM.

#### Antenna

The dongle's input is a 50 Ω SMA socket. Any FM antenna will do: a whip, or the
vehicle's AM/FM antenna through an adapter from its plug (Motorola or Fakra) to
SMA.

- **Amplified antennas.** Most current factory and aftermarket masts are
  amplified, for AM as well as FM, and expect 12 V, either up the centre
  conductor (phantom power) or on a separate wire. The dongle cannot supply it:
  the SMArt v5 has no bias tee, and those on other dongles, such as the RTL-SDR
  Blog V4's, give about 4.5 V. Feed phantom power from a 12 V injector that
  blocks the DC from the dongle.
- **The other apps.** The dongle has one input, which Aircraft, Ships and
  Weather Radio use too. An amplifier built for AM and FM may pass little else,
  so through one they can hear less than the passive antennas their sections
  describe. Some masts amplify the weather band (162 MHz) as well. Aircraft
  needs an antenna for 1090 MHz either way.
- **For AM, later.** An unamplified whip is made for a car radio's
  high-impedance input. Into the dongle's 50 Ω input, a whip about 1 m long
  delivers roughly 36 dB less signal at 530 kHz, and 26 dB less at 1700 kHz,
  than into a car radio. That is an estimate from the whip's 10 to 20 pF
  against a car radio's input of about 80 pF, not a measurement. An antenna
  with its own AM amplifier makes up much of that. Few makers publish the AM
  output's level or impedance, so try one with the dongle before relying on it.
- **Too much signal.** The dongle has an 8-bit converter, and the tuner's
  automatic gain, which `godwit-radio` uses, overloads about 10 dB sooner than
  a fixed gain does
  ([HB9AJG's 2013 measurements](https://wiki.kewl.org/_media/downloads:hb9ajg.pdf),
  at 145 and 435 MHz). Near a strong transmitter, an amplified antenna or a
  wideband TV/FM amplifier, such as an RV's, can push it over. Then stations
  sound distorted and a scan finds stations on channels that are empty. Try a
  passive antenna, or an attenuator in the line.
- **Interference.** Keep the dongle and its cable away from the head unit and
  the display, on a short USB extension if need be.

### How it is used

- **First use:** with no presets saved, the band is scanned (about 20 seconds)
  and the six strongest stations become the presets.
- **Right knob or dial:** turn to tune. Press or the arrows to seek.
- **Presets:** tap to listen, hold to save the current station there.
- **Station names** never change on screen the way scrolling text would. Many
  U.S. stations scroll song titles or slogans through the 8-character PS, so a
  PS is the name only once it has held still for 15 s, and a station seen
  changing its PS more than twice in a minute is named by its call sign from
  then on (`src/stationname.h`). The call sign comes from the PI code, which
  many U.S. stations' codes don't follow (NRSC-G300-C 5.1), so it is the
  fallback rather than the name. A station with neither has a blank name line.
  The song is left to the radio text line below it.
- **Saved:** presets, the last frequency, each station's name with the PI code
  it was learned from, and the PI codes of stations seen scrolling, in
  `/var/lib/godwit/radio.json`.

The band plan and de-emphasis are North America's (87.9 to 107.9 MHz in 200 kHz
steps, 75 µs), as are the call signs and programme types read from RDS. The band
is defined once, in `src/fmband.h`, which the HMI uses too: its dial, tuning knob
and voice assistant offer only the channels `godwit-radio` tunes. The receiver
takes the de-emphasis time constant as a parameter, so 50 µs can follow with a
country setting; only 75 µs is used.

### How it works

```text
dongle  1.14 MS/s I/Q
  |  mix the station to zero, channel filter, / 5
228 kHz  discriminator -> multiplex
  |-- / 4   57 kHz: left + right, and left - right from the 38 kHz subcarrier
  |         de-emphasis, stereo blend, fade on a weak signal -> stdout
  |-- / 24  9.5 kHz: RDS from the 57 kHz subcarrier -> call sign, name, text
  '-- 19 kHz pilot PLL: the phase both subcarriers are taken from
```

The rates make the pilot exactly 12 samples and an RDS symbol exactly 8. The
tuner sits a quarter of the sample rate below the station, which keeps the
station off the tuner's DC spike and makes the mix trivial.

Signal quality comes from the steadiness of the envelope. FM has a constant
envelope and noise does not, so this needs no calibration and does not depend
on the tuner's gain. An empty channel reads 0 to 3 dB. A weak station reads
about 9 and a strong one 15 to 20; a real station's own wide peaks stop it
reading higher.

The tuner runs at a fixed gain from its own table, not its automatic gain,
which overloads about 10 dB sooner (HB9AJG's measurements of the R820T). Every
200 ms `godwit-radio` looks at how hard the 8-bit converter was driven. It turns
the gain down about 6 dB at once if more than one sample in 10,000 hit full scale or
the level is above -10 dBFS, and up one step after 2.5 s with nothing clipped
below -25 dBFS. It starts at 40 dB. The signal reading leaves out the moments
around a change. These thresholds come from the literature and still need
checking on the air.

With each `status` line comes a `quality` line, for the receiver changes still
to come (blend, high cut, soft mute, seek). Nothing reads it yet. It measures
the signal the way car tuner chips do, in several figures rather than one, as
`key=value` pairs:

| Key | Unit | What it measures |
|---|---|---|
| `level` | dB | The converter's RMS in dBFS, less the tuner's gain while the loop sets it, so stations can be compared. As it is with `--gain` or a tuner with no gain table |
| `clip` | fraction | The I/Q bytes at full scale since the last line |
| `usn` | dB | Noise: the multiplex between 100 and 112 kHz, above everything a station sends (SCA subcarriers end near 99), relative to 75 kHz deviation |
| `wam` | % | Multipath: the envelope's ripple, as a share of its mean. The figure `status`'s first field is made from |
| `offset` | kHz | The station's distance above the frequency tuned: mistuning, or the dongle's clock error |
| `dev` | kHz | Peak deviation |
| `sbl`, `sbu` | dBc | The power 130 to 200 kHz below and above the station, before the channel filter, relative to the station |

`usn` doubles as a measure of the station's own distortion. With no noise at all,
a stereo station with RDS reads about -50 dB in the tests, most of it from its
stereo subcarrier. Noise shows only once it is stronger than that.

`sbl` and `sbu` read where an IBOC station's digital sidebands are, and where a
neighbour 200 kHz away reaches in. Nothing is decoded. In the tests they read
-40 to -45 dBc for an analog station, and the sidebands' own level for a hybrid
one: -23 dBc each at the original -20 dBc total, up to about -13 at the -10
now allowed, and since FCC 24-105 the two sides may differ. An extended hybrid
station adds sidebands inward to about 100 kHz, which reach the multiplex where
`usn` measures and raise it. These two figures are how that is told apart from
noise.

## Aircraft

`godwit-adsb` decodes the ADS-B broadcasts aircraft send on 1090 MHz: who they
are, where, how high and how fast. The HMI's Aircraft app runs it only while the
app is open, and the radio is silent meanwhile. It comes back when the app
closes. Nothing is kept once the app closes, so what the app shows was heard
within the last minute.

It is for interest. Plenty of aircraft send no ADS-B, so an empty scope does not
mean an empty sky.

### What it needs

- **An antenna for 1090 MHz.** An FM antenna is the wrong length and may hear
  only what is close. A quarter-wave whip is about 69 mm, and it needs a view of
  the sky: indoors or inside a vehicle, range drops sharply.
- **A GPS fix,** for distance, bearing and the scope. Without one the aircraft
  are still listed, with their altitude and speed.

### How it is used

- **Right knob:** turn to move through the aircraft, press to change the range
  (10, 25, 50 or 100 nautical miles).
- **Left knob:** turn to move through the aircraft. In Park, press to open the full
  list, turn to scroll it, and press again to select that aircraft and go back to
  its data. A call, Reverse, the assistant or an incoming message takes the knob
  over, as they do in Climate, and it is not the volume here.
- **Screen:** tap an aircraft on the scope to choose it. In Park, **Full list**
  shows them all, the nearest first.

### How it works

```text
dongle  2.4 MS/s I/Q, fixed gain
  |  magnitude
  |  preamble: four pulses standing above the quiet between them
  |  read 112 bits, at five fractions of a sample, until the parity agrees
frames -> callsign, category, altitude, speed
  '-- a pair of compact positions, one even, one odd -> latitude, longitude
```

A bit is 2.4 samples, so it rarely lands on whole ones. Reading each likely frame
at several phases and letting its 24-bit parity choose is what makes this
sensitive. One bad bit is repaired, but a repaired frame cannot introduce an
aircraft, and an aircraft needs two messages to be shown, so noise does not put
anything on the screen. A position no aircraft could have reached in the time
is ignored.

ADS-B does not say what an aircraft is or where it is going. The HMI looks those
up by address and callsign in tables on the head unit, packed by
[`tools/pack_aircraft_data.py`](tools/pack_aircraft_data.py) from Virtual Radar
Server's Standing Data. Routes are widely covered but contributed by volunteers
and tied to the callsign, so one can be out of date. Types are known for about
17,000 aircraft. For the rest the app shows the category the aircraft broadcasts
("Large"), then a route if there is one. A flight with several stops shows the
first and last.

The lines it prints are at the top of [`src/adsb_main.cpp`](src/adsb_main.cpp).
`--gain <tenths of a dB>` replaces the tuner's highest gain.

## Ships

`godwit-ais` decodes the AIS broadcasts ships send on 161.975 and 162.025 MHz.
They use both in turn, so it receives both at once. A ship sends its own name,
type and destination, so unlike aircraft nothing needs looking up. The HMI's Ships
app runs it only while the app is open, and the radio is silent meanwhile, as with
Aircraft.

It is for interest and is not for navigation. Small craft often send no AIS.

Tested so far against published messages and synthesised transmissions only: it
has not yet been within range of a real ship.

### What it needs

- **To be near the water.** VHF reaches about 20 to 40 nautical miles from a ship
  to an antenna near the ground, so inland it will just say "Listening".
- **An antenna for 162 MHz.** A quarter-wave whip is about 44 cm. An FM antenna is
  closer to this than to 1090 MHz, and works for ships nearby.
- **A GPS fix,** for distance, bearing and the scope.

### How it is used

As Aircraft, with ranges of 5, 10, 25 and 50 nautical miles.

A ship under way reports every few seconds, one at anchor only every 3 minutes,
and a name comes only every 6. So a moored ship can take a few minutes to appear,
and a little longer to have a name. Ships stay listed for 10 minutes after they
were last heard, dimmed once their position is 5 minutes old.

### How it works

```text
dongle  288 kS/s I/Q, midway between the two channels, automatic gain
  |  for each channel: mix to zero, filter, / 6
48 kHz  discriminator -> 5 samples a bit
  |  slice, following a slow average for a tuner a little off frequency
  |  read at all five phases of a bit, each its own decoder
  |  NRZI, bit stuffing, HDLC flags, 16-bit frame check
frames -> position, speed and course; name, type and destination
```

Any phase whose frame passes the check wins, so there is no clock to recover
from a burst only 26 ms long. A frame must also be the exact length its type calls
for, and a ship needs two messages to be shown. Between them, noise does not put
anything on the screen.

The lines it prints are at the top of [`src/ais_main.cpp`](src/ais_main.cpp).
`--gain <tenths of a dB>` replaces the tuner's automatic gain.

## Weather Radio

`godwit-wxradio` receives the spoken forecasts of NOAA Weather Radio, on the seven
channels from 162.400 to 162.550 MHz. The HMI's Weather Radio app runs it only while
the app is open, and the radio is silent meanwhile, as with Aircraft. Music pauses
while it plays and comes back afterwards.

It is for interest and convenience, and it is not an alerting system. You hear an
alert only if the station speaks it while the app is open. Alert codes are not
decoded and nothing listens in the background, so do not rely on it for warnings.

Godwit is not affiliated with or endorsed by NOAA or the National Weather Service.

Tested so far against synthesised transmissions only: it has not yet heard a real
station.

### What it needs

- **To be near a transmitter.** The National Weather Service gives about 40 miles,
  less among hills and trees and more over salt water.
- **An antenna for 162 MHz.** The same as for Ships: a quarter-wave whip is about
  44 cm, and an FM antenna is close.
- **A GPS fix,** to name the nearest transmitter on each channel. Without one the
  channels still play, with their frequencies and strengths.

### How it is used

- **First use:** it goes to the strongest channel. After that it stays on the one
  chosen, in `/var/lib/godwit/weatherradio.json`.
- **Right knob:** turn to change channel, press for the strongest.
- **Left knob:** volume. Press to mute.
- **Screen:** tap a channel to hear it, or **Strongest**.

### How it works

```text
dongle  288 kS/s I/Q, midway between two channels, automatic gain
  |-- mix the channel to zero, / 6
  |   48 kHz: channel filter, discriminator, de-emphasis, 5 kHz low pass -> stdout
  '-- 1024-point FFT, 10 a second, 8 averaged -> the strength of all seven
```

All seven fit in one tuning, so the strength of every channel is always known and
changing channel only moves a mixer. The tuner sits between two channels, which
keeps its DC spike out of both. The mixer follows the carrier, since a dongle with
no temperature-compensated crystal can be some 5 kHz out at this frequency.

The audio is silent unless the channel has a steady carrier with speech on it lately.
Noise is not steady, and a spur from the board carries nothing. The threshold is set
just above noise, so a faint station is heard with hiss rather than not at all. Speech is de-emphasised
at 750 µs, the usual figure for two-way radio: transmitters are specified as rising
6 dB an octave, with no time constant published.

The broadcast does not say which transmitter it is, so the app can only say which is
nearest on the channel. [`data/nwr-stations.tsv`](data/nwr-stations.tsv) is on the
head unit and nothing about this uses the internet. It is a dated snapshot of
NOAA's list, so it can be out of date. To refresh it, download
<https://www.weather.gov/source/nwr/JS/ccl-data.js> and run
[`tools/pack_nwr_stations.py`](tools/pack_nwr_stations.py).

The commands it takes and the lines it prints are at the top of
[`src/wxradio_main.cpp`](src/wxradio_main.cpp). `--gain <tenths of a dB>` replaces the
tuner's automatic gain.

## Building and testing

The image builds them all with the `godwit-radio` recipe. On a PC, the DSP and its
tests need only a compiler. One test synthesises a complete FM broadcast, with
stereo, pilot and RDS, and checks what the receiver makes of it. A second measures
the receiver's response from the same kind of broadcast: the de-emphasis curve,
stereo separation with the pilot a little off frequency, how far the pilot is kept
out of the audio, and RDS from a mono station. A third checks RDS's character set,
and sends accented names and text through the same broadcast. A fourth times when
a PS becomes a station's name: a fixed name, scrolling text, two names
alternating, and a station that scrolls and then holds still. A fifth checks each
field of the quality line against a broadcast built to move it: a station off
frequency, a known deviation, the converter overdriven, noise, an echo, SCA
subcarriers, an IBOC station's sidebands as band-limited noise, and a neighbour.
Two more check the ADS-B and AIS
decoders against published messages, then transmit those in I/Q at every phase of
a bit, in noise. Another transmits Weather Radio on all seven channels and checks
the station table. The last drives the FM gain loop with synthetic converter
levels:

```sh
cmake -S radio -B /tmp/radio-build -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/radio-build
ctest --test-dir /tmp/radio-build --output-on-failure
```

`godwit-radio`, `godwit-adsb`, `godwit-ais` and `godwit-wxradio` are also built where librtlsdr is installed. To
try the radio from a shell (`pw-play` as root on the head unit needs `PIPEWIRE_RUNTIME_DIR=/run/pipewire`):

```sh
godwit-radio --freq 97500000 | pw-play --raw --rate 57000 --channels 2 --format s16 -
```

The commands it takes and the lines it prints are at the top of
[`src/main.cpp`](src/main.cpp). `--gain <tenths of a dB>` fixes the gain, in
place of the loop that sets it.

## Licence

The code here is MIT. The programs link librtlsdr, which is GPL-2.0-or-later,
so the `godwit-radio`, `godwit-adsb`, `godwit-ais` and `godwit-wxradio` binaries are distributed on those terms.
They run as their own processes, so the HMI is not affected.
