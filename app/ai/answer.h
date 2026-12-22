// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/ai/provider.h"

#include <QByteArray>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QString>
#include <QStringList>

#include <functional>

class QNetworkReply;
class QNetworkRequest;

namespace daylayer::app {

// Talks to the AIs: Ollama and OpenAI-compatible servers over HTTP, Claude through its command
// line (AI-040 to AI-043). Redirects are not followed, so that a key and a text go only to the
// address that the user set, and texts and keys are never logged or put on a command line.
class AiNetwork : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;
    ~AiNetwork() override;
    Q_DISABLE_COPY_MOVE(AiNetwork)
    using Ready = std::function<void(const QNetworkRequest&, const QString& problem)>;

    // A request with the provider's key in it; the key may have to be asked for.
    static void prepare(const core::AiProvider& provider, const QString& path, QObject* context,
                        const Ready& done);
    QNetworkReply* get(const QNetworkRequest& request);
    QNetworkReply* post(const QNetworkRequest& request, const QByteArray& body);
    // For Ollama's api/delete, which takes a body.
    QNetworkReply* remove(const QNetworkRequest& request, const QByteArray& body);
    // The models that the provider offers, and what it says about them. Nothing calls back once
    // `context` is gone.
    struct Models {
        QStringList names;
        QHash<QString, core::AiModelInfo> infos;
        bool refused = false; // Nothing listens there.
    };
    void listModels(const core::AiProvider& provider, QObject* context,
                    const std::function<void(const Models&, const QString& problem)>& done);
    // Whether `provider` is Ollama at its usual address and installed: startOllama() helps when
    // nothing listens there.
    [[nodiscard]] static bool canStart(const core::AiProvider& provider);
    // Runs `ollama serve`, for this computer only, until Daylayer ends (AI-093). `done` runs once
    // it answers, or with a problem.
    void startOllama(QObject* context, const std::function<void(const QString& problem)>& done);

    // What went wrong, in words, with what the server said (`body`); empty when nothing did.
    [[nodiscard]] static QString problemOf(const core::AiProvider& provider,
                                           const QNetworkReply& reply, const QByteArray& body);
    // Claude Code's program; empty when it is not installed.
    [[nodiscard]] static QString claude();
    // That the version there is cannot be used, and what to do.
    [[nodiscard]] static QString oldClaudeText();

private:
    void useProxyFor(const QUrl& url);

    void waitForOllama(QObject* context, int left,
                       const std::function<void(const QString& problem)>& done);

    QNetworkAccessManager m_manager;
    QProcess* m_ollama = nullptr; // The server that Daylayer started.
};

// One answer, as it arrives. It starts by itself; finished() always comes, unless it is deleted
// first, which stops it. With useTools(), the model may want tools on the way: toolsWanted() tells
// which, and goOn() gives it their answers.
class AiAnswer : public QObject {
    Q_OBJECT

public:
    // An empty `model` is the server's first one, on this computer only.
    AiAnswer(AiNetwork& network, core::AiProvider provider, QString model,
             QList<core::AiMessage> messages, QObject* parent, core::AiOptions options = {});
    ~AiAnswer() override;
    Q_DISABLE_COPY_MOVE(AiAnswer)

    // Right after it is made: it starts only with useTools(). Claude's command line has none
    // (ADR 0017).
    void waitForTools() { m_held = true; }
    void useTools(const QJsonArray& tools);
    // One "tool" message for each call; without `more`, the model has to answer now.
    void goOn(const QList<core::AiMessage>& results, bool more);
    void stop();
    [[nodiscard]] const QString& text() const { return m_text; }
    [[nodiscard]] const QString& model() const { return m_model; }

signals:
    void grew();
    void toolsWanted(const QList<daylayer::core::AiToolCall>& calls);
    // `problem` is empty when the answer is whole.
    void finished(const QString& problem);

private:
    void start();
    void chooseModel();
    void ask();
    // Starts Ollama, which does not listen, and then does `again`. False when it cannot.
    bool wake(const std::function<void()>& again);
    void askClaude();
    void read(const QByteArray& bytes);
    void finish(QString problem);

    AiNetwork& m_network;
    core::AiProvider m_provider;
    QString m_model;
    QList<core::AiMessage> m_messages;
    core::AiOptions m_options;
    core::AiStream m_stream;
    QPointer<QNetworkReply> m_reply;
    QProcess* m_process = nullptr;
    QByteArray m_errors; // What came instead of an answer.
    QString m_text;
    bool m_woke = false;
    qsizetype m_said = 0; // Where in m_text the model began after the last tools.
    QJsonArray m_tools;
    bool m_more = true; // Whether it may still use them.
    bool m_held = false;
    bool m_started = false;
    bool m_finished = false;
};

} // namespace daylayer::app
