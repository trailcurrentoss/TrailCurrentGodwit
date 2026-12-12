#include "mixer.h"

#include <QGuiApplication>
#include <QLoggingCategory>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

#include <algorithm>

Q_LOGGING_CATEGORY(lcMix, "godwit.mixer")

namespace {

QProcessEnvironment wpctlEnv()
{
    // The system-wide PipeWire's socket, not a per-user one
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("PIPEWIRE_RUNTIME_DIR"), QStringLiteral("/run/pipewire"));
    return env;
}

// Node ids of the role sinks, from "wpctl status -n"
QHash<QString, QString> roleSinks(const QByteArray &status)
{
    static const QRegularExpression re(QStringLiteral("(\\d+)\\.\\s+input\\.loopback\\.sink\\.role\\.(\\S+)"));
    QHash<QString, QString> ids;
    auto it = re.globalMatch(QString::fromUtf8(status));
    while (it.hasNext()) {
        const auto m = it.next();
        ids.insert(m.captured(2), m.captured(1));
    }
    return ids;
}

} // namespace

Mixer::Mixer(QObject *parent)
    : QObject(parent)
{
    const bool wanted = qEnvironmentVariableIntValue("GODWIT_MIXER") == 1
        || QGuiApplication::platformName() == QLatin1String("eglfs");
    m_available = wanted && !QStandardPaths::findExecutable(QStringLiteral("wpctl")).isEmpty();
    if (m_available) {
        m_watchTimer.setInterval(3000);
        connect(&m_watchTimer, &QTimer::timeout, this, &Mixer::watch);
        m_watchTimer.start();
    }
}

void Mixer::setVolume(const QString &role, int percent)
{
    if (!m_available)
        return;
    send(role, QStringLiteral("set-volume"), QString::number(qBound(0, percent, 100) / 100.0, 'f', 2));
}

void Mixer::setMuted(const QString &role, bool muted)
{
    if (!m_available)
        return;
    send(role, QStringLiteral("set-mute"), QString::number(muted ? 1 : 0));
}

// A change is heard at once: with no wpctl running for that sink it goes out
// now. While one runs, a newer value replaces the one waiting in its place,
// so when it finishes the latest goes out, never the ones turned past.
// Nothing waits for the knob or a held button to stop, a slow wpctl never
// builds a backlog the sound trails behind, and since each sink has its own
// wpctl, guidance and calls following the media volume never hold it up.
void Mixer::send(const QString &role, const QString &cmd, const QString &value)
{
    if (idFor(role).isEmpty())
        resolve();
    const QString id = idFor(role);
    if (id.isEmpty()) {
        qCWarning(lcMix) << "no PipeWire sink for role" << role;
        return;
    }
    Sink &sink = m_sinks[id];
    const QStringList args { cmd, id, value };
    auto it = std::find_if(sink.waiting.begin(), sink.waiting.end(),
                           [&cmd](const QStringList &w) { return w.first() == cmd; });
    if (it != sink.waiting.end())
        *it = args;
    else
        sink.waiting << args;
    if (!sink.proc)
        next(id);
}

void Mixer::next(const QString &id)
{
    Sink &sink = m_sinks[id];
    if (sink.waiting.isEmpty())
        return;
    const QStringList args = sink.waiting.takeFirst();
    sink.proc = new QProcess(this);
    sink.proc->setProcessEnvironment(wpctlEnv());
    connect(sink.proc, &QProcess::finished, this, [this, id, args](int code) {
        Sink &sink = m_sinks[id];
        if (code != 0) {
            // PipeWire restarted, or the node went away: look the ids up
            // again. What waited for this node is dropped, as the id may
            // come back as some other node; sinksReset sets it all again.
            qCWarning(lcMix) << "wpctl" << args << "failed:" << sink.proc->readAllStandardError().trimmed();
            m_ids.clear();
            sink.waiting.clear();
        }
        sink.proc->deleteLater();
        sink.proc = nullptr;
        next(id);
    });
    sink.proc->start(QStringLiteral("wpctl"), args);
}

void Mixer::resolve()
{
    QProcess p;
    p.setProcessEnvironment(wpctlEnv());
    p.start(QStringLiteral("wpctl"), { QStringLiteral("status"), QStringLiteral("-n") });
    if (!p.waitForFinished(3000)) {
        qCWarning(lcMix) << "wpctl status did not finish";
        return;
    }
    m_ids = roleSinks(p.readAllStandardOutput());
    qCInfo(lcMix) << "role sinks" << m_ids;
}

// New role sink ids mean they appeared or were recreated, at full volume
void Mixer::watch()
{
    if (m_watchProc)
        return;
    m_watchProc = new QProcess(this);
    m_watchProc->setProcessEnvironment(wpctlEnv());
    connect(m_watchProc, &QProcess::finished, this, [this](int code) {
        const QHash<QString, QString> ids = code == 0 ? roleSinks(m_watchProc->readAllStandardOutput())
                                                      : QHash<QString, QString>();
        m_watchProc->deleteLater();
        m_watchProc = nullptr;
        if (ids.isEmpty() || ids == m_seen)
            return;
        // The first sighting counts too: at boot the HMI starts before
        // WirePlumber, and volumes set before the sinks exist are dropped
        m_seen = ids;
        m_ids = ids;
        qCInfo(lcMix) << "role sinks appeared" << m_ids;
        emit sinksReset();
    });
    m_watchProc->start(QStringLiteral("wpctl"), { QStringLiteral("status"), QStringLiteral("-n") });
}

QString Mixer::idFor(const QString &role) const
{
    return m_ids.value(role);
}
