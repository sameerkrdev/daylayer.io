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
    using Ready = std::function<void(const QNetworkRequest&, const QString& problem)>;

    // A request with the provider's key in it; the key may have to be asked for.
    static void prepare(const core::AiProvider& provider, const QString& path, QObject* context,
                        const Ready& done);
    QNetworkReply* get(const QNetworkRequest& request);
    QNetworkReply* post(const QNetworkRequest& request, const QByteArray& body);
    // The models that the provider offers. Nothing calls back once `context` is gone.
    void listModels(const core::AiProvider& provider, QObject* context,
                    const std::function<void(const QStringList&, const QString& problem)>& done);

    // What went wrong, in words, with what the server said (`body`); empty when nothing did.
    [[nodiscard]] static QString problemOf(const core::AiProvider& provider,
                                           const QNetworkReply& reply, const QByteArray& body);
    // Claude Code's program; empty when it is not installed.
    [[nodiscard]] static QString claude();

private:
    void useProxyFor(const QUrl& url);

    QNetworkAccessManager m_manager;
};

// One answer, as it arrives. It starts by itself; finished() always comes, unless it is deleted
// first, which stops it.
class AiAnswer : public QObject {
    Q_OBJECT

public:
    // An empty `model` is the server's first one, on this computer only.
    AiAnswer(AiNetwork& network, core::AiProvider provider, QString model,
             QList<core::AiMessage> messages, QObject* parent);
    ~AiAnswer() override;
    Q_DISABLE_COPY_MOVE(AiAnswer)

    void stop();
    [[nodiscard]] const QString& text() const { return m_text; }
    [[nodiscard]] const QString& model() const { return m_model; }

signals:
    void grew();
    // `problem` is empty when the answer is whole.
    void finished(const QString& problem);

private:
    void start();
    void chooseModel();
    void ask();
    void askClaude();
    void read(const QByteArray& bytes);
    void finish(QString problem);

    AiNetwork& m_network;
    core::AiProvider m_provider;
    QString m_model;
    QList<core::AiMessage> m_messages;
    core::AiStream m_stream;
    QPointer<QNetworkReply> m_reply;
    QProcess* m_process = nullptr;
    QByteArray m_errors; // What came instead of an answer.
    QString m_text;
    bool m_finished = false;
};

} // namespace daylayer::app
