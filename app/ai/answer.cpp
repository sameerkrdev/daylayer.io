// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/answer.h"

#include "ai/secrets.h"

#include <QDir>
#include <QFile>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTimer>

#include <chrono>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

// Without a word from the server: a large model may take minutes to load.
constexpr std::chrono::minutes kPatience{5};
constexpr qsizetype kMaxErrors = 65'536;
constexpr qsizetype kMaxAnswer = 2'000'000; // Characters; a model that never stops is stopped.
constexpr qsizetype kMaxShown = 300;
constexpr qint64 kMaxNpmrc = 100'000;

// Where Ollama listens unless it is told otherwise.
const QString kOllamaServer = u"127.0.0.1:11434"_s;
constexpr int kOllamaTries = 40; // Every half a second.

int statusOf(const QNetworkReply& reply) {
    return reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
}

} // namespace

void AiNetwork::prepare(const core::AiProvider& provider, const QString& path, QObject* context,
                        const Ready& done) {
    const QUrl url = core::aiUrl(provider, path);
    QNetworkRequest request(url);
    if (!core::isAllowedAddress(provider.address)) {
        done(request, tr("The address must start with https://, or be on this computer."));
        return;
    }
    request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/json"_s);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(kPatience);
    const auto withKey = [request, url, done](const QString& key) {
        QNetworkRequest ready = request;
        const QByteArray value = key.trimmed().toUtf8();
        if (value.contains('\n') || value.contains('\r')) {
            done(ready, tr("The key has more than one line."));
            return;
        }
        if (!value.isEmpty() && url.host() == u"api.anthropic.com") {
            ready.setRawHeader("x-api-key", value);
            ready.setRawHeader("anthropic-version", "2023-06-01");
        } else if (!value.isEmpty()) {
            ready.setRawHeader("Authorization", "Bearer " + value);
        }
        done(ready, {});
    };
    if (provider.api == core::AiApi::Ollama) {
        withKey({});
        return;
    }
    if (!provider.keyVariable.isEmpty()) {
        const QString key = core::isVariableName(provider.keyVariable)
                                ? qEnvironmentVariable(provider.keyVariable.toLatin1().constData())
                                : QString();
        if (key.isEmpty()) {
            done(request, tr("The environment variable %1 is not set for Daylayer.")
                              .arg(provider.keyVariable));
        } else {
            withKey(key);
        }
        return;
    }
    const bool local = core::isLoopback(url);
    secrets::read(core::serverOf(provider.address), context,
                  [request, local, withKey, done](const QString& key, const QString& problem) {
                      if (problem.isEmpty() || local) { // Local servers seldom have a key.
                          withKey(key);
                      } else {
                          done(request, problem);
                      }
                  });
}

void AiNetwork::useProxyFor(const QUrl& url) {
    // What stays on this computer must not go through a proxy.
    m_manager.setProxy(core::isLoopback(url) ? QNetworkProxy(QNetworkProxy::NoProxy)
                                             : QNetworkProxy(QNetworkProxy::DefaultProxy));
}

QNetworkReply* AiNetwork::get(const QNetworkRequest& request) {
    useProxyFor(request.url());
    return m_manager.get(request);
}

QNetworkReply* AiNetwork::post(const QNetworkRequest& request, const QByteArray& body) {
    useProxyFor(request.url());
    return m_manager.post(request, body);
}

QNetworkReply* AiNetwork::remove(const QNetworkRequest& request, const QByteArray& body) {
    useProxyFor(request.url());
    return m_manager.sendCustomRequest(request, "DELETE", body);
}

AiNetwork::~AiNetwork() {
    if (m_ollama != nullptr) {
        m_ollama->disconnect(this);
        m_ollama->terminate();
        if (!m_ollama->waitForFinished(2000)) {
            m_ollama->kill();
            m_ollama->waitForFinished(1000);
        }
    }
}

bool AiNetwork::canStart(const core::AiProvider& provider) {
    return provider.api == core::AiApi::Ollama &&
           QUrl(provider.address).authority() == kOllamaServer &&
           !QStandardPaths::findExecutable(u"ollama"_s).isEmpty();
}

void AiNetwork::startOllama(QObject* context, const std::function<void(const QString&)>& done) {
    if (m_ollama == nullptr) {
        m_ollama = new QProcess(this);
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        environment.insert(u"OLLAMA_HOST"_s, kOllamaServer); // Nobody else's computer reaches it.
        m_ollama->setProcessEnvironment(environment);
        m_ollama->setStandardOutputFile(QProcess::nullDevice()); // Its log may quote questions.
        m_ollama->setStandardErrorFile(QProcess::nullDevice());
    }
    if (m_ollama->state() == QProcess::NotRunning) {
        m_ollama->start(QStandardPaths::findExecutable(u"ollama"_s), {u"serve"_s});
    }
    waitForOllama(context, kOllamaTries, done);
}

