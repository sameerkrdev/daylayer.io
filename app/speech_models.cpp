// SPDX-License-Identifier: GPL-3.0-or-later
#include "speech_models.h"

#include "platform/linux/portal.h"
#include "preferences.h"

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

bool installed(core::SpeechProgram program) {
    return !QStandardPaths::findExecutable(core::speechProgramName(program)).isEmpty();
}

// OpenAI's `whisper` has the same models as whisper-cli, which is quicker.
bool offered(core::SpeechProgram program) {
    const bool python =
        !installed(core::SpeechProgram::WhisperCpp) && installed(core::SpeechProgram::Whisper);
    switch (program) {
    case core::SpeechProgram::Whisper:
        return python;
    case core::SpeechProgram::WhisperCpp:
        return !python;
    case core::SpeechProgram::TinyAsr:
        break;
    }
    return true;
}

const core::SpeechModel* find(const QString& id) {
    const auto& all = core::speechModels();
    const auto model = std::ranges::find_if(all, [&](const core::SpeechModel& candidate) {
        return candidate.id == id && offered(candidate.program);
    });
    return model == all.end() ? nullptr : &*model;
}

// The model's file; empty when it is not on this computer.
QString pathOf(const core::SpeechModel& model) {
    QStringList places{own(model)};
    if (model.program == core::SpeechProgram::Whisper) { // Where it keeps those it got itself.
        places << QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) +
                      u"/whisper/"_s + model.file;
    }
    for (const QString& place : std::as_const(places)) {
        if (QFileInfo(place).size() == model.size) {
            return place;
        }
    }
    return {};
}

} // namespace

SpeechModels::SpeechModels(QObject* parent) : QObject(parent) {}

SpeechModels::~SpeechModels() {
    if (m_reply != nullptr) {
        m_reply->disconnect(this);
        m_part.remove();
    }
}

SpeechModels::Choice SpeechModels::chosen() {
    const QString id = preferences::dictationModel();
    Choice choice;
    if (id.startsWith(u'/')) {
        choice.model.id = id;
        choice.path = QFileInfo(id).isFile() ? id : QString();
    } else if (const core::SpeechModel* model = find(id)) {
        choice.model = *model;
        choice.path = pathOf(*model);
        if (model->program == core::SpeechProgram::TinyAsr) {
            choice.finder = pathOf(core::speechFinder());
            if (choice.finder.isEmpty()) {
                choice.path.clear();
            }
        }
    }
    choice.runs = installed(choice.model.program);
    return choice;
}

QString SpeechModels::program() {
    const Choice choice = chosen();
    if (choice.runs) {
        return core::speechProgramName(choice.model.program);
    }
    for (const auto program : {core::SpeechProgram::WhisperCpp, core::SpeechProgram::Whisper,
                               core::SpeechProgram::TinyAsr}) {
        if (installed(program)) {
            return core::speechProgramName(program);
        }
    }
    return {};
}

QVariantList SpeechModels::models() {
    QVariantList result;
    for (const core::SpeechModel& model : core::speechModels()) {
        if (offered(model.program)) {
            result.append(QVariantMap{
                {u"id"_s, model.id},
                {u"program"_s, core::speechProgramName(model.program)},
                {u"runs"_s, installed(model.program)},
                {u"size"_s, QLocale().formattedDataSize(model.size, 0, QLocale::DataSizeSIFormat)},
                {u"there"_s, !pathOf(model).isEmpty()},
                {u"own"_s, QFile::exists(own(model))},
                {u"languages"_s, model.languages}});
        }
    }
    return result;
}

void SpeechModels::chooseFile() {
    platform::chooseFile(this, tr("Choose a Whisper model file"), false, [this](const QUrl& url) {
        const QString path = url.toLocalFile();
        QFile file(path);
        // How such a file starts: "ggml", as a number.
        if (!file.open(QIODevice::ReadOnly) || file.read(4) != "lmgg") {
            m_problem = tr("%1 is not a model file for whisper.cpp.").arg(url.fileName());
            emit changed();
            return;
        }
        m_problem.clear();
        emit changed();
        emit fileChosen(path);
    });
}

void SpeechModels::download(const QString& id) {
    if (const core::SpeechModel* model = find(id)) {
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
        const bool finder = m_model.program == core::SpeechProgram::TinyAsr &&
                            pathOf(core::speechFinder()).isEmpty();
        end({});
        if (finder) { // 2 MB, which the button that was pressed stands for as well.
            downloadModel(core::speechFinder());
        }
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
    if (const core::SpeechModel* model = find(id)) {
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
