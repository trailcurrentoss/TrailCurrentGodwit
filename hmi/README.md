# Godwit HMI

Qt 6 / Qt Quick head unit UI for the Godwit dual-encoder head unit. It is a
port of the design mockup `Dual Encoder Head Unit v2.dc.html` under `DOCS/`:
1024×600 touch screen, 13 apps, and two encoders, each with a round display
and a ring of 5 RGB LEDs.

On the head unit it runs full screen with `eglfs` on KMS, so no Wayland
compositor sits between power-on and the first frame. The layout is
1024×600; on a display that runs at a higher resolution (for example a bench
HDMI display such as the UCTRONICS UC-565) it scales up to fill the screen,
keeping its proportions.

## Layout

| Path | What it is |
|---|---|
| `qml/Hmi.qml` | State, knob arbitration (`owner()`), knob handlers (`o_*`, `a_*`), encoder displays and ring patterns (`encs`). Function names follow the mockup's so the two can be compared side by side. |
| `qml/Ring.js` | LED colour maths and ring patterns |
| `qml/DemoData.js` | The mockup's demo content (tracks, stations, contacts, the fixed map position) until each block is replaced by a backend, plus fixed tables such as `DIRS`, the maneuver icons and ring directions. |
| `qml/HeadUnit.qml` | The 1024×600 screen |
| `qml/Simulator.qml` | Desktop window: the screen plus both encoders, with gear, incoming-call, text-message, battery and theme controls |
| `qml/apps/` | One file per app |
| `src/knobs.*` | Encoder input (down / up / turn → press / hold / turn, hold at 550 ms), ring frames and display faces out |
| `src/dials.*`, `src/dialprotocol.h` | The USB encoder modules (hidraw): finds both dials, forwards their knob events to `Knobs`, sends them ring frames, faces and icons. Protocol: [dial-common/docs/protocol.md](../dial-common/docs/protocol.md) |
| `src/iconprovider.*` | Tints the bundled Ionicons SVGs (`image://icon/<name>/<color>`) |
| `src/config.h` | Map style and tile locations |
| `src/connman.*` | Wi-Fi through ConnMan over D-Bus (`Net` in QML): networks, power, scan, connect with a password agent, forget. |
| `src/bluez.*` | Bluetooth through BlueZ over D-Bus (`Bt` in QML): power, paired phones, pairing started from the phone with a code to confirm, connect, forget. |
| `src/ofono.*` | Phone calls through oFono over D-Bus (`Calls` in QML): the connected phone's calls; dial, answer, hang up, mute |
| `src/phonebook.*` | The connected phone's contacts and recent calls over Bluetooth PBAP through obexd (`Phonebook` in QML) |
| `src/messages.*` | New text messages on the connected phone over Bluetooth MAP through obexd (`Messages` in QML): reports each new inbox message with its sender, and downloads its text when asked |
| `src/camera.*` | `CameraList`: the USB cameras plugged in, by USB port. `CameraView`: live video from one of them through V4L2, streaming only while shown |
| `src/places.*` | Destination search (`Places` in QML): sends what is typed to Photon on the head unit (`127.0.0.1:2322`) and lists the matches nearest first, with distance and a category icon |
| `src/gnss.*` | The vehicle's position (`Gnss` in QML) from the u-blox NEO-M9N GNSS receiver on I2C (`/dev/gnss-i2c`, address 0x42), 25 times a second on its own thread. It sets the receiver up itself, in RAM, each time the receiver starts. `updated()` reports every position; `second()` is for whatever needs no more than one a second |
| `src/ublox.*` | The part of u-blox's UBX protocol that needs: building and finding messages, and reading `UBX-NAV-PVT` |
| `src/imu.*` | The vehicle's g-forces (`Imu` in QML) from a Bosch BNO055 on the same I2C bus as the GNSS receiver (address 0x28 or 0x29), 50 times a second on its own thread, for the Track app. `state` says what it still needs: `off`, `zero`, `learn` or `ready` |
| `src/mounting.*` | How the BNO055 can be mounted any way round: up comes from gravity each time the vehicle stands still, and forward from comparing the sensor with the GNSS speed while speeding up and braking in a straight line, which corrects its scale as well. All are kept in the settings (`imu`), and learned again when the sensor is moved |
| `src/clock.*` | The system clock and time zone (`Clock` in QML) through systemd-timedated: Settings' manual date and time, the time zone, and the time from the GNSS receiver |
| `src/dictation.*` | Speech to text for message replies (`Dictation` in QML): `pw-record` from the microphone `GODWIT_MIC` names (`godwit-mic` on the head unit), stopping after a pause, then whisper.cpp (`whisper-cli`, base.en) on the head unit |
| `src/voice.*` | Spoken navigation prompts (`Voice` in QML): one Piper process turns each prompt into a WAV, played with `pw-play` on PipeWire's navigation role; a new prompt cuts off one still playing |
| `src/library.*` | The media library for the Pictures and Videos apps (`Photos` and `Videos` in QML): lists `/data/media/photos` and `/data/media/videos`, and imports the files on a USB drive that are not in them yet. udev mounts drives read-only under `/run/godwit-usb` (`71-godwit-usb.rules`), so one can be pulled out at any time. `Videos` also takes a still and the length of each video once, kept in the cache folder. Videos play through Qt Multimedia's FFmpeg backend, in the page or full screen; both apps work in Park only. `GODWIT_PHOTOS_DIR`, `GODWIT_VIDEOS_DIR` and `GODWIT_USB_DIR` point the simulator at other folders; any folder in the USB folder that is not empty counts as a drive |
| `src/trails.*` | GPX tracks for the map (`Trails` in QML), in `/data/media/trails`: imported from USB drives through `src/library.*`, or recorded from the receiver with the record button on the map. Each track has a color and can be shown or hidden; what was chosen is kept in `.trails.json` in that folder. A recording is written as it goes and only the record button ends it: if the power goes first, as when the engine is switched off for fuel, the next start carries on in the same file, with a new `<trkseg>` so no line is drawn across the stop. Showing and hiding work while driving; importing, naming, colors and deleting wait for Park. `GODWIT_TRAILS_DIR` points the simulator at another folder, where the record button draws a made-up route as there is no receiver |
| `src/radio.*` | The FM tuner (`Radio` in QML): runs [../radio](../radio) and `pw-play` while the radio is what is heard. Without it, in the simulator, the Radio app shows demo stations |
| `src/tunerreceiver.*` | What the Aircraft and Ships apps share: runs a decoder from [../radio](../radio) while the app is open. There is one dongle, so the radio is silent meanwhile, and each user of it waits for the others' `tunerHeld` to go false before opening it. Without a decoder, in the simulator, the apps show demo traffic |
| `src/aircraft.*` | Aircraft nearby (`Aircraft` in QML): `godwit-adsb`, with each aircraft's type and route looked up in the tables on the head unit |
| `src/ships.*` | Ships nearby (`Ships` in QML): `godwit-ais`. A ship sends its own name, type and destination |
| `src/weatherradio.*` | NOAA Weather Radio (`WeatherRadio` in QML): runs `godwit-wxradio` and `pw-play` while its app is open, and names the nearest transmitter on each channel from the table on the head unit |
| `qml/components/TrafficPage.qml` | The scope, detail card and Park's full list that the Aircraft and Ships apps share; `apps/AircraftApp.qml` and `apps/ShipsApp.qml` say only what differs |
| `src/music.*` | The Media app's sources (`Music` in QML): the head unit's own music in `/data/media/music` (Local) and the music on a USB drive, played through Qt Multimedia. See [Music sources](#music-sources) |
| `src/wake.*` | The wake word (`Wake` in QML): `pw-record` from the same microphone into `godwit-wake` ([../wake](../wake)), which listens for "Hey Peregrine" |
| `src/llm.*` | The language model (`Llm` in QML): sends a spoken request the patterns miss to the NPU model service on the head unit (`godwit-llm`, [../llm](../llm), `127.0.0.1:11434`) and returns the command it wrote |
| `qml/Intents.js` | The voice assistant's commands (directions, calls, texts, the radio, music and ending the route): the patterns that understand them, contact matching, and the check on what the language model wrote |
| `src/router.*` | Routing (`Router` in QML): Valhalla, linked in as a library and run on its own thread, plans the route to a chosen place. Gives the distance, time, the line for the map and the turn-by-turn steps |
| `src/canbus.*` | The two CAN ports (`CanBus` in QML): what each is connected to, its rates and listen-only, saved to `can.conf` and applied by `godwit-can-apply` as root; their status, and rate detection |
| `src/trailcurrent.*` | The TrailCurrent bus (`TrailCurrent` in QML): the camper's lights, relays, battery, solar, tanks, level, thermostat, air and door sensors, read and commanded over SocketCAN on the port set to TrailCurrent. See [TrailCurrent bus](#trailcurrent-bus) |
| `src/dbc.*` | Reads a DBC file and decodes and encodes CAN frames with it, by message and signal name |
| `src/tributary.h` | The Ambient app's frame for the Tributary development board (`0x6F0`), built by hand because that board's messages are not in TrailCurrent.dbc. See [TrailCurrent bus](#trailcurrent-bus) |

Wi-Fi and Bluetooth use the real services on the head unit only (the eglfs
display). Elsewhere, Settings shows demo networks and phones so the simulator
leaves a PC's own radios alone. To test against real or mock services on a PC,
set `GODWIT_CONNMAN_BUS`, `GODWIT_BLUEZ_BUS`, `GODWIT_OFONO_BUS` or
`GODWIT_OBEX_BUS` to `system` or `session`. Each logs to the journal under
`godwit.net`, `godwit.bt`, `godwit.calls`, `godwit.phonebook` and
`godwit.messages`. The same rule covers calls, contacts and messages.

## Try it on a PC

The simulator runs this UI on a Linux PC, with the screen and both encoders in
one window, so you can try every screen and knob without building or flashing
an image. Setup, controls and options are in
**[docs/simulator.md](docs/simulator.md)**. In short:

```sh
cmake -S hmi -B build/hmi -DCMAKE_PREFIX_PATH=<qt6 prefix>
cmake --build build/hmi
build/hmi/godwit-hmi --sim
```

Every screen runs straight away. The map also needs the map engine and map
data prepared once, as the guide describes; after that the same command shows
it.

### Maps, search and routing

All three are offline and read a Headwaters map bundle installed on the
head unit; nothing in the HMI reaches the network for them. Installing a
bundle is covered in [../os/docs/maps.md](../os/docs/maps.md).

- **Map**: MapLibre reads the bundle's PMTiles directly from disk, with the
  Headwaters styles rewritten by `os/meta-godwit/recipes-godwit/godwit-map-style/files/godwit-style.py`.
  The route being previewed or driven is drawn on it as a line (`NavMap.qml`).
- **Search**: `Places` queries Photon, a local service on the head unit.
  Photon starts after the HMI, so for the first seconds after boot the search
  box says *Search is starting up*.
- **Routing**: `Router` runs Valhalla in-process. Choosing a search result
  plans the route for the preview; **Start** copies its steps into
  `Hmi.steps`, which the maneuver card, the ETA and the knob rings read.
  Valhalla is optional at build time: CMake finds it with pkg-config
  (`libvalhalla`), and without it, as in the simulator, routing reports
  unavailable.

- **Position**: the map follows the vehicle from the GNSS receiver until it
  is dragged (Recenter resumes), and search ranking, routes and guidance all
  start from it. **Start** recentres on the vehicle and resumes following, at
  zoom 17 when the first maneuver is under half a mile away, 16 under 3
  miles, and 15 beyond. The map starts in 3D with the direction of travel up,
  turned to the receiver's course while moving faster than 3 mph; the buttons
  on the map switch to 2D and to north up (**N**). Guidance follows the vehicle along the route's line: the
  distance to the next maneuver counts down, steps advance as each is passed,
  prompts show at 0.5 and 0.1 mi, and two seconds more than 80 m off the line
  plan a new route from where the vehicle is, setting off the way it is
  going. "Route updated" is spoken for the first one; more new routes within a
  minute of the last are silent, and do not repeat a prompt already spoken. Without a fix (or in the
  simulator) everything uses a fixed position in Moab, Utah.

On the head unit everything is installed in place. Elsewhere, point the HMI
at your own copies ([docs/simulator.md](docs/simulator.md#2-prepare-the-map-data-once)):

| Variable | Default |
|---|---|
| `GODWIT_MAP_STYLE_DIR` | `/usr/share/godwit/maps` (contains `styles/`, `fonts/`, `sprites/`) |
| `GODWIT_MAP_DATA` | `/data/maps/current/tiles.pmtiles` |
| `GODWIT_PHOTON_URL` | `http://127.0.0.1:2322` |
| `GODWIT_VALHALLA_CONFIG` | `/etc/valhalla/valhalla.json` |
| `GODWIT_GNSS_DEVICE` | `/dev/gnss-i2c`. A file of recorded `UBX-NAV-PVT` messages is played back at 25 a second instead |
| `GODWIT_IMU_DEVICE` | `/dev/gnss-i2c` |

- **Voice guidance**: with Voice Guidance on (Settings > Navigation, or hold
  the left knob while a prompt shows to turn it off), the route's start is
  spoken as it begins ("Drive east on Main Street. Then turn right onto
  Center Street."), each maneuver at 2 miles (when the leg is longer than 3),
  half a mile and as it is reached, and a new route or the arrival when they
  happen. The words are Valhalla's own spoken instructions. Prompts are
  silent during a call. Their loudness is the guidance volume (the
  navigation role): while a prompt is speaking, and for two seconds after,
  the left knob turns the guidance volume instead of the media volume, in
  any gear; press skips the prompt and hold turns voice guidance off; `GODWIT_VOICE=1` turns them on off the head unit, with
  `GODWIT_PIPER` and `GODWIT_PIPER_VOICE` pointing at Piper and a voice.

Search, routing, the receiver and the voice log to the journal under
`godwit.places`, `godwit.route`, `godwit.gnss` and `godwit.voice`.

The logs normally say what happened, without what anyone said, their messages or
which phone. **Settings > System > Verbose Logging** adds those and more detail,
as `godwit.*` debug messages, for troubleshooting. It stays on through restarts
until it is turned off, which clears the journal, for every service. The journal
is kept in memory, so it is also gone at power off.

The HMI's user cannot clear the journal or restart the head unit itself, and the
image has no polkit. It leaves a file in its runtime directory instead, and
`godwit-clear-logs.path` and `godwit-restart.path` act on it as root.

### Music sources

The Media app plays from three sources, chosen with the buttons along the
bottom of the screen or by holding the right knob. One plays at a time:
choosing another, tuning the radio or a phone starting its music pauses the
rest. A call pauses the music and resumes it when the call ends. The media
volume starts at 10% every time the HMI starts, so the cabin is never loud at
power-on.

| Source | Plays | Needs |
|---|---|---|
| **Local** | Music imported into `/data/media/music`. Browse by All Songs, album or artist. | Nothing. **Import from USB** copies a drive's music in. |
| **USB** | The music on a plugged-in drive, straight from the drive | A drive (mounted read-only under `/run/godwit-usb`) |
| **Bluetooth** | The connected phone's music (A2DP and AVRCP) | A paired phone |

**Browse** on the right card holds a source's albums and artists; the right
knob turns through them and presses to play, in any gear. On **Up Next**, the
row the knob is on follows the playing song when a song ends or is skipped,
unless the driver has turned to another row.
For voice, `Hmi.playMusic(words, source, shuffle)` plays the best match from a source
(the one heard now, or Local): an artist or album by name, or else the songs whose
titles match.

| Variable | Default |
|---|---|
| `GODWIT_MUSIC_DIR` | `/data/media/music` |
| `STATE_DIRECTORY` | Where settings are kept; set by systemd on the head unit, `~/.local/share/godwit-hmi` elsewhere |

They log under `godwit.music`.

### TrailCurrent bus

The Lights, Energy, Water and Level apps, the camper thermostat in Climate,
and the gas, CO and door alerts come from the TrailCurrent modules over the
CAN port set to **TrailCurrent bus** in Settings › CAN Buses (`src/trailcurrent.*`).
The HMI opens a raw CAN socket itself; the `godwit` user needs no extra
rights for that.

- Every message is decoded and encoded by name from `TrailCurrent.dbc`,
  which the `trailcurrent-dbc` recipe installs to `/usr/share/dbc/` from the
  [TrailCurrent documentation](https://github.com/trailcurrentoss/TrailCurrentDocumentation).
  A message missing from it is logged under `godwit.can` and left out.
- Lights are set with TorrentBrightness (`[channel, level]`), never with a
  single-channel toggle, which would undo itself if sent twice. Switchback
  relays only have a toggle, so one is sent only when the relay's status
  differs from what is wanted, checked after 300 ms and retried once.
- Therma's setpoint is requested; the screen shows the setpoint Therma
  broadcasts back, with "Setting …" while a request is on its way.
- Nothing on the bus acknowledges a command: one has worked when the module's
  status frame says so. A light that does not follow within a second, or a
  relay that does not switch, says so in a toast.
- Commands are refused, with the reason, while the port is listen-only, down
  or bus-off, or the module has not been heard for 3 seconds.
- The Lights screen shows the light buttons set up in Settings ›
  TrailCurrent › Light Buttons. Each has a label, an icon and a target: a
  Torrent channel or a Switchback relay, by address (1-3) and output (1-8),
  and Torrent channels can be marked dimmable. Any number of buttons may
  drive one output, so rearranging them is only choosing each one's target.
  Changes save as they are made. The icons are the Font Awesome Solid set the
  other TrailCurrent screens use (`qml/FaIcons.js`, kept in step with the
  Headwaters frontend's `fireside-icons.js`), stored by the same key.
- The Ambient app sets an LED strip to a colour picked on a wheel, or to a
  rainbow, at a brightness. It drives the Tributary development board, whose
  command (`0x6F0`: mode, red, green, blue, brightness, with brightness 0 for
  off) is not in TrailCurrent.dbc, so `src/tributary.h` builds it by hand. A
  dedicated ambient lighting module with its own messages will replace it,
  and only that file will change. A frame goes on every change, about 20 a
  second while a finger drags round the wheel, always ending with the last.
  Tributary reports nothing back, so the screen shows what was last sent.
  The setting is kept, but not sent at start-up, so the strip is left as it
  is until it is changed. The right knob turns round the wheel (brightness
  while Rainbow is on), press switches Rainbow, and hold sets brightness.
- The light buttons, the modules found by their status frames, the names
  given to doors, which doors warn while driving and the Ambient setting are
  kept in `trailcurrent.json` beside the other settings (Settings › TrailCurrent).
  A Picket or Switchback input is listed once it has been seen closed: one
  with nothing connected reads open for ever.

On the head unit the screens show only what the bus reports: what has not
been heard shows as a dash or "No data", never a made-up value. Elsewhere the
simulator keeps its demo data, unless `GODWIT_TRAILCURRENT_IFACE` names an
interface. To drive it from a PC with a virtual bus (`can-utils` provides
`cansend` and `candump`):

```sh
sudo modprobe vcan
sudo ip link add vcan0 type vcan && sudo ip link set vcan0 up
GODWIT_TRAILCURRENT_IFACE=vcan0 GODWIT_TRAILCURRENT_DBC=<path to TrailCurrent.dbc> \
    build/hmi/godwit-hmi --sim --app lights
cansend vcan0 01B#FF00800000000000   # Torrent 1: Light 1 full, Light 3 half
cansend vcan0 020#0000000002000000   # Borealis: carbon monoxide alarm
candump vcan0                        # what the HMI sends (6F0#... from Ambient)
```

| Variable | Default |
|---|---|
| `GODWIT_TRAILCURRENT_IFACE` | The port set to TrailCurrent in Settings; set, the simulator uses this interface and shows bus data |
| `GODWIT_TRAILCURRENT_DBC` | `/usr/share/dbc/TrailCurrent.dbc` |

The tests check the DBC reader against cantools and run the TrailCurrent
logic against frames fed in through a socket pair, with no CAN interface:

```sh
cmake -S hmi -B build/hmi -DGODWIT_TESTS=ON && cmake --build build/hmi
GODWIT_TRAILCURRENT_DBC=<path to TrailCurrent.dbc> ctest --test-dir build/hmi
```

`tests/dbc_fixtures.json` was made from that DBC by
`tests/make_dbc_fixtures.py`; make it again when the DBC changes.

The vehicle bus is not read yet. It will go through AGL's KUKSA databroker,
with a DBC made for each vehicle.

### Energy screen sky

The Energy screen opens on the real sky over the camper, with the van under
it (`src/solar.*`, `qml/components/EnergySky.qml`). Everything is worked out
on the head unit, with no network:

- The sun's and moon's places, sunrise, sunset and moonrise, and the moon's
  phase come from the last GPS position and the clock. The pill names the
  phase at night ("Night · Waning Gibbous · rises 8:21 PM").
- Cloud is judged by comparing Solstice's solar watts with what a clear sky
  would give the array at the sun's present height, smoothed over about two
  minutes with hysteresis: full sun, partly cloudy, or cloudy or shaded (the
  panels cannot tell cloud from a tree). It is judged only while the charger
  is in Bulk, because Absorption and Float hold the panels back on purpose,
  and only with the sun more than 8° up.
- After dark, the time the battery lasts is set against the next sunrise.
- Settings › Solar / House Battery holds the array's rated watts (needed for
  the cloud judgement) and the battery's amp-hours (for "full by"). Without
  them the screen still shows the sun or moon.
- Solar Today adds up the charger's watts since local midnight.

The settings, Solar Today and the last position (rounded to about a
kilometre) are kept in `solar.json` beside the other settings, so the factory
reset erases them. The art and how it was made are in `assets/energy/`. To
preview any hour on a PC, hold the sky's clock there:

```sh
GODWIT_SOLAR_AT=2026-11-27T17:10:00-07:00 build/hmi/godwit-hmi --app energy --dark
```

### Level screen

The Level screen shows the parked van's tilt from the side and from behind
(drawn four times steeper, so a one-degree slope shows), the van from above
with a bull's-eye level, and in plain words which wheels to raise and by how
much (`src/leveling.*`, `qml/apps/LevelApp.qml`).

- Pitch and roll come from Plateau on the TrailCurrent bus. Everything else
  is worked out here from those two angles and the wheelbase and track, the
  same sums Plateau does, so a tilt sensor wired to the head unit can take
  Plateau's place without changing the screen.
- Settings › Leveling holds what the user levels with: boards or blocks (each
  with its own thickness, and the most the user will stack under one wheel)
  or ramps that rise as a wheel is driven up them (with their height). A
  wheel that would need more than that is "too steep". It also holds the
  wheelbase, track width and Plateau's mounting (floor, left wall, right
  wall). The last three are sent to Plateau (`LevelingConfig`), which saves
  them; Plateau does not report them back, so whichever of Godwit or
  Headwaters sets them last wins.
- Every wheel within 10 mm of the highest counts as level.
- Plateau's status frame says whether its sensor is connected and calibrated;
  Settings › Leveling shows it.

The settings are kept in `level.json` beside the other settings. The art and
how it was made are in `assets/level/`.

### Clock

Settings > Units, Date & Time sets the system clock through
systemd-timedated, which also writes the board's battery-backed RTC. With
**Set Time Automatically** on, the clock follows the GNSS receiver's UTC time
(there is no network time: the head unit is offline). With it off, **Date**,
**Hour** and **Minute** rows step the clock by touch or the right knob. **Time
Zone** sets the system zone (Mountain is `America/Denver`). The `godwit` user
may do both by a polkit rule the HMI recipe installs. Like other system
services, this is used on the head unit only; set `GODWIT_TIMEDATE_BUS` to try
it elsewhere. It logs under `godwit.clock`.

### Text messages

A new text on the connected phone raises a banner with the sender's name (from
the phone's contacts when it is one) and announces "Message from …". **Read**
(the left knob's press) downloads the message and reads it aloud with the
navigation voice; **Dismiss** (the right knob's press) closes the banner. It
closes by itself after 12 seconds. The text is never shown on screen, and a
message is only marked read on the phone when Read downloads it. A message
arriving during a call waits until the call ends. Turning either knob while
the banner is up still does what it would without it.

When the message has been read, the voice asks whether you want to reply and
listens for yes or no. The banner also offers **Reply**, and waits 10 seconds for
a press if no answer is heard.
Reply asks for your message and plays a tone, then listens on the microphone
(music is muted meanwhile) and stops when you
pause, or when you press **Done Talking**. whisper.cpp writes out what you said
on the head unit, the HMI reads it back, and **Send** texts it to the sender
through the phone; holding Send listens again, **Cancel** drops it. On the head
unit, dictation records from `godwit-mic`, the default microphone through
WebRTC's processing ([Layer: `meta-godwit`](../os/README.md#layer-meta-godwit)).
`godwit-hmi.service` sets `GODWIT_MIC` to it; set that to another source's node
name to use another, or leave it out for PipeWire's default source. It logs
under `godwit.dictation`. In the simulator,
Reply pretends to hear a fixed sentence.

Messages come over Bluetooth MAP from the same obexd as the contacts. The HMI
keeps a MAP session open while the phone is connected; obexd registers it for
the phone's notifications, and the phone sends them to obexd's notification
server. An iPhone sends them only with **Show Notifications** turned on for
Godwit in Settings › Bluetooth › (i). Each phone's **Message Notifications**
switch in Settings › Bluetooth turns this off for that phone. In the
simulator, **Text Message** shows a demo message and Read shows its text in a
toast, as there is no voice there.

### Voice assistant

Say **"Hey Peregrine"**, wait for the chime, then ask for one of these:

| Say | Does |
|---|---|
| "Get directions to Arches National Park", "Take me to the nearest gas station", "Directions to Maya's house" | Searches for the place, or for a contact's address when the place is a contact with one on the phone, and opens the route preview of the first match, saying how far and how long. **Press** the right knob to start, as with a place picked by hand. |
| "Call Maya", "Call 435 555 0142", "Dial four three five…" | Calls the contact (the closest name in the phone's contacts or recent calls) or the number |
| "Send a text to Jordan", "Text Maya I'm running late", "Send a message to 801 555 1212 saying on my way" | Asks for the message unless it was said, reads it back, and **Send** texts it, as a reply to a message does |
| "Set the radio to 101.9", "Radio preset 3" | Tunes the radio. AM is answered with a note that the tuner only receives FM. A frequency that is no station ("Set the radio to 87.5") is answered with the band's range, and nothing is tuned |
| "Play Rumours from my library", "Put on some Johnny Cash", "Play Rumours from my library" | Plays it on the named source, or the one playing, or the first that is set up (`Hmi.playMusic`) |
| "Play my library", "Shuffle my music", "Play Tom Petty on shuffle", "Play some music" | "My library", "my music" or "all my songs" plays the whole Local library; "shuffle", "shuffled" or "on shuffle" turns shuffle on first (saying nothing leaves it as it was); "some music" plays the source chosen now |
| "Cancel the route", "Stop navigation" | Asks first: **End Route** (left knob) ends it, **Keep Route** (right knob), "no" or a pause keeps it. "Yes" ends it too. |
| "Mute the music", "Silence", "Unmute", "Turn the sound back on" | Mutes or unmutes whatever is playing. Music keeps its place silently; the radio's tuner stops until it is unmuted. Asking for something to play, turning the knob or pressing it also brings the sound back. |

The banner shows what was heard. Listening stops when you pause or press **Done Talking**
(left knob); **Cancel** (right knob) drops the request. Music is muted while the
microphone is open. Settings > Voice Assistant turns the wake word off.

The wake word and speech to text hear `godwit-mic`, as dictation does. It evens out a
near or far voice, takes out fan and road noise, and cancels what the head unit itself
is playing, so any plugged-in microphone does the job of a speakerphone.

Numbers can be said as digits or words; Whisper's usual mishearings ("for" for 4,
"to" for 2) still count as digits. Names are matched in the phone's contacts and then
its recent calls, so a phone that does not share its contacts can still be called back.
Contact addresses come from the phone's contacts (PBAP `ADR`, home first) and are only
used for a close name match, so a place is never taken for a person.

Patterns in `qml/Intents.js` understand most ways of asking straight away. Anything
else goes to the language model on the board's NPU (Llama 3.2 1B on the Dragon Q6A,
Qwen3 1.7B on the reComputers), which turns it into one of these commands or says it
is not one.

**Questions and everything else.** What is no command the model answers instead:
"How tall is the Sears Tower?", "What is an Arduino?", "Tell me a bedtime story". The
answer is spoken a sentence at a time while the model is still writing (`Llm.converse`,
`Voice.queue`), and the banner shows the sentence being spoken. Answers are two or
three sentences unless you ask for a story or more detail. **Cancel** (right knob) or
"Hey Peregrine" stops it, and "Hey Peregrine" then listens again. The last three
exchanges are kept for three minutes, so "and how old is it?" follows on. The model
is told the date and time, and that it is offline: it can't know news, weather,
traffic or prices. It can be wrong about facts. A navigation prompt cuts into an
answer, and the answer carries on after it.

On a board without the NPU service, requests the patterns miss get "I can help with
directions, calls, texts, music and the radio." Listening for the wake word stops
during calls. Speech to text is the same whisper.cpp as dictation; a board can pick
its Whisper model and thread count (`WHISPER_MODEL`, `WHISPER_THREADS` in its machine
config, passed to the HMI by `godwit-hmi.service.d/godwit-whisper.conf`).

Everything runs on the head unit: the wake word (`godwit-wake`, about 4% of one core),
speech to text, the language model and the voice. They log under `godwit.wake` and
`godwit.llm`; the model service logs to `journalctl -u godwit-llm`.

| Variable | Default |
|---|---|
| `GODWIT_WAKE` | `1` turns the wake word on off the head unit |
| `GODWIT_MIC` | `godwit-mic` on the head unit (`godwit-hmi.service`); unset, PipeWire's default source |
| `GODWIT_WAKE_BIN` | `/usr/bin/godwit-wake` |
| `GODWIT_WAKE_DIR` | `/usr/share/godwit/wake` (the three models) |
| `GODWIT_LLM` | `1` uses the language model off the head unit |
| `GODWIT_LLM_URL` | `http://127.0.0.1:11434` |
| `GODWIT_WHISPER_MODEL` | `/usr/share/whisper/ggml-base.en.bin`; the RK3576 uses `ggml-base.en-q8_0.bin` |
| `GODWIT_WHISPER_THREADS` | `4`; the RK3576 uses `8` |

In the simulator, **Hey Peregrine** pretends to hear one demo request after another,
and `--ask "Call Maya"` acts as if that request was said just after start-up.

## Licences

Ionicons (MIT) in `assets/icons/` (`trending-up-back.svg` is `trending-up`
mirrored, for bearing left), except `mode-fan.svg`, `seat-heat.svg` and
`seat-vent.svg`, which are Material Symbols (Apache-2.0, Google LLC). Inter
(OFL-1.1) in `assets/fonts/`.
The vehicle and water tank renders in `assets/vehicle/` and `assets/water/`
were generated for this project; each folder's README gives the prompts and
steps to make them again.