void AiNetwork::waitForOllama(QObject* context, int left,
                              const std::function<void(const QString&)>& done) {
    if (left == 0 || m_ollama->state() == QProcess::NotRunning) {
        done(tr("Ollama could not be started. Start it with: ollama serve"));
        return;
    }
    const QNetworkReply* reply =
        get(QNetworkRequest(QUrl(u"http://"_s + kOllamaServer + u"/api/version"_s)));
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    connect(reply, &QNetworkReply::finished, context, [this, context, left, done, reply] {
        if (statusOf(*reply) == 200) {
            done({});
            return;
        }
        QTimer::singleShot(std::chrono::milliseconds(500), context,
                           [this, context, left, done] { waitForOllama(context, left - 1, done); });
    });
}

void AiNetwork::listModels(const core::AiProvider& provider, QObject* context,
                           const std::function<void(const Models&, const QString&)>& done) {
    const QString path = provider.api == core::AiApi::Ollama ? u"api/tags"_s : u"models"_s;
    prepare(
        provider, path, context,
        [this, provider, context, done](const QNetworkRequest& request, const QString& problem) {
            if (!problem.isEmpty()) {
                done({}, problem);
                return;
            }
            QNetworkReply* reply = get(request);
            connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
            connect(reply, &QNetworkReply::finished, context, [provider, reply, done] {
                const QByteArray body = reply->readAll();
                done({.names = core::aiModels(provider.api, body),
                      .infos = core::aiModelInfos(body),
                      .refused = reply->error() == QNetworkReply::ConnectionRefusedError},
                     problemOf(provider, *reply, body));
            });
        });
}

QString AiNetwork::problemOf(const core::AiProvider& provider, const QNetworkReply& reply,
                             const QByteArray& body) {
    const int status = statusOf(reply);
    if (status >= 200 && status < 300 && reply.error() == QNetworkReply::NoError) {
        return {};
    }
    QString problem;
    switch (status) {
    case 0:
        if (reply.error() == QNetworkReply::ConnectionRefusedError) {
            return provider.api == core::AiApi::Ollama
                       ? tr("Ollama is not running. Start it with: ollama serve")
                       : tr("Nothing answers at %1. Is the server running?")
                             .arg(core::serverOf(provider.address));
        }
        if (reply.error() == QNetworkReply::OperationCanceledError) {
            return tr("%1 did not answer in time.").arg(provider.name);
        }
        return reply.errorString();
    case 401:
    case 403:
        problem =
            tr("%1 did not accept the key. Set it in Settings, AI answers.").arg(provider.name);
        break;
    case 404:
        problem = tr("%1 does not know this address or model.").arg(provider.name);
        break;
    case 402:
    case 429:
        problem = tr("%1 has reached a limit of your account. Try again later.").arg(provider.name);
        break;
    default:
        problem = status >= 200 && status < 300
                      ? tr("The connection to %1 was lost.").arg(provider.name)
                      : tr("%1 answered with error %2.").arg(provider.name).arg(status);
    }
    const QString said = core::aiErrorText(body);
    return said.isEmpty() ? problem : problem + u' ' + tr("It says: %1").arg(said);
}

QString AiNetwork::claude() {
    const QString name = u"claude"_s;
    QString path = QStandardPaths::findExecutable(name);
    if (!path.isEmpty()) {
        return path;
    }
    // An app that the desktop started seldom has the PATH of a terminal.
    const QString home = QDir::homePath();
    QStringList places{home + u"/.local/bin"_s, home + u"/.npm-global/bin"_s, u"/usr/local/bin"_s};
    QFile settings(home + u"/.npmrc"_s);
    const QString prefix = settings.open(QIODevice::ReadOnly)
                               ? core::npmPrefixIn(settings.read(kMaxNpmrc), home)
                               : QString();
    for (const QString& folder : {prefix, qEnvironmentVariable("NPM_CONFIG_PREFIX")}) {
        if (folder.startsWith(u'/')) {
            places.append(folder + u"/bin"_s);
        }
    }
    return QStandardPaths::findExecutable(name, places);
}

QString AiNetwork::oldClaudeText() {
    return tr("This Claude Code is too old for Daylayer, which needs version %1 or later. Update "
              "it in a terminal with: claude update")
        .arg(core::kOldestClaude);
}

