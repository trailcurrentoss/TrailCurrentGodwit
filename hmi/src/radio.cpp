#include "radio.h"
#include "music.h"

#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLoggingCategory>
#include <QProcess>
#include <QVariantMap>

#include <algorithm>

Q_LOGGING_CATEGORY(lcRadio, "godwit.radio")

namespace {

constexpr int kPresets = 6;
// What godwit-radio counts as a station; see its main.cpp
constexpr double kStationDb = 9.0;
constexpr double kStationRms = 0.03;
// With no dongle, how often to try anyway when no USB device has come or gone
constexpr qint64 kNoTunerRetryMs = 60000;

int hzOf(double mhz)
{
    return qRound(mhz * 10) * 100000;
}

// A signal to noise ratio as 0..1: noise reads 3 dB, the strongest stations
// nearly 20
double signalOf(double snrDb)
{
    return qRound(std::clamp((snrDb - 3) / 16, 0.0, 1.0) * 20) / 20.0;
}

// Programme types as North America's RBDS has them (NRSC-4-B). 27 and 28 are
// unassigned
QString genreOf(int pty)
{
    static const char *const names[] = {
        "", "News", "Information", "Sports", "Talk", "Rock", "Classic Rock", "Adult Hits",
        "Soft Rock", "Top 40", "Country", "Oldies", "Soft", "Nostalgia", "Jazz", "Classical",
        "R&B", "Soft R&B", "Language", "Religious Music", "Religious Talk", "Personality",
        "Public", "College", "Spanish Talk", "Spanish Music", "Hip-Hop", "", "", "Weather",
        "Emergency Test", "Emergency",
    };
    return pty >= 0 && pty < 32 ? QString::fromLatin1(names[pty]) : QString();
}

// The USB devices there are, to tell when one is plugged in or pulled out
QString usbDevices()
{
    return QDir(QStringLiteral("/sys/bus/usb/devices"))
        .entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)
        .join(QLatin1Char(' '));
}

} // namespace

Radio::Radio(QObject *parent)
    : QObject(parent)
    , m_bin(qEnvironmentVariable("GODWIT_RADIO_BIN", QStringLiteral("/usr/bin/godwit-radio")))
{
    const bool wanted = qEnvironmentVariableIntValue("GODWIT_RADIO") == 1
        || QGuiApplication::platformName() == QLatin1String("eglfs");
    m_available = wanted && QFileInfo::exists(m_bin);

    const QVariantMap saved = loadSettings(QStringLiteral("radio"));
    const int hz = saved.value(QStringLiteral("hz")).toInt();
    if (fm::onChannel(hz))
        m_hz = hz;
    m_presets = saved.value(QStringLiteral("presets")).toList();
    while (m_presets.size() < kPresets)
        m_presets.append(QVariantMap{ { QStringLiteral("b"), QStringLiteral("FM") }, { QStringLiteral("f"), 0.0 } });
    // "stations" replaced "names", which could hold a frame of scrolling text
    // saved as a name: those are let go, to be learned again
    const QVariantMap names = saved.value(QStringLiteral("stations")).toMap();
    for (auto it = names.begin(); it != names.end(); ++it) {
        const QVariantMap n = it.value().toMap();
        const QString name = n.value(QStringLiteral("n")).toString();
        if (!name.isEmpty())
            m_names.insert(it.key().toInt(), { name, n.value(QStringLiteral("pi")).toInt() });
    }
    for (const QVariant &pi : saved.value(QStringLiteral("scrolling")).toList())
        m_scrolling.insert(pi.toInt());
    m_name = m_names.value(m_hz).name;

    m_tuneDelay.setSingleShot(true);
    m_tuneDelay.setInterval(60);
    connect(&m_tuneDelay, &QTimer::timeout, this, [this] {
        send("tune " + QByteArray::number(m_hz) + '\n');
    });
    m_retry.setSingleShot(true);
    m_retry.setInterval(2000);
    connect(&m_retry, &QTimer::timeout, this, [this] {
        // Each try starts the helper and a player, and PipeWire links them up.
        // With no dongle, try again when a USB device comes or goes, or now
        // and then in case that was missed.
        if (!m_tunerFound && usbDevices() == m_usbSeen && m_sinceTry.elapsed() < kNoTunerRetryMs) {
            m_retry.start();
            return;
        }
        start();
    });
    m_saveDelay.setSingleShot(true);
    m_saveDelay.setInterval(2000);
    connect(&m_saveDelay, &QTimer::timeout, this, &Radio::save);
}

