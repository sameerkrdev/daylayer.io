// SPDX-License-Identifier: GPL-3.0-or-later
#include "speech_models.h"

#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

QString modelFolder() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
           u"/daylayer/models"_s;
}

QString own(const core::SpeechModel& model) {
    return modelFolder() + u'/' + model.file;
}

const core::SpeechModel* find(core::SpeechProgram program, const QString& id) {
    const auto& all = core::speechModels();
    const auto model = std::ranges::find_if(all, [&](const core::SpeechModel& candidate) {
        return candidate.program == program && candidate.id == id;
    });
    return model == all.end() ? nullptr : &*model;
}

core::SpeechProgram shown() {
    return SpeechModels::found().value_or(core::SpeechProgram::WhisperCpp);
}

} // namespace

SpeechModels::SpeechModels(QObject* parent) : QObject(parent) {}

SpeechModels::~SpeechModels() {
    if (m_reply != nullptr) {
        m_reply->disconnect(this);
        m_part.remove();
    }
}

std::optional<core::SpeechProgram> SpeechModels::found() {
    if (!QStandardPaths::findExecutable(u"whisper-cli"_s).isEmpty()) {
        return core::SpeechProgram::WhisperCpp;
    }
    if (!QStandardPaths::findExecutable(u"whisper"_s).isEmpty()) {
        return core::SpeechProgram::Whisper;
    }
    return std::nullopt;
}

QString SpeechModels::program() {
    const auto program = found();
    if (!program) {
        return {};
    }
    return *program == core::SpeechProgram::WhisperCpp ? u"whisper-cli"_s : u"whisper"_s;
}

QString SpeechModels::pathOf(core::SpeechProgram program, const QString& id) {
    const core::SpeechModel* model = find(program, id);
    if (model == nullptr) {
        return {};
    }
    QStringList places{own(*model)};
    if (program == core::SpeechProgram::Whisper) { // Where it keeps those it downloaded itself.
        places << QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) +
                      u"/whisper/"_s + model->file;
    }
    for (const QString& place : std::as_const(places)) {
        if (QFileInfo(place).size() == model->size) {
            return place;
        }
    }
    return {};
}

QVariantList SpeechModels::models() {
    QVariantList result;
    const core::SpeechProgram program = shown();
    for (const core::SpeechModel& model : core::speechModels()) {
        if (model.program == program) {
            result.append(QVariantMap{
                {u"id"_s, model.id},
                {u"size"_s, QLocale().formattedDataSize(model.size, 0, QLocale::DataSizeSIFormat)},
                {u"there"_s, !pathOf(program, model.id).isEmpty()},
                {u"own"_s, QFile::exists(own(model))}});
        }
    }
    return result;
}

void SpeechModels::download(const QString& id) {
    if (const core::SpeechModel* model = find(shown(), id)) {
        downloadModel(*model);
    }
}

void SpeechModels::downloadModel(const core::SpeechModel& model) {
    if (m_reply != nullptr) {
        return;
    }
    m_model = model;
    m_problem.clear();
    m_progress = 0;
    m_hash.reset();
    QDir().mkpath(modelFolder());
    m_part.setFileName(own(model) + u".part"_s);
    if (!m_part.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        end(tr("Could not write to %1.").arg(modelFolder()));
        return;
    }
    QNetworkRequest request{QUrl(model.url)};
    request.setHeader(QNetworkRequest::UserAgentHeader, u"Daylayer"_s);
    m_reply = m_network.get(request);
    m_reply->setReadBufferSize(qint64{4} * 1024 * 1024);
    connect(m_reply, &QNetworkReply::readyRead, this, &SpeechModels::take);
    connect(m_reply, &QNetworkReply::finished, this, [this] {
        if (m_reply == nullptr) {
            return; // Given up in take().
        }
        if (m_reply->error() != QNetworkReply::NoError) {
            end(tr("The download failed: %1").arg(m_reply->errorString()));
            return;
        }
        take();
        if (m_reply == nullptr) {
            return;
        }
        if (m_part.size() != m_model.size || m_hash.result().toHex() != m_model.sha256) {
            end(tr("The file is not the one its makers published, so it was deleted."));
            return;
        }
        m_part.close();
        QFile::remove(own(m_model));
        if (!m_part.rename(own(m_model))) {
            end(tr("Could not write to %1.").arg(modelFolder()));
            return;
        }
        end({});
    });
    emit changed();
}

void SpeechModels::take() {
    const QByteArray data = m_reply->readAll();
    m_hash.addData(data);
    if (m_part.write(data) != data.size()) {
        end(tr("Could not write the model. Is the disk full?"));
        return;
    }
    if (m_part.size() > m_model.size) {
        end(tr("The file is not the one its makers published, so it was deleted."));
        return;
    }
    m_progress = static_cast<double>(m_part.size()) / static_cast<double>(m_model.size);
    emit progressChanged();
}

void SpeechModels::cancel() {
    if (m_reply != nullptr) {
        end({});
    }
}

void SpeechModels::remove(const QString& id) {
    if (const core::SpeechModel* model = find(shown(), id)) {
        QFile::remove(own(*model));
        emit changed();
    }
}

// Ends the download and throws away what is not a whole model.
void SpeechModels::end(const QString& problem) {
    if (QNetworkReply* reply = m_reply; reply != nullptr) {
        m_reply.clear();
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
    if (m_part.fileName().endsWith(u".part")) {
        m_part.remove();
    }
    m_part.setFileName({});
    m_model = {};
    m_problem = problem;
    emit changed();
}

} // namespace daylayer::app
