// SPDX-License-Identifier: GPL-3.0-or-later
#include "launch.h"

#include "web.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDesktopServices>
#include <QDir>
#include <QGuiApplication>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTimer>

namespace daylayer::app::launch {

using namespace Qt::StringLiterals;

namespace {

constexpr int kOutputTimeoutMs = 5000;

QString tr(const char* text) {
    return QCoreApplication::translate("launch", text);
}

QProcessEnvironment childEnvironment() {
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.remove(u"XDG_ACTIVATION_TOKEN"_s);
    if (environment.value(u"QT_QPA_PLATFORMTHEME"_s) == u"gnome") {
        environment.remove(u"QT_QPA_PLATFORMTHEME"_s); // Daylayer's own (see main.cpp).
    }
    return environment;
}

} // namespace

// shortcut: no activation token is handed on, so an app that is already running may say it is
// ready instead of coming to the front; pass one when Qt has a public call for it.
QString start(const QStringList& command, const QString& directory) {
    if (command.isEmpty()) {
        return tr("There is nothing to run.");
    }
    QProcess process;
    process.setProgram(command.constFirst());
    process.setArguments(command.sliced(1));
    process.setWorkingDirectory(directory.isEmpty() ? QDir::homePath() : directory);
    process.setProcessEnvironment(childEnvironment());
    process.setStandardOutputFile(QProcess::nullDevice());
    process.setStandardErrorFile(QProcess::nullDevice());
    if (!process.startDetached()) {
        return tr("Could not start %1.").arg(command.constFirst());
    }
    return {};
}

QString inTerminal(const QStringList& command, bool keepOpen, const QString& directory) {
    for (const QString& terminal : {u"xdg-terminal-exec"_s, u"x-terminal-emulator"_s}) {
        if (QStandardPaths::findExecutable(terminal).isEmpty()) {
            continue;
        }
        QStringList line{terminal};
        if (terminal == u"x-terminal-emulator") {
            line << u"-e"_s;
        }
        if (keepOpen) {
            // A fixed script: the command reaches it as separate arguments ("$@"), so the shell
            // reads nothing in them.
            line << u"sh"_s << u"-c"_s
                 << u"\"$@\"; printf '\\n[Finished. Press Enter to close.]'; read -r _"_s
                 << u"sh"_s;
        }
        return start(line + command, directory);
    }
    return tr("No terminal was found.");
}

// shortcut: the palette does not respond meanwhile; run it on the side if scripts that take
// seconds become common.
QString output(const QStringList& command, bool& ok) {
    ok = false;
    if (command.isEmpty()) {
        return tr("There is nothing to run.");
    }
    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.setProcessEnvironment(childEnvironment());
    process.setWorkingDirectory(QDir::homePath());
    process.start(command.constFirst(), command.sliced(1), QIODevice::ReadOnly);
    if (!process.waitForStarted()) {
        return tr("Could not start %1.").arg(command.constFirst());
    }
    if (!process.waitForFinished(kOutputTimeoutMs)) {
        process.kill();
        process.waitForFinished();
        return tr("It was still running after 5 seconds and was stopped. Run it in a terminal "
                  "instead.");
    }
    ok = process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    QString text = QString::fromUtf8(process.readAll()).trimmed();
    if (!text.isEmpty()) {
        return text;
    }
    return ok ? tr("Done.") : tr("It failed, with exit code %1.").arg(process.exitCode());
}

void run(const Job& job, QObject* context, const std::function<void(const QString&, bool)>& done) {
    auto* process = new QProcess(context);
    auto* limit = new QTimer(process);
    process->setProcessChannelMode(QProcess::MergedChannels);
    process->setProcessEnvironment(childEnvironment());
    process->setWorkingDirectory(job.directory.isEmpty() ? QDir::homePath() : job.directory);
    QObject::connect(limit, &QTimer::timeout, process, &QProcess::kill);
    QObject::connect(
        process, &QProcess::errorOccurred, context,
        [process, done, name = job.command.constFirst()](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) { // No finished() follows.
                process->deleteLater();
                done(tr("Could not start %1.").arg(name), false);
            }
        });
    QObject::connect(process, &QProcess::finished, context,
                     [process, done](int code, QProcess::ExitStatus status) {
                         process->deleteLater();
                         done(QString::fromUtf8(process->readAll()).trimmed(),
                              status == QProcess::NormalExit && code == 0);
                     });
    process->start(job.command.constFirst(), job.command.sliced(1));
    process->write(job.input);
    process->closeWriteChannel();
    limit->start(job.limit);
}

void notify(const QString& title, const QString& text, bool urgent) {
    QDBusMessage call = QDBusMessage::createMethodCall(
        u"org.freedesktop.Notifications"_s, u"/org/freedesktop/Notifications"_s,
        u"org.freedesktop.Notifications"_s, u"Notify"_s);
    constexpr uchar kNormal = 1;
    constexpr uchar kCritical = 2;
    QVariantMap hints{{u"urgency"_s, QVariant::fromValue(urgent ? kCritical : kNormal)},
                      {u"desktop-entry"_s, QStringLiteral(DAYLAYER_APP_ID)}};
    if (urgent) {
        hints.insert(u"sound-name"_s, u"alarm-clock-elapsed"_s);
    }
    call << u"Daylayer"_s << 0U << QStringLiteral(DAYLAYER_APP_ID) << title << text.toHtmlEscaped()
         << QStringList() << hints << (urgent ? 0 : -1);
    QDBusConnection::sessionBus().asyncCall(call);
}

void tellState(const QString& title, const QString& text) {
    static uint last = 0;
    QDBusMessage call = QDBusMessage::createMethodCall(
        u"org.freedesktop.Notifications"_s, u"/org/freedesktop/Notifications"_s,
        u"org.freedesktop.Notifications"_s, u"Notify"_s);
    call << u"Daylayer"_s << last << QStringLiteral(DAYLAYER_APP_ID) << title
         << text.toHtmlEscaped() << QStringList()
         << QVariantMap{{u"desktop-entry"_s, QStringLiteral(DAYLAYER_APP_ID)},
                        {u"transient"_s, true}}
         << -1;
    auto* answer = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), qApp);
    QObject::connect(answer, &QDBusPendingCallWatcher::finished, answer, [answer] {
        last = QDBusPendingReply<uint>(*answer).value(); // 0 after an error.
        answer->deleteLater();
    });
}

QString open(const QUrl& url) {
    if (url.scheme() == u"http" || url.scheme() == u"https") {
        return web::open(url);
    }
    return QDesktopServices::openUrl(url) ? QString() : tr("Could not open it.");
}

QString showInFolder(const QString& path) {
    QDBusMessage call = QDBusMessage::createMethodCall(
        u"org.freedesktop.FileManager1"_s, u"/org/freedesktop/FileManager1"_s,
        u"org.freedesktop.FileManager1"_s, u"ShowItems"_s);
    call << QStringList{QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded)} << QString();
    QDBusConnection::sessionBus().asyncCall(call);
    return {};
}

void copy(const QString& text) {
    QGuiApplication::clipboard()->setText(text);
}

} // namespace daylayer::app::launch
