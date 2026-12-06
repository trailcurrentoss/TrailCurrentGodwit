#include "voice.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLoggingCategory>
#include <QProcess>
#include <QtEndian>

#include <cmath>

Q_LOGGING_CATEGORY(lcVoice, "godwit.voice")

namespace {

// Piper's output as it is; the navigation role's volume (the guidance volume)
// and the master volume apply on top
constexpr double PlayVolume = 1.0;

// Two short rising notes, 22.05 kHz mono 16-bit
QByteArray chimeWav()
{
    constexpr int Rate = 22050;
    QByteArray pcm;
    for (double freq : { 660.0, 990.0 }) {
        const int n = int(Rate * 0.11);
        for (int i = 0; i < n; ++i) {
            // Soft edges, so it does not click
            const double env = std::min(1.0, std::min(i, n - i) / (Rate * 0.01));
            const qint16 v = qint16(9000 * env * std::sin(2 * M_PI * freq * i / Rate));
            char b[2];
            qToLittleEndian(v, b);
            pcm.append(b, 2);
        }
    }
    QByteArray h(44, '\0');
    auto put32 = [&h](int at, quint32 v) { qToLittleEndian(v, h.data() + at); };
    auto put16 = [&h](int at, quint16 v) { qToLittleEndian(v, h.data() + at); };
    memcpy(h.data(), "RIFF", 4);
    put32(4, 36 + pcm.size());
    memcpy(h.data() + 8, "WAVEfmt ", 8);
    put32(16, 16);
    put16(20, 1);
    put16(22, 1);
    put32(24, Rate);
    put32(28, Rate * 2);
    put16(32, 2);
    put16(34, 16);
    memcpy(h.data() + 36, "data", 4);
    put32(40, pcm.size());
    return h + pcm;
}

} // namespace

Voice::Voice(QObject *parent)
    : QObject(parent)
    , m_piper(qEnvironmentVariable("GODWIT_PIPER", QStringLiteral("/usr/lib/piper/piper")))
    , m_model(qEnvironmentVariable("GODWIT_PIPER_VOICE",
                                   QStringLiteral("/usr/share/piper/voices/en_US-ljspeech-medium.onnx")))
{
    const bool wanted = qEnvironmentVariableIntValue("GODWIT_VOICE") == 1
        || QGuiApplication::platformName() == QLatin1String("eglfs");
    m_available = wanted && QFileInfo::exists(m_piper) && QFileInfo::exists(m_model);
    // Prompts are short-lived files in the HMI's runtime directory
    m_outDir = qEnvironmentVariable("XDG_RUNTIME_DIR", QDir::tempPath()) + QStringLiteral("/voice");
}

Voice::~Voice()
{
    for (QProcess *p : { m_tts, m_player }) {
        if (p && p->state() != QProcess::NotRunning) {
            p->kill();
            p->waitForFinished(500);
        }
    }
}

bool Voice::startPiper()
{
    if (m_tts && m_tts->state() == QProcess::Running)
        return true;
    QDir().mkpath(m_outDir);
    if (!m_tts) {
        m_tts = new QProcess(this);
        m_tts->setProcessChannelMode(QProcess::SeparateChannels);
        m_tts->setStandardErrorFile(QProcess::nullDevice());
        connect(m_tts, &QProcess::readyReadStandardOutput, this, &Voice::readPiper);
        connect(m_tts, &QProcess::finished, this, [this](int code) {
            qCWarning(lcVoice) << "piper exited" << code;
            m_pending.clear();
            m_drop = 0;
            update();
        });
    }
    const QString dir = QFileInfo(m_piper).absolutePath();
    m_tts->start(m_piper, { QStringLiteral("--quiet"), QStringLiteral("--model"), m_model,
                            QStringLiteral("--espeak_data"), dir + QStringLiteral("/espeak-ng-data"),
                            QStringLiteral("--output_dir"), m_outDir });
    if (!m_tts->waitForStarted(2000)) {
        qCWarning(lcVoice) << "piper did not start:" << m_tts->errorString();
        return false;
    }
    return true;
}

void Voice::say(const QString &text)
{
    send(text, false);
}