Radio::~Radio()
{
    if (m_saveDelay.isActive())
        save();
    // So that its ending does not start another
    m_active = false;
    stop();
    // Give it the chance to hand the dongle back before the process goes
    if (m_exiting && !m_exiting->waitForFinished(500))
        m_exiting->kill();
}

void Radio::setActive(bool active)
{
    if (active == m_active)
        return;
    m_active = active;
    emit activeChanged();
    if (active)
        start();
    else
        stop();
}

void Radio::setFrequency(double mhz)
{
    const int hz = hzOf(mhz);
    if (!m_available || hz == m_hz || !fm::onChannel(hz))
        return;
    m_hz = hz;
    // Takes over from a seek or a scan in progress
    m_seeking = false;
    m_scanning = false;
    clearStation();
    emit tunedTo(frequency());
    m_saveDelay.start();
    if (m_helper)
        m_tuneDelay.start();
}

void Radio::seek(int direction)
{
    if (!m_helper)
        return;
    m_tuneDelay.stop();
    m_seeking = true;
    m_scanning = false;
    clearStation();
    send(direction < 0 ? "seek -1\n" : "seek 1\n");
}

void Radio::savePresets(const QVariantList &presets)
{
    if (presets == m_presets)
        return;
    m_presets = presets;
    emit presetsChanged();
    m_saveDelay.start();
}

QString Radio::nameAt(double mhz) const
{
    return m_names.value(hzOf(mhz)).name;
}

double Radio::signalAt(double mhz) const
{
    return m_levels.value(hzOf(mhz), 0.0);
}

QVariantList Radio::known() const
{
    QVariantList out;
    out.reserve(m_names.size());
    for (auto it = m_names.begin(); it != m_names.end(); ++it)
        out.append(QVariantMap{ { QStringLiteral("f"), it.key() / 1e6 }, { QStringLiteral("n"), it.value().name } });
    return out;
}

bool Radio::presetsEmpty() const
{
    return std::all_of(m_presets.begin(), m_presets.end(), [](const QVariant &p) {
        return p.toMap().value(QStringLiteral("f")).toDouble() <= 0;
    });
}

void Radio::start()
{
    if (!m_available || !m_active || m_helper)
        return;
    // The dongle cannot be opened twice; finished() starts this again
    if (m_exiting)
        return;

    m_helper = new QProcess(this);
    m_player = new QProcess(this);
    m_buffer.clear();
    m_helper->setStandardOutputProcess(m_player);
    m_player->setStandardOutputFile(QProcess::nullDevice());
    m_player->setStandardErrorFile(QProcess::nullDevice());

    QProcess *helper = m_helper;
    connect(helper, &QProcess::readyReadStandardError, this, [this, helper] {
        if (helper == m_helper)
            readHelper();
    });
    connect(helper, &QProcess::errorOccurred, this, [helper](QProcess::ProcessError e) {
        qCWarning(lcRadio) << "godwit-radio" << e << helper->errorString();
    });
    connect(helper, &QProcess::finished, this, [this, helper](int code) {
        helper->deleteLater();
        if (helper == m_exiting) {
            m_exiting = nullptr;
            updateHeld();
            start();
            return;
        }
        if (helper != m_helper)
            return;
        // By itself: the dongle was pulled out, or was never there
        qCInfo(lcRadio) << "tuner stopped" << code;
        m_helper = nullptr;
        if (m_player) {
            m_player->kill();
            m_player->deleteLater();
            m_player = nullptr;
        }
        m_seeking = m_scanning = false;
        m_receiving = false;
        m_signal = 0;
        m_helperHz = 0;
        // 2 is no dongle. Otherwise it was the sound that stopped: PipeWire
        // starts after the HMI, and restarts on a deploy.
        if (code == 2) {
            m_tunerFound = false;
            m_usbSeen = usbDevices();
            m_sinceTry.start();
        }
        updateHeld();
        emit stateChanged();
        if (m_active)
            m_retry.start();
    });

    // The sound first, so it is there for the tuner's first samples
    m_player->start(QStringLiteral("pw-play"),
                    { QStringLiteral("--raw"), QStringLiteral("--rate"), QStringLiteral("57000"),
                      QStringLiteral("--channels"), QStringLiteral("2"), QStringLiteral("--format"), QStringLiteral("s16"),
                      QStringLiteral("--media-role"), QStringLiteral("Multimedia"), QStringLiteral("-") });
    m_helper->start(m_bin, { QStringLiteral("--freq"), QString::number(m_hz) });
    updateHeld();
    qCInfo(lcRadio) << "listening on" << frequency();
}

void Radio::updateHeld()
{
    const bool held = m_helper || m_exiting;
    if (held == m_held)
        return;
    m_held = held;
    emit tunerHeldChanged();
}

