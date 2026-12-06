#include "llm.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>

Q_LOGGING_CATEGORY(lcLlm, "godwit.llm")

namespace {

// A 1B model follows example turns far better than rules: the examples are
// earlier turns whose answers are bare JSON, and the answer is begun for it,
// so it writes one object and the server stops it at the closing brace.
// Spelling out each action's shape steers it away from "text" for anything
// it does not recognise. Measured on the NPU: 1 to 3 seconds per request.
// "soundon" rather than "unmute": offered both "mute" and "unmute", it wrote
// "unmute" for "Mute music" and for "Shut the music up".
const char *const SystemPrompt =
    "You turn a driver's spoken request into one JSON command for a car head unit.\n"
    "Going somewhere, finding a place or navigating: {\"action\":\"directions\",\"place\":\"...\"}\n"
    "Phoning someone: {\"action\":\"call\",\"contact\":\"...\"}\n"
    "Texting or messaging someone: {\"action\":\"text\",\"contact\":\"...\",\"message\":\"...\"}\n"
    "Radio by frequency, preset or station: {\"action\":\"radio\",\"band\":\"FM\",\"frequency\":94.7}, "
    "{\"action\":\"radio\",\"preset\":3}, {\"action\":\"radio\",\"station\":\"...\"}\n"
    "Stopping the route or navigation: {\"action\":\"endroute\"}\n"
    "Silencing the sound: {\"action\":\"mute\"}\n"
    "Bringing the sound back: {\"action\":\"soundon\"}\n"
    "Anything else, including questions: {\"action\":\"none\"}\n"
    "Use text only when the driver asks to send a message.";

// {request, answer}; "none" examples spread through, against a lean to the
// last one shown
const char *const Examples[][2] = {
    { "I need to get to the Safeway in Moab", R"({"action":"directions","place":"Safeway Moab"})" },
    { "Ring my brother Tom", R"({"action":"call","contact":"Tom"})" },
    { "What's the weather like", R"({"action":"none"})" },
    { "Tell Sarah I'm running late", R"({"action":"text","contact":"Sarah","message":"I'm running late"})" },
    { "Put on one oh six point seven", R"({"action":"radio","band":"FM","frequency":106.7})" },
    { "Take me home", R"({"action":"directions","place":"home"})" },
    { "Tell me a joke", R"({"action":"none"})" },
    { "Kill the sound for a minute", R"({"action":"mute"})" },
    { "Shoot a message over to Priya", R"({"action":"text","contact":"Priya","message":""})" },
    { "Go to my third radio preset", R"({"action":"radio","preset":3})" },
    { "Is it going to rain later", R"({"action":"none"})" },
    { "I want the sound back", R"({"action":"soundon"})" },
    { "Listen to KTRL", R"({"action":"radio","station":"KTRL"})" },
    { "Find a gas station near Green River", R"({"action":"directions","place":"gas station Green River"})" },
    { "How tall is Mount Whitney", R"({"action":"none"})" },
    { "Shut the music up", R"({"action":"mute"})" },
    { "We don't need the directions anymore", R"({"action":"endroute"})" },
};

const char *const Prefill = R"({"action":")";

// Anything that is not a command. Everything it writes is spoken, so it is
// told to write as it would talk; cleanSpoken() catches the markdown a small
// model writes anyway.
const char *const ConversePrompt =
    "You are Peregrine, the voice assistant in a camper van's head unit. "
    "Everything you write is read aloud to the driver, so answer in plain spoken sentences: "
    "no lists, headings, markdown, emoji or links. "
    "Keep answers to two or three sentences unless the driver asks for a story or for more detail. "
    "You run offline with no internet connection, so you cannot know current news, weather, "
    "traffic, prices or opening hours; say so briefly if asked. "
    "If you are not sure of a fact, say so.";

// A short story is 300-400 tokens; about 35 s to write on the RK3588's NPU,
// spoken as it comes
constexpr int ConverseMaxTokens = 400;
// Earlier exchanges sent with a new question, so a follow-up makes sense,
// while the last one ended this recently
constexpr int HistoryExchanges = 3;
constexpr qint64 HistoryKeepMs = 3 * 60 * 1000;
// What one earlier answer may add to the next prompt (the context is 2048
// tokens on the Rockchip boards, 1024 on the Q6A)
constexpr int HistoryAnswerChars = 600;
// Sentences shorter than this wait for the next, so Piper is not handed
// "Yes." and "1." one at a time
constexpr int MinSentenceChars = 24;

QJsonObject turn(const QString &role, const QString &content)
{
    return QJsonObject { { QStringLiteral("role"), role }, { QStringLiteral("content"), content } };
}

// What the model wrote, as it can be read aloud: no markdown emphasis,
// headings, list markers or line breaks
QString cleanSpoken(QString text)
{
    static const QRegularExpression marks(QStringLiteral("\\*\\*|__|`|^#+\\s*"),
                                          QRegularExpression::MultilineOption);
    static const QRegularExpression bullet(QStringLiteral("^\\s*(?:[-*•]|\\d+[.)])\\s+"),
                                           QRegularExpression::MultilineOption);
    static const QRegularExpression stray(QStringLiteral("(?:^|\\s)\\*(?=\\S)|(?<=\\S)\\*(?:\\s|$)"));
    text.remove(marks);
    text.remove(bullet);
    text.replace(stray, QStringLiteral(" "));
    return text.simplified();
}

// The first complete {...} in what the model wrote. Small models sometimes
// add words before or after it.
QJsonObject firstObject(const QString &text)
{
    const int start = text.indexOf(QLatin1Char('{'));
    if (start < 0)
        return {};
    int depth = 0;
    bool quoted = false, escaped = false;
    for (int i = start; i < text.size(); ++i) {
        const QChar c = text.at(i);
        if (escaped) {
            escaped = false;
        } else if (c == QLatin1Char('\\')) {
            escaped = quoted;
        } else if (c == QLatin1Char('"')) {
            quoted = !quoted;
        } else if (!quoted && c == QLatin1Char('{')) {
            ++depth;
        } else if (!quoted && c == QLatin1Char('}') && --depth == 0) {
            return QJsonDocument::fromJson(text.mid(start, i - start + 1).toUtf8()).object();
        }
    }
    return {};
}

// The command request: the examples, then the driver's words. Everything
// before the words is the same every time, and the model keeps its work on
// the last prompt it read, so only the words cost anything, until a
// conversation's prompt replaces it (warmCommands())
QJsonObject commandBody(const QString &text)
{
    const QString user = QStringLiteral("user"), assistant = QStringLiteral("assistant");
    QJsonArray messages { turn(QStringLiteral("system"), QString::fromUtf8(SystemPrompt)) };
    for (const auto &ex : Examples)
        messages << turn(user, QString::fromUtf8(ex[0])) << turn(assistant, QString::fromUtf8(ex[1]));
    messages << turn(user, text);
    return QJsonObject {
        { QStringLiteral("messages"), messages },
        { QStringLiteral("prefill"), QLatin1String(Prefill) },
        { QStringLiteral("stop"), QJsonArray { QStringLiteral("}") } },
    };
}

} // namespace

