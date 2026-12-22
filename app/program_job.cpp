// SPDX-License-Identifier: GPL-3.0-or-later
#include "program_job.h"

#include <QProcess>
#include <QProcessEnvironment>
#include <QTimer>

namespace daylayer::app {

QProcess* runProgram(const ProgramJob& job, QObject* context,
                     const std::function<void(const ProgramResult&)>& done) {
    auto* process = new QProcess(context);
    auto* limit = new QTimer(process);
    if (job.gentle) {
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        environment.insert(QStringLiteral("OMP_THREAD_LIMIT"), QStringLiteral("1"));
        process->setProcessEnvironment(environment);
    }
    QObject::connect(limit, &QTimer::timeout, process, &QProcess::kill);
    QObject::connect(process, &QProcess::errorOccurred, context,
                     [process, done](QProcess::ProcessError error) {
                         if (error == QProcess::FailedToStart) { // No finished() follows.
                             process->deleteLater();
                             done({.output = {}, .error = process->errorString().toUtf8()});
                         }
                     });
    QObject::connect(process, &QProcess::finished, context,
                     [process, done](int code, QProcess::ExitStatus status) {
                         process->deleteLater();
                         done({.ok = status == QProcess::NormalExit && code == 0,
                               .output = process->readAllStandardOutput(),
                               .error = process->readAllStandardError()});
                     });
    process->start(job.command.constFirst(), job.command.sliced(1));
    process->write(job.input);
    process->closeWriteChannel();
    limit->start(job.limit);
    return process;
}

} // namespace daylayer::app