AiAnswer::AiAnswer(AiNetwork& network, core::AiProvider provider, QString model,
                   QList<core::AiMessage> messages, QObject* parent, core::AiOptions options)
    : QObject(parent), m_network(network), m_provider(std::move(provider)),
      m_model(std::move(model)), m_messages(std::move(messages)), m_options(std::move(options)),
      m_stream(m_provider.api) {
    QTimer::singleShot(0, this, &AiAnswer::start); // After the caller has connected.
}

AiAnswer::~AiAnswer() {
    m_finished = true;
    if (!m_reply.isNull()) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
    }
    if (m_process != nullptr) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(1000);
    }
}

void AiAnswer::start() {
    if (m_finished || m_held || m_started) {
        return;
    }
    m_started = true;
    if (m_provider.api == core::AiApi::Claude) {
        askClaude();
    } else if (m_model.isEmpty()) {
        chooseModel();
    } else {
        ask();
    }
}

void AiAnswer::chooseModel() {
    if (!core::isLoopback(QUrl(m_provider.address))) {
        finish(tr("Choose a model of %1 first.").arg(m_provider.name));
        return;
    }
    m_network.listModels(
        m_provider, this, [this](const AiNetwork::Models& models, const QString& problem) {
            if (m_finished) {
                return;
            }
            if (models.refused && wake([this] { chooseModel(); })) {
                return;
            }
            if (!problem.isEmpty()) {
                finish(problem);
                return;
            }
            for (const QString& model : models.names) {
                // One that stays on this computer.
                if (m_provider.api != core::AiApi::Ollama || !core::isOllamaCloud(model)) {
                    m_model = model;
                    ask();
                    return;
                }
            }
            finish(
                tr("%1 has no model yet. Get one in Settings, AI answers.").arg(m_provider.name));
        });
}

void AiAnswer::ask() {
    const bool ollama = m_provider.api == core::AiApi::Ollama;
    AiNetwork::prepare(
        m_provider, ollama ? u"api/chat"_s : u"chat/completions"_s, this,
        [this](const QNetworkRequest& request, const QString& problem) {
            if (m_finished) {
                return;
            }
            if (!problem.isEmpty()) {
                finish(problem);
                return;
            }
            m_reply = m_network.post(
                request,
                core::withTools(core::aiRequest(m_provider.api, m_model, m_messages, m_options),
                                m_tools, m_more));
            const auto take = [this] {
                const QByteArray bytes = m_reply->readAll();
                if (statusOf(*m_reply) == 200) {
                    read(bytes);
                } else {
                    m_errors = (m_errors + bytes).left(kMaxErrors);
                }
            };
            connect(m_reply, &QNetworkReply::readyRead, this, take);
            connect(m_reply, &QNetworkReply::finished, this, [this, take] {
                take();
                if (!m_finished && !m_reply.isNull() &&
                    m_reply->error() == QNetworkReply::ConnectionRefusedError &&
                    wake([this] { ask(); })) {
                    return;
                }
                if (!m_finished) {
                    read("\n");
                }
                finish(m_reply.isNull() ? QString()
                                        : AiNetwork::problemOf(m_provider, *m_reply, m_errors));
            });
        });
}

bool AiAnswer::wake(const std::function<void()>& again) {
    if (m_woke || !AiNetwork::canStart(m_provider)) {
        return false;
    }
    m_woke = true;
    if (!m_reply.isNull()) {
        m_reply->deleteLater();
        m_reply.clear();
    }
    m_network.startOllama(this, [this, again](const QString& problem) {
        if (m_finished) {
            return;
        }
        if (problem.isEmpty()) {
            again();
        } else {
            finish(problem);
        }
    });
    return true;
}