Llm::Llm(QObject *parent)
    : QObject(parent)
    , m_base(qEnvironmentVariable("GODWIT_LLM_URL", QStringLiteral("http://127.0.0.1:11434")))
    , m_net(new QNetworkAccessManager(this))
{
    m_wanted = qEnvironmentVariableIntValue("GODWIT_LLM") == 1
        || QGuiApplication::platformName() == QLatin1String("eglfs");
    m_probe.setInterval(10000);
    connect(&m_probe, &QTimer::timeout, this, &Llm::probe);
    if (m_wanted) {
        m_probe.start();
        probe();
    }
}

void Llm::probe()
{
    QNetworkRequest req(QUrl(m_base + QStringLiteral("/")));
    req.setTransferTimeout(3000);
    QNetworkReply *reply = m_net->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        setAvailable(reply->error() == QNetworkReply::NoError);
    });
}

void Llm::setAvailable(bool available)
{
    if (available == m_available)
        return;
    m_available = available;
    qCInfo(lcLlm) << (available ? "language model ready" : "language model not answering");
    if (available)
        m_probe.stop();
    else if (m_wanted)
        m_probe.start();
    emit availableChanged();
    if (available)
        warmCommands();
}

// Has the model read the command examples, so the next command costs only
// its words: 7-8 s saved on the RK3576, which reads a long prompt slowly.
// Sent when the model comes up and after each conversation, while the answer
// is still being spoken. A command that comes meanwhile waits for it, which
// is no longer than reading the examples itself would take.
void Llm::warmCommands()
{
    if (!m_available || m_warm)
        return;
    QJsonObject body = commandBody(QStringLiteral("Hello"));
    body.insert(QStringLiteral("max_tokens"), 1);
    m_warm = m_net->post(request(QStringLiteral("/api/chat")), QJsonDocument(body).toJson(QJsonDocument::Compact));
    QNetworkReply *reply = m_warm;
    QElapsedTimer took;
    took.start();
    connect(reply, &QNetworkReply::finished, this, [this, reply, took] {
        reply->deleteLater();
        if (reply == m_warm)
            m_warm = nullptr;
        if (reply->error() == QNetworkReply::NoError)
            qCInfo(lcLlm) << "command examples read in" << took.elapsed() << "ms";
        else
            qCWarning(lcLlm) << "reading the command examples failed:" << reply->errorString();
    });
}