void Radio::stop()
{
    m_retry.stop();
    m_tuneDelay.stop();
    if (m_player) {
        m_player->kill();
        m_player->deleteLater();
        m_player = nullptr;
    }
    if (m_helper) {
        // Closing its stdin ends it, which lets it hand the dongle back cleanly.
        // Not waited for here: this is the UI's thread.
        QProcess *helper = m_helper;
        m_helper = nullptr;
        m_exiting = helper;
        helper->closeWriteChannel();
        QTimer::singleShot(1500, helper, [helper] { helper->kill(); });
    }
    m_seeking = m_scanning = false;
    m_receiving = false;
    m_signal = 0;
    m_stereo = false;
    m_helperHz = 0;
    updateHeld();
    emit stateChanged();
}

void Radio::send(const QByteArray &command)
{
    if (m_helper)
        m_helper->write(command);
}

void Radio::readHelper()
{
    m_buffer += m_helper->readAllStandardError();
    int nl;
    while ((nl = m_buffer.indexOf('\n')) >= 0) {
        const QString line = QString::fromUtf8(m_buffer.left(nl));
        m_buffer.remove(0, nl + 1);
        handleLine(line);
    }
}

void Radio::handleLine(const QString &line)
{
    const int space = line.indexOf(QLatin1Char(' '));
    const QString key = space < 0 ? line : line.left(space);
    const QString value = space < 0 ? QString() : line.mid(space + 1);

    // RDS is about the station godwit-radio is on. Just after a turn of the
    // knob that is still the last one, whose name must not be saved as this
    // one's. "ps" is not read at all: it can be a frame of scrolling text.
    static const QStringList rds { QStringLiteral("pi"), QStringLiteral("call"), QStringLiteral("name"),
                                   QStringLiteral("scrolling"), QStringLiteral("pty"), QStringLiteral("rt") };
    if (rds.contains(key) && m_helperHz != m_hz)
        return;

    if (key == QLatin1String("status")) {
        const QStringList p = value.split(QLatin1Char(' '));
        if (p.size() < 4)
            return;
        const double snr = p[0].toDouble(), rms = p[1].toDouble();
        const bool receiving = snr >= kStationDb && rms >= kStationRms;
        const double signal = signalOf(snr);
        const bool stereo = p[3].toDouble() > 0.3;
        // Status comes only while listening, settled on m_helperHz
        if (m_helperHz)
            m_levels.insert(m_helperHz, receiving ? signal : 0.0);
        if (receiving == m_receiving && signal == m_signal && stereo == m_stereo)
            return;
        m_receiving = receiving;
        m_signal = signal;
        m_stereo = stereo;
        emit stateChanged();
    } else if (key == QLatin1String("tuned")) {
        const int hz = value.toInt();
        m_helperHz = hz;
        // A scan's sweep is not shown; the dial stays where it was
        if (m_scanning)
            return;
        // Only a seek moves the dial. A knob turned since is what counts.
        if (hz != m_hz && (m_seeking || !m_tuneDelay.isActive())) {
            m_hz = hz;
            clearStation();
            emit tunedTo(frequency());
        }
    } else if (key == QLatin1String("seekdone")) {
        m_seeking = false;
        m_saveDelay.start();
        emit stateChanged();
    } else if (key == QLatin1String("station")) {
        const QStringList p = value.split(QLatin1Char(' '));
        if (p.size() == 2) {
            m_found.append({ p[0].toInt(), p[1].toDouble() });
            m_levels.insert(p[0].toInt(), signalOf(p[1].toDouble()));
        }
    } else if (key == QLatin1String("scandone")) {
        m_scanning = false;
        applyScan();
    } else if (key == QLatin1String("pi")) {
        bool ok = false;
        const int pi = value.toInt(&ok, 16);
        if (!ok || pi == m_pi)
            return;
        // Another station on this frequency: what the last one sent is not its
        if (m_pi) {
            m_call.clear();
            m_steady.clear();
        }
        m_pi = pi;
        learnName();
    } else if (key == QLatin1String("call")) {
        m_call = value;
        learnName();
    } else if (key == QLatin1String("name")) {
        m_steady = value;
        learnName();
    } else if (key == QLatin1String("scrolling")) {
        markScrolling();
    } else if (key == QLatin1String("pty")) {
        m_genre = genreOf(value.toInt());
        emit stateChanged();
    } else if (key == QLatin1String("rt")) {
        m_text = value;
        emit stateChanged();
    } else if (key == QLatin1String("ready")) {
        if (!m_tunerFound) {
            m_tunerFound = true;
            emit stateChanged();
        }
        if (presetsEmpty()) {
            qCInfo(lcRadio) << "no presets yet: scanning the band";
            m_found.clear();
            // The scan measures the whole band: what it does not find is not there
            m_levels.clear();
            m_scanning = true;
            clearStation();
            send("scan\n");
        }
    } else if (key == QLatin1String("error")) {
        qCInfo(lcRadio) << "no tuner";
    }
}

