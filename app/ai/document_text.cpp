// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/document_text.h"

#include "core/ai/office_text.h"
#include "local_tools.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>

#include <chrono>
#include <memory>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr std::chrono::seconds kLimit{30};

// What is known while the program runs.
struct Job {
    QTemporaryDir folder; // Private, with a link to the document.
    QByteArray output;
    bool cut = false;
};

bool isPdf(const QString& path) {
    return QFileInfo(path).suffix().compare(u"pdf"_s, Qt::CaseInsensitive) == 0;
}

DocumentText resultOf(const Job& job, bool pdf, bool ok) {
    DocumentText result;
    if (pdf) {
        result.text = QString::fromUtf8(job.output).replace(u'\f', u'\n').trimmed();
        result.cut = job.cut;
    } else {
        const core::OfficeText read = core::officeText(job.output);
        result.text = read.text;
        result.cut = job.cut || read.cut;
    }
    if (!result.text.isEmpty()) {
        return result;
    }
    if (pdf && ok) {
        result.problem = QCoreApplication::translate(
            "ai", "There is no text in it, as in a scan. Attach a picture of the page instead.");
    } else {
        result.problem = QCoreApplication::translate(
            "ai", "No text could be read in it. It may be empty, broken or locked.");
    }
    return result;
}

} // namespace

bool isDocument(const QString& path) {
    return isPdf(path) || !core::officeParts(QFileInfo(path).suffix()).isEmpty();
}

void readDocument(const QString& path, QObject* context,
                  const std::function<void(const DocumentText&)>& done) {
    const bool pdf = isPdf(path);
    const QString name = pdf ? u"pdftotext"_s : u"unzip"_s;
    const QString program = QStandardPaths::findExecutable(name);
    if (program.isEmpty()) {
        const QString install = LocalTools::installCommand(name);
        done({.text = {},
              .problem = QCoreApplication::translate("ai", "Reading it needs the program %1. %2")
                             .arg(name, install)
                             .trimmed()});
        return;
    }
    const auto job = std::make_shared<Job>();
    // unzip takes a name such as "a[1].docx" for a pattern, and would open another file.
    const QString link = job->folder.filePath(u"document"_s);
    if (!job->folder.isValid() || !QFile::link(QFileInfo(path).absoluteFilePath(), link)) {
        done({.text = {}, .problem = QCoreApplication::translate("ai", "It could not be opened.")});
        return;
    }
    auto* process = new QProcess(context);
    process->setStandardInputFile(QProcess::nullDevice());
    process->setStandardErrorFile(QProcess::nullDevice());
    // Without a terminal, unzip cannot stop to ask for a password there.
    process->setUnixProcessParameters(QProcess::UnixProcessFlag::CreateNewSession);
    const qsizetype most = core::kMostOfficeXml;
    // A small file can hold very much: it is read up to a limit, and then the program is stopped.
    const auto take = [process, job, most] {
        job->output += process->readAllStandardOutput();
        if (job->output.size() > most) {
            job->output.truncate(most);
            job->cut = true;
            process->kill();
        }
    };
    QObject::connect(process, &QProcess::readyReadStandardOutput, context, take);
    QObject::connect(process, &QProcess::errorOccurred, context,
                     [process, job, pdf, done](QProcess::ProcessError error) {
                         if (error == QProcess::FailedToStart) { // No finished() follows.
                             process->deleteLater();
                             done(resultOf(*job, pdf, false));
                         }
                     });
    QObject::connect(process, &QProcess::finished, context,
                     [process, job, pdf, take, done](int code, QProcess::ExitStatus status) {
                         process->deleteLater();
                         take();
                         done(resultOf(*job, pdf, status == QProcess::NormalExit && code == 0));
                     });
    QTimer::singleShot(kLimit, process, [process, job] {
        job->cut = true;
        process->kill();
    });
    process->start(program,
                   pdf ? QStringList{u"-q"_s, u"-enc"_s, u"UTF-8"_s, link, u"-"_s}
                       : QStringList{u"-p"_s, link} + core::officeParts(QFileInfo(path).suffix()));
}

} // namespace daylayer::app