void Llm::interpret(const QString &text)
{
    abortReply();
    if (!m_available) {
        emit failed(QStringLiteral("unavailable"));
        return;
    }
    const QJsonObject body = commandBody(text);
    // The words only in verbose logging
    qCInfo(lcLlm) << "interpret" << text.size() << "characters";
    qCDebug(lcLlm) << "words" << text;
    m_reply = m_net->post(request(QStringLiteral("/api/chat")), QJsonDocument(body).toJson(QJsonDocument::Compact));
    QNetworkReply *reply = m_reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply] { finished(reply); });
    emit busyChanged();
}

void Llm::converse(const QString &text, const QString &context)
{
    abortReply();
    if (!m_available) {
        emit failed(QStringLiteral("unavailable"));
        return;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - m_lastExchange > HistoryKeepMs)
        m_history.clear();
    QString system = QString::fromUtf8(ConversePrompt);
    if (!context.isEmpty())
        system += QLatin1Char(' ') + context;
    QJsonArray messages { turn(QStringLiteral("system"), system) };
    for (const auto &t : std::as_const(m_history))
        messages << turn(t.first, t.second);
    messages << turn(QStringLiteral("user"), text);
    const QJsonObject body {
        { QStringLiteral("messages"), messages },
        { QStringLiteral("stream"), true },
        { QStringLiteral("max_tokens"), ConverseMaxTokens },
    };
    m_question = text;
    m_answer.clear();
    m_line.clear();
    m_spoken = 0;
    m_streamError = false;
    qCInfo(lcLlm) << "converse" << text.size() << "characters," << m_history.size() / 2 << "earlier exchanges";
    qCDebug(lcLlm) << "words" << text;
    m_reply = m_net->post(request(QStringLiteral("/api/chat")), QJsonDocument(body).toJson(QJsonDocument::Compact));
    QNetworkReply *reply = m_reply;
    connect(reply, &QNetworkReply::readyRead, this, [this, reply] {
        if (reply == m_reply)
            streamed(reply);
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply] { conversationDone(reply); });
    m_conversing = true;
    emit busyChanged();
}

QNetworkRequest Llm::request(const QString &path) const
{
    QNetworkRequest req(QUrl(m_base + path));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    // With nothing received for this long; a streamed answer keeps it alive
    req.setTransferTimeout(20000);
    return req;
}

// The stream's complete lines: one {"response", "done"} object each
void Llm::streamed(QNetworkReply *reply)
{
    m_line += reply->readAll();
    int nl;
    while ((nl = m_line.indexOf('\n')) >= 0) {
        const QByteArray line = m_line.left(nl).trimmed();
        m_line.remove(0, nl + 1);
        if (line.isEmpty())
            continue;
        const QJsonObject o = QJsonDocument::fromJson(line).object();
        if (o.contains(QLatin1String("error"))) {
            qCWarning(lcLlm) << "the model failed:" << o.value(QLatin1String("error")).toString();
            m_streamError = true;
        }
        m_answer += o.value(QLatin1String("response")).toString();
    }
    takeSentences(false);
}