void Radio::clearStation()
{
    m_pi = 0;
    m_call.clear();
    m_steady.clear();
    m_genre.clear();
    m_text.clear();
    // What it was called last time, until it says so again
    m_name = m_names.value(m_hz).name;
    m_receiving = false;
    m_signal = 0;
    m_stereo = false;
    emit stateChanged();
}

// The strongest stations become the presets, in order up the band, and the
// strongest of all plays
void Radio::applyScan()
{
    qCInfo(lcRadio) << "found" << m_found.size() << "stations";
    auto found = m_found;
    m_found.clear();
    std::sort(found.begin(), found.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    if (found.isEmpty()) {
        emit stateChanged();
        return;
    }
    const int strongest = found.first().first;
    found = found.mid(0, kPresets);
    std::sort(found.begin(), found.end(), [](const auto &a, const auto &b) { return a.first < b.first; });

    QVariantList presets;
    for (const auto &f : std::as_const(found))
        presets.append(QVariantMap{ { QStringLiteral("b"), QStringLiteral("FM") }, { QStringLiteral("f"), f.first / 1e6 } });
    while (presets.size() < kPresets)
        presets.append(QVariantMap{ { QStringLiteral("b"), QStringLiteral("FM") }, { QStringLiteral("f"), 0.0 } });
    m_presets = presets;
    emit presetsChanged();

    setFrequency(strongest / 1e6);
    emit stateChanged();
}

// The name: the PS once it has held still, unless the station has been seen
// changing it, else the name saved for this frequency, else the call sign.
// The saved name goes first so that the name does not change from call sign
// to name every time: only the first time, or when a station renames itself.
void Radio::learnName()
{
    const Named saved = m_names.value(m_hz);
    // A saved name belongs to the station it was learned from. In another
    // town the frequency can be another station's.
    const bool savedFits = !saved.name.isEmpty() && (!m_pi || !saved.pi || saved.pi == m_pi);
    const bool scrolls = m_pi && m_scrolling.contains(m_pi);

    QString name;
    if (scrolls)
        name = m_call;
    else if (!m_steady.isEmpty())
        name = m_steady;
    else if (savedFits)
        name = saved.name;
    else
        name = m_call;

    if (name != m_name) {
        m_name = name;
        emit stateChanged();
    }
    // Saved only once it is known which station this is
    if (!m_pi)
        return;
    if (!name.isEmpty()) {
        const Named now { name, m_pi };
        if (!(saved == now)) {
            m_names.insert(m_hz, now);
            emit knownChanged();
            m_saveDelay.start();
        }
    } else if (!saved.name.isEmpty() && (!savedFits || scrolls)) {
        // Another station's name, or one this station has since been seen
        // scrolling through: no name is better than the wrong one
        m_names.remove(m_hz);
        emit knownChanged();
        m_saveDelay.start();
    }
}

// Remembered by PI, not frequency: another station on this frequency elsewhere
// starts afresh
void Radio::markScrolling()
{
    m_steady.clear();
    if (m_pi && !m_scrolling.contains(m_pi)) {
        qCInfo(lcRadio) << "station" << QString::number(m_pi, 16).toUpper() << "changes its PS: named by call sign";
        m_scrolling.insert(m_pi);
        m_saveDelay.start();
    }
    learnName();
}

void Radio::save()
{
    QVariantMap names;
    for (auto it = m_names.begin(); it != m_names.end(); ++it) {
        QVariantMap n { { QStringLiteral("n"), it.value().name } };
        if (it.value().pi)
            n.insert(QStringLiteral("pi"), it.value().pi);
        names.insert(QString::number(it.key()), n);
    }
    QVariantList scrolling;
    for (const int pi : std::as_const(m_scrolling))
        scrolling.append(pi);
    std::sort(scrolling.begin(), scrolling.end(), [](const QVariant &a, const QVariant &b) { return a.toInt() < b.toInt(); });
    saveSettings(QStringLiteral("radio"), { { QStringLiteral("hz"), m_hz },
                                            { QStringLiteral("presets"), m_presets },
                                            { QStringLiteral("stations"), names },
                                            { QStringLiteral("scrolling"), scrolling } });
}