void AiAnswer::askClaude() {
    const QString program = AiNetwork::claude();
    if (program.isEmpty()) {
        finish(tr("Claude Code is not installed."));
        return;
    }
    if (!m_model.isEmpty() && !core::isModelName(m_model)) {
        finish(tr("That is not a model's name."));
        return;
    }
    // No tools, no settings of the user's, nothing kept, and an empty folder to run in. What is
    // asked goes in on standard input: other users of the computer can read a command line.
    QStringList arguments{u"--print"_s,
                          u"--safe-mode"_s,
                          u"--tools"_s,
                          QString(),
                          u"--strict-mcp-config"_s,
                          u"--no-session-persistence"_s,
                          u"--output-format"_s,
                          u"stream-json"_s,
                          u"--include-partial-messages"_s,
                          u"--verbose"_s,
                          u"--system-prompt"_s,
                          u"You are a helpful assistant in a desktop app. You have no tools. "
                          "Answer in Markdown."_s};
    if (!m_model.isEmpty()) {
        arguments << u"--model"_s << m_model;
    }
    if (core::aiEfforts(m_provider.api, m_model, m_options.model).contains(m_options.effort)) {
        arguments << u"--effort"_s << m_options.effort;
    }
    if (core::hasPictures(m_messages)) {
        arguments << u"--input-format"_s << u"stream-json"_s;
    }
    const QString folder =
        QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/daylayer/ask"_s;
    QDir().mkpath(folder);
    m_process = new QProcess(this);
    m_process->setWorkingDirectory(folder);
    auto* patience = new QTimer(m_process);
    patience->setSingleShot(true);
    patience->start(kPatience);
    connect(patience, &QTimer::timeout, this,
            [this] { finish(tr("%1 did not answer in time.").arg(m_provider.name)); });
    connect(m_process, &QProcess::readyReadStandardOutput, this, [this, patience] {
        patience->start(kPatience);
        read(m_process->readAllStandardOutput());
    });
    connect(m_process, &QProcess::readyReadStandardError, this,
            [this] { m_errors = (m_errors + m_process->readAllStandardError()).left(kMaxErrors); });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            finish(tr("Claude Code could not be started."));
        }
    });
    connect(m_process, &QProcess::finished, this, [this](int code) {
        read(m_process->readAllStandardOutput() + '\n');
        const QString said = QString::fromUtf8(m_errors).simplified().left(kMaxShown);
        if (code != 0 && said.contains(u"unknown option")) {
            finish(AiNetwork::oldClaudeText());
            return;
        }
        finish(code == 0 ? QString() : tr("Claude Code did not answer. %1").arg(said));
    });
    m_process->start(program, arguments);
    m_process->write(core::aiRequest(m_provider.api, m_model, m_messages));
    m_process->closeWriteChannel();
}

void AiAnswer::read(const QByteArray& bytes) {
    const QString more = m_stream.feed(bytes);
    if (!m_stream.error().isEmpty()) {
        finish(tr("%1 says: %2").arg(m_provider.name, m_stream.error()));
        return;
    }
    if (more.isEmpty() || m_finished) {
        return;
    }
    if (m_said > 0 && m_said == m_text.size()) {
        m_text += u"\n\n"_s; // After what it said before the tools.
    }
    m_text += more;
    if (m_text.size() > kMaxAnswer) {
        finish(tr("Stopped: the answer became too long."));
        return;
    }
    emit grew();
}

void AiAnswer::useTools(const QJsonArray& tools) {
    m_tools = tools;
    m_held = false;
    QTimer::singleShot(0, this, &AiAnswer::start);
}

void AiAnswer::goOn(const QList<core::AiMessage>& results, bool more) {
    if (m_finished) {
        return;
    }
    m_messages.append({.role = u"assistant"_s,
                       .text = m_text.sliced(m_said).trimmed(),
                       .calls = m_stream.calls()});
    m_messages.append(results);
    m_more = more;
    m_said = m_text.size();
    m_stream = core::AiStream(m_provider.api);
    m_errors.clear();
    ask();
}

void AiAnswer::stop() {
    finish(tr("Stopped."));
}

// NOLINTNEXTLINE(misc-no-recursion): it ends at once the second time.
void AiAnswer::finish(QString problem) {
    if (m_finished) {
        return;
    }
    if (problem.isEmpty() && m_stream.done() && !m_stream.tooLong() && !m_tools.isEmpty() &&
        !m_stream.calls().isEmpty()) {
        if (!m_more) {
            finish(tr("Stopped: it wanted to use too many tools."));
            return;
        }
        m_reply->disconnect(this);
        m_reply->deleteLater();
        m_reply.clear();
        emit toolsWanted(m_stream.calls());
        return;
    }
    // Not once it has used some.
    if (!problem.isEmpty() && !m_tools.isEmpty() && m_messages.constLast().role != u"tool" &&
        core::refusesTools(problem)) {
        problem = tr("This model cannot use tools. Choose another one, or turn tools off for this "
                     "chat. %1")
                      .arg(problem);
    }
    m_finished = true;
    if (problem.isEmpty()) {
        if (m_stream.tooLong()) {
            problem = tr("The model stopped at its length limit.");
        } else if (!m_stream.done()) {
            problem = tr("The answer was cut off.");
        } else if (m_text.trimmed().isEmpty()) {
            problem = tr("%1 gave no answer.").arg(m_provider.name);
        }
    }
    if (!m_reply.isNull()) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
        m_reply.clear();
    }
    if (m_process != nullptr) {
        m_process->disconnect(this);
        m_process->kill();
    }
    emit finished(problem);
}

} // namespace daylayer::app
