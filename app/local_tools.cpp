// SPDX-License-Identifier: GPL-3.0-or-later
#include "local_tools.h"

#include "core/dictation/dictation.h"
#include "core/programs/install_hint.h"
#include "core/vision/picture_text.h"
#include "launcher/launch.h"
#include "program_job.h"

#include <QFile>
#include <QJSEngine>
#include <QLocale>
#include <QPointer>
#include <QStandardPaths>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

QPointer<LocalTools>& theOne() {
    static QPointer<LocalTools> tools;
    return tools;
}

} // namespace

LocalTools::LocalTools(QObject* parent) : QObject(parent) {
    theOne() = this;
}

LocalTools* LocalTools::create(QQmlEngine* /*engine*/, QJSEngine* scripts) {
    LocalTools* tools = theOne();
    if (tools == nullptr) { // In the recording toolbar's process, which has no launcher.
        tools = new LocalTools(scripts);
    }
    QJSEngine::setObjectOwnership(tools, QJSEngine::CppOwnership);
    return tools;
}

QVariantList LocalTools::speechLanguages() {
    QVariantList result{QVariantMap{{u"value"_s, u"auto"_s}, {u"label"_s, tr("Any")}}};
    for (const QString& code : core::speechLanguages()) {
        result.append(
            QVariantMap{{u"value"_s, code},
                        {u"label"_s, QLocale::languageToString(QLocale::codeToLanguage(code))}});
    }
    return result;
}

void LocalTools::setCounts(int picturesRead, int dictations, const QString& dictationStatistics) {
    if (picturesRead != m_picturesRead || dictations != m_dictations ||
        dictationStatistics != m_dictationStatistics) {
        m_picturesRead = picturesRead;
        m_dictations = dictations;
        m_dictationStatistics = dictationStatistics;
        emit changed();
    }
}

bool LocalTools::has(const QString& program) {
    return !QStandardPaths::findExecutable(program).isEmpty();
}

QString LocalTools::installCommand(const QString& program) {
    QFile file(u"/etc/os-release"_s);
    const QString system =
        file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
    return core::installCommand(program, system);
}

void LocalTools::copy(const QString& text) {
    launch::copy(text);
}

void LocalTools::refresh() {
    if (!has(u"tesseract"_s)) {
        return;
    }
    runProgram({.command = {u"tesseract"_s, u"--list-langs"_s}, .input = {}}, this,
               [this](const ProgramResult& result) {
                   m_textLanguages.clear();
                   for (const QString& code :
                        core::installedLanguages(QString::fromUtf8(result.output + result.error))) {
                       m_textLanguages.append(QVariantMap{
                           {u"value"_s, code}, {u"label"_s, core::textLanguageName(code)}});
                   }
                   emit changed();
               });
}

} // namespace daylayer::app
