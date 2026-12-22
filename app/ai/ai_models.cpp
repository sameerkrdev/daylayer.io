// SPDX-License-Identifier: GPL-3.0-or-later
// The models that there are (AI-092, AI-093): what is known about each, which are listed, and
// Ollama's: downloading, deleting and starting its server.
#include "ai/ai.h"
#include "ai/ai_parts.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QNetworkReply>
#include <QNetworkRequest>

#include <algorithm>

namespace daylayer::app {

using namespace Qt::StringLiterals;

core::AiProvider ollamaProvider() {
    return {.id = kOllamaId,
            .name = u"Ollama"_s,
            .api = core::AiApi::Ollama,
            .address = u"http://127.0.0.1:11434"_s,
            .keyVariable = {},
            .models = {}};
}

// "provider/model", with the model that answers when none is chosen, as AiAnswer picks it.
QString Ai::refOf(const Choice& choice) {
    QString model = choice.model;
    if (model.isEmpty() && choice.provider.api != core::AiApi::Claude) {
        for (const QString& name : choice.provider.models) {
            if (choice.provider.api != core::AiApi::Ollama || !core::isOllamaCloud(name)) {
                model = name;
                break;
            }
        }
    }
    return choice.provider.id + u'/' + model;
}

core::AiModelInfo Ai::infoOf(const Choice& choice) const {
    const QString ref = refOf(choice);
    core::AiModelInfo info = choice.provider.infos.value(ref.section(u'/', 1));
    if (choice.provider.api == core::AiApi::Claude) {
        info.sees = true;
    }
    if (const auto said = m_library.sees().constFind(ref); said != m_library.sees().constEnd()) {
        info.sees = *said;
    }
    return info;
}

QVariantList Ai::modelList() const {
    QVariantList result;
    const QLocale locale;
    for (const core::AiProvider& provider : allProviders()) {
        if (provider.api == core::AiApi::Claude && AiNetwork::claude().isEmpty()) {
            continue;
        }
        for (const QString& model : provider.models) {
            const Choice choice{.provider = provider, .model = model};
            const QString ref = refOf(choice);
            const core::AiModelInfo info = infoOf(choice);
            const bool said =
                provider.api == core::AiApi::Claude || provider.infos.value(model).sees.has_value();
            QStringList abilities;
            const auto add = [&abilities](const std::optional<bool>& has, const QString& name) {
                if (has.value_or(false)) {
                    abilities.append(name);
                }
            };
            add(info.sees, tr("sees pictures"));
            add(info.thinks, tr("thinks first"));
            add(info.tools, tr("can use tools"));
            result.append(QVariantMap{
                {u"ref"_s, ref},
                {u"name"_s, model},
                {u"provider"_s, provider.name},
                {u"size"_s, info.size > 0 ? locale.formattedDataSize(info.size) : u""_s},
                {u"context"_s,
                 info.context > 0 ? tr("%1 tokens").arg(locale.toString(info.context)) : QString()},
                {u"parameters"_s, info.parameters},
                {u"abilities"_s, abilities.join(u", "_s)},
                {u"local"_s, provider.id == kOllamaId},
                {u"on"_s, !m_library.hidden().contains(ref)},
                {u"sees"_s, info.sees.value_or(false)},
                {u"asksSees"_s, !said}});
        }
    }
    return result;
}

void Ai::setModelOn(const QString& ref, bool on) {
    m_library.setHidden(ref, !on);
    change();
}

void Ai::setModelSees(const QString& ref, bool sees) {
    m_library.setSees(ref, sees);
    change();
}

void Ai::keepModels(const core::AiProvider& provider, const AiNetwork::Models& models) {
    if (provider.id == kOllamaId) {
        QHash<QString, core::AiModelInfo> infos = models.infos;
        for (auto it = infos.begin(); it != infos.end(); ++it) {
            // The list tells the size; what /api/show said stays.
            const core::AiModelInfo old = m_ollamaInfos.value(it.key());
            if (old.context > 0) {
                const qint64 size = it->size;
                *it = old;
                it->size = size;
            }
        }
        if (models.names != m_ollamaModels || infos != m_ollamaInfos) {
            m_ollamaModels = models.names;
            m_ollamaInfos = infos;
            change();
        }
        lookAtModels();
        return;
    }
    for (core::AiProvider old : m_library.providers()) {
        if (old.id == provider.id && (old.models != models.names || old.infos != models.infos)) {
            old.models = models.names;
            old.infos = models.infos;
            m_library.setProvider(old);
            change();
            return;
        }
    }
}

// Asks Ollama what each new model can do. That loads no model.
void Ai::lookAtModels() {
    for (const QString& model : std::as_const(m_ollamaModels)) {
        if (m_ollamaInfos.value(model).context > 0) {
            continue;
        }
        AiNetwork::prepare(
            ollamaProvider(), u"api/show"_s, this,
            [this, model](const QNetworkRequest& request, const QString& /*problem*/) {
                QNetworkReply* reply = m_network.post(
                    request,
                    QJsonDocument(QJsonObject{{u"model"_s, model}}).toJson(QJsonDocument::Compact));
                connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
                connect(reply, &QNetworkReply::finished, this, [this, reply, model] {
                    if (reply->error() != QNetworkReply::NoError) {
                        return;
                    }
                    const core::AiModelInfo known = m_ollamaInfos.value(model);
                    const core::AiModelInfo now = core::withOllamaDetails(known, reply->readAll());
                    if (now != known) {
                        m_ollamaInfos.insert(model, now);
                        change();
                    }
                });
            });
    }
}

void Ai::refreshModels() {
    lookForKeys();
    for (const core::AiProvider& provider : allProviders()) {
        if (provider.api != core::AiApi::Claude && core::isLoopback(QUrl(provider.address))) {
            m_network.listModels(
                provider, this,
                [this, provider](const AiNetwork::Models& models, const QString& problem) {
                    if (problem.isEmpty()) {
                        keepModels(provider, models);
                    }
                });
        }
    }
}

void Ai::startOllama() {
    m_pullStatus = tr("Starting Ollama...");
    emit pullChanged();
    m_network.startOllama(this, [this](const QString& problem) {
        m_pullStatus = problem.isEmpty() ? tr("Ollama runs until Daylayer ends.") : problem;
        emit pullChanged();
        refreshModels();
    });
}

void Ai::deleteModel(const QString& name) {
    if (!m_ollamaModels.contains(name)) {
        return;
    }
    const core::AiProvider provider = ollamaProvider();
    AiNetwork::prepare(
        provider, u"api/delete"_s, this,
        [this, provider, name](const QNetworkRequest& request, const QString& /*problem*/) {
            QNetworkReply* reply = m_network.remove(
                request,
                QJsonDocument(QJsonObject{{u"model"_s, name}}).toJson(QJsonDocument::Compact));
            connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
            connect(reply, &QNetworkReply::finished, this, [this, reply, provider, name] {
                const QString problem = AiNetwork::problemOf(provider, *reply, reply->readAll());
                emit message(problem.isEmpty() ? tr("%1 is deleted.").arg(name) : problem);
                refreshModels();
            });
        });
}

void Ai::pullModel(const QString& name) {
    const QString model = name.trimmed();
    if (m_pulling || !core::isModelName(model)) {
        return;
    }
    const core::AiProvider provider = ollamaProvider();
    AiNetwork::prepare(
        provider, u"api/pull"_s, this,
        [this, provider, model](const QNetworkRequest& request, const QString& /*problem*/) {
            QNetworkReply* reply = m_network.post(
                request, QJsonDocument(QJsonObject{{u"model"_s, model}, {u"stream"_s, true}})
                             .toJson(QJsonDocument::Compact));
            m_pulling = true;
            m_pullStatus = tr("Asking for %1...").arg(model);
            emit pullChanged();
            connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
            connect(reply, &QNetworkReply::readyRead, this, [this, reply, model] {
                while (reply->canReadLine()) {
                    const QByteArray line = reply->readLine();
                    const QJsonObject state = QJsonDocument::fromJson(line).object();
                    const QString problem = core::aiErrorText(line);
                    const double total = state.value(u"total"_s).toDouble();
                    if (!problem.isEmpty()) {
                        m_pullStatus = tr("Ollama says: %1").arg(problem);
                        m_pulling = false;
                    } else if (state.value(u"status"_s) == u"success"_s) {
                        m_pullStatus = tr("%1 is ready.").arg(model);
                        m_pulling = false;
                        refreshModels();
                    } else if (total > 0) {
                        const double done = state.value(u"completed"_s).toDouble();
                        m_pullStatus = tr("Downloading %1: %2 %")
                                           .arg(model)
                                           .arg(static_cast<int>(100 * done / total));
                    }
                    emit pullChanged();
                }
            });
            connect(reply, &QNetworkReply::finished, this, [this, reply, provider] {
                if (m_pulling) { // Neither done nor refused.
                    m_pulling = false;
                    m_pullStatus = AiNetwork::problemOf(provider, *reply, reply->readAll());
                    if (m_pullStatus.isEmpty()) {
                        m_pullStatus = tr("The download ended early. Start it again to go on.");
                    }
                    emit pullChanged();
                }
            });
        });
}

} // namespace daylayer::app
