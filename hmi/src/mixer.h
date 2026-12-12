#pragma once

#include <QHash>
#include <QObject>
#include <QQmlEngine>
#include <QTimer>

class QProcess;

// Volume and mute per audio role, through the system PipeWire. AGL's
// WirePlumber policy routes each kind of sound through a role sink
// (input.loopback.sink.role.<role>): "multimedia" for music and radio,
// "navigation" for guidance, "communication" for calls. Setting a role's
// volume leaves the others alone.
//
// Uses wpctl, which ships with WirePlumber. Each sink has its own wpctl
// running, so a change to one role never waits behind another's, and changes
// are coalesced: a knob spun quickly runs wpctl a few times, not once per
// detent, and every sink follows along while it turns.
//
// Used on the head unit (eglfs) only, or with GODWIT_MIXER=1.
class Mixer : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool available READ available CONSTANT)

public:
    explicit Mixer(QObject *parent = nullptr);

    bool available() const { return m_available; }

    // percent 0..100
    Q_INVOKABLE void setVolume(const QString &role, int percent);
    Q_INVOKABLE void setMuted(const QString &role, bool muted);

signals:
    // The role sinks appeared or were recreated, at full volume: at boot, or
    // when WirePlumber restarts, as a deploy does. Every volume and mute has
    // to be set again.
    void sinksReset();

private:
    // One role sink's commands waiting to run, oldest first, and its wpctl
    struct Sink { QList<QStringList> waiting; QProcess *proc = nullptr; };

    void send(const QString &role, const QString &cmd, const QString &value);
    void next(const QString &id);
    void resolve();
    void watch();
    QString idFor(const QString &role) const;

    bool m_available = false;
    QHash<QString, Sink> m_sinks;    // PipeWire node id -> its commands
    QHash<QString, QString> m_ids;   // role -> PipeWire node id
    QHash<QString, QString> m_seen;  // the role sinks the watch saw last
    QProcess *m_watchProc = nullptr;
    QTimer m_watchTimer;
};