// Hands on each sentence the model has finished; all: the rest too
void Llm::takeSentences(bool all)
{
    static const QRegularExpression end(QStringLiteral("[.!?…][\"'”)\\]]*(?=\\s)|\\n"));
    auto it = end.globalMatch(m_answer, m_spoken);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const int stop = m.capturedEnd();
        const bool lineEnd = m.captured() == QLatin1String("\n");
        const QString said = cleanSpoken(m_answer.mid(m_spoken, stop - m_spoken));
        if (said.isEmpty()) {
            // A blank line or only markup: past it at a line end, else
            // ("1.") it joins the next
            if (lineEnd)
                m_spoken = stop;
            continue;
        }
        // Too short to say alone: it waits for the next, unless the line ends
        if (said.size() < MinSentenceChars && !lineEnd)
            continue;
        m_spoken = stop;
        emit sentence(said);
    }
    if (all) {
        const QString said = cleanSpoken(m_answer.mid(m_spoken));
        m_spoken = m_answer.size();
        if (!said.isEmpty())
            emit sentence(said);
    }
}

void Llm::conversationDone(QNetworkReply *reply)
{
    reply->deleteLater();
    if (reply != m_reply)
        return;
    // What came with the end, and a last line without a newline (a server
    // that answers in one piece)
    streamed(reply);
    m_line.append('\n');
    streamed(reply);
    m_reply = nullptr;
    m_conversing = false;
    emit busyChanged();
    // The conversation's prompt replaced the command examples' on the model
    warmCommands();

    if (m_answer.trimmed().isEmpty()) {
        if (!failedReply(reply))
            emit failed(QStringLiteral("error"));
        return;
    }
    if (reply->error() != QNetworkReply::NoError || m_streamError)
        qCWarning(lcLlm) << "answer cut short:" << reply->errorString();
    takeSentences(true);
    const QString answer = cleanSpoken(m_answer);
    qCInfo(lcLlm) << "answered" << answer.size() << "characters";
    qCDebug(lcLlm).noquote() << "answer was" << answer;
    m_history << qMakePair(QStringLiteral("user"), m_question)
              << qMakePair(QStringLiteral("assistant"), answer.left(HistoryAnswerChars));
    while (m_history.size() > HistoryExchanges * 2)
        m_history.removeFirst();
    m_lastExchange = QDateTime::currentMSecsSinceEpoch();
    emit conversed(answer);
}

// A failed request: says why and returns true
bool Llm::failedReply(QNetworkReply *reply)
{
    if (reply->error() == QNetworkReply::NoError)
        return false;
    qCWarning(lcLlm) << "request failed:" << reply->errorString();
    const bool timedOut = reply->error() == QNetworkReply::OperationCanceledError
        || reply->error() == QNetworkReply::TimeoutError;
    if (!timedOut)
        setAvailable(false);
    emit failed(timedOut ? QStringLiteral("timeout") : QStringLiteral("error"));
    return true;
}

void Llm::cancel()
{
    // A conversation stopped part way has still replaced the command
    // examples' prompt on the model
    if (abortReply())
        warmCommands();
}

// Drops the request under way; true if it was a conversation
bool Llm::abortReply()
{
    if (!m_reply)
        return false;
    const bool conversation = m_conversing;
    m_conversing = false;
    QNetworkReply *reply = m_reply;
    m_reply = nullptr;
    reply->abort();
    emit busyChanged();
    return conversation;
}

void Llm::finished(QNetworkReply *reply)
{
    reply->deleteLater();
    if (reply != m_reply)
        return;
    m_reply = nullptr;
    emit busyChanged();

    if (failedReply(reply))
        return;
    const QString answer = QJsonDocument::fromJson(reply->readAll()).object()
                               .value(QLatin1String("response")).toString();
    const QJsonObject command = firstObject(answer);
    qCInfo(lcLlm) << "answer" << answer.size() << "characters";
    qCDebug(lcLlm).noquote() << "answer was" << answer.simplified();
    if (command.isEmpty() || !command.contains(QLatin1String("action"))) {
        emit understood(QVariantMap { { QStringLiteral("action"), QStringLiteral("none") } });
        return;
    }
    emit understood(command.toVariantMap());
}