void Voice::queue(const QString &text)
{
    send(text, true);
}

void Voice::send(const QString &text, bool queued)
{
    if (!m_available)
        return;
    QString line = text.simplified();
    if (line.isEmpty() || !startPiper())
        return;
    // The words only in verbose logging: this can be someone's message
    qCInfo(lcVoice) << (queued ? "queue" : "say") << line.size() << "characters";
    qCDebug(lcVoice) << "saying" << line;
    // Piper reads one prompt per line
    line.append(QLatin1Char('\n'));
    m_tts->write(line.toUtf8());
    m_pending.append(queued);
    update();
}

void Voice::update()
{
    const bool on = !m_pending.isEmpty() || !m_waiting.isEmpty()
        || (m_player && m_player->state() != QProcess::NotRunning);
    if (on != m_speaking) {
        m_speaking = on;
        emit speakingChanged();
    }
}

// Piper prints each finished WAV's path
void Voice::readPiper()
{
    while (m_tts->canReadLine()) {
        const QString wav = QString::fromUtf8(m_tts->readLine()).trimmed();
        if (wav.isEmpty())
            continue;
        // Stopped since: skip this one
        if (m_drop > 0) {
            --m_drop;
            QFile::remove(wav);
            continue;
        }
        const bool queued = !m_pending.isEmpty() && m_pending.takeFirst();
        if (queued) {
            // In turn, after the one playing
            m_waiting.append(wav);
            if (!m_player || m_player->state() == QProcess::NotRunning)
                playNext();
            continue;
        }
        // A newer said prompt is on its way: skip this one
        if (m_pending.contains(false)) {
            QFile::remove(wav);
            continue;
        }
        // Cuts in; what is queued carries on after it
        play(wav);
    }
    update();
}

void Voice::playNext()
{
    if (!m_waiting.isEmpty())
        play(m_waiting.takeFirst());
}

void Voice::clearQueue()
{
    for (const QString &wav : std::as_const(m_waiting))
        QFile::remove(wav);
    m_waiting.clear();
}

void Voice::play(const QString &wav)
{
    if (m_player && m_player->state() != QProcess::NotRunning) {
        m_player->disconnect(this);
        m_player->kill();
        m_player->waitForFinished(300);
        m_player->deleteLater();
        m_player = nullptr;
    }
    m_player = new QProcess(this);
    m_player->setProcessEnvironment(playerEnv());
    QProcess *player = m_player;
    connect(player, &QProcess::finished, this, [this, player, wav] {
        QFile::remove(wav);
        player->deleteLater();
        if (player == m_player) {
            m_player = nullptr;
            playNext();
        }
        update();
    });
    qCDebug(lcVoice) << "play" << wav;
    player->start(QStringLiteral("pw-play"), { QStringLiteral("--media-role"), QStringLiteral("Navigation"),
                                               QStringLiteral("--volume"), QString::number(PlayVolume), wav });
}

void Voice::stop()
{
    m_drop += m_pending.size();
    m_pending.clear();
    clearQueue();
    if (m_player && m_player->state() != QProcess::NotRunning)
        m_player->kill();
    update();
}

QProcessEnvironment Voice::playerEnv() const
{
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    // The system-wide PipeWire's socket, as the mixer uses
    env.insert(QStringLiteral("PIPEWIRE_RUNTIME_DIR"), QStringLiteral("/run/pipewire"));
    return env;
}

void Voice::chime()
{
    if (!m_available)
        return;
    const QString wav = m_outDir + QStringLiteral("/chime.wav");
    if (!QFileInfo::exists(wav)) {
        QDir().mkpath(m_outDir);
        QFile f(wav);
        if (!f.open(QIODevice::WriteOnly) || f.write(chimeWav()) < 0) {
            qCWarning(lcVoice) << "cannot write" << wav;
            return;
        }
    }
    auto *p = new QProcess(this);
    p->setProcessEnvironment(playerEnv());
    connect(p, &QProcess::finished, p, &QObject::deleteLater);
    p->start(QStringLiteral("pw-play"), { QStringLiteral("--media-role"), QStringLiteral("Navigation"), wav });
}
