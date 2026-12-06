#pragma once

#include <QList>
#include <QNetworkRequest>
#include <QObject>
#include <QPair>
#include <QPointer>
#include <QQmlEngine>
#include <QTimer>
#include <QVariantMap>

class QNetworkAccessManager;
class QNetworkReply;

// The language model on the board's NPU (godwit-llm.service, 127.0.0.1:11434:
// /api/chat): Llama 3.2 1B on the Q6A's Hexagon, Qwen3 1.7B on the Rockchip
// boards. Nothing leaves the head unit.
//
// interpret() understands spoken commands the HMI's own patterns miss, with
// example turns and the answer begun as JSON.
//
// It answers with understood(command), command being one of
//   {action: "directions", place}
//   {action: "call", contact}
//   {action: "text", contact, message}
//   {action: "radio", band, frequency} or {action: "radio", preset} or {action: "radio", station}
//   {action: "none"}
// as the model wrote it; the HMI checks it before acting. Or failed(reason):
// "unavailable", "timeout" or "error".
//
// converse() answers anything that is not a command, streamed: sentence(text)
// for each sentence as the model finishes it, cleaned up to be spoken, then
// conversed(answer) with the whole answer, or failed(reason). The last few
// exchanges are sent along with a new question for a while, so a follow-up
// ("and how old is it?") makes sense.
//
// Used on the head unit (eglfs) only, or with GODWIT_LLM=1. GODWIT_LLM_URL
// overrides the server.
class Llm : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // The server has answered; it loads the model onto the NPU after boot
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit Llm(QObject *parent = nullptr);

    bool available() const { return m_available; }
    bool busy() const { return !m_reply.isNull(); }

    // A new request replaces one still running
    Q_INVOKABLE void interpret(const QString &text);
    // context: what the model cannot know, such as the date and time
    Q_INVOKABLE void converse(const QString &text, const QString &context);
    Q_INVOKABLE void cancel();

signals:
    void availableChanged();
    void busyChanged();
    void understood(const QVariantMap &command);
    void sentence(const QString &text);
    void conversed(const QString &answer);
    void failed(const QString &reason);

private:
    void probe();
    void warmCommands();
    bool abortReply();
    QNetworkRequest request(const QString &path) const;
    void finished(QNetworkReply *reply);
    void streamed(QNetworkReply *reply);
    void conversationDone(QNetworkReply *reply);
    void takeSentences(bool all);
    bool failedReply(QNetworkReply *reply);
    void setAvailable(bool available);

    bool m_wanted = false;
    bool m_available = false;
    QString m_base;
    QNetworkAccessManager *m_net = nullptr;
    QPointer<QNetworkReply> m_reply;
    // m_reply is a conversation
    bool m_conversing = false;
    // The command examples being read ahead of the next command
    QPointer<QNetworkReply> m_warm;
    // Asks the server whether it is up until it is
    QTimer m_probe;

    // The conversation under way: the question, what the model has written,
    // the stream's unfinished line, and how much is already sent as sentences
    QString m_question;
    QString m_answer;
    QByteArray m_line;
    int m_spoken = 0;
    bool m_streamError = false;
    // Earlier exchanges, {role, content}, oldest first, and when the last ended
    QList<QPair<QString, QString>> m_history;
    qint64 m_lastExchange = 0;
};
