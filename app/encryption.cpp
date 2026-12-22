// SPDX-License-Identifier: GPL-3.0-or-later
#include "encryption.h"

#include <QCoreApplication>
#include <QProcess>
#include <QStandardPaths>
#include <QStringList>
#include <QTemporaryDir>

namespace daylayer::app::encryption {

using namespace Qt::StringLiterals;

namespace {

constexpr int kTimeoutMs = 30'000;
constexpr qsizetype kMaxOutput = qsizetype{128} << 20; // A small file can unpack to a huge one.

QString tr(const char* text) {
    return QCoreApplication::translate("encryption", text);
}

// shortcut: the window waits, about half a second for a backup without pictures; run it on the
// side if backups become large.
Result gpg(const QStringList& arguments, const QByteArray& data, const QString& passphrase,
           const QString& failed) {
    const QString program = QStandardPaths::findExecutable(u"gpg"_s);
    if (program.isEmpty()) {
        return {.data = {}, .error = tr("GnuPG (gpg) is not installed.")};
    }
    // Its own empty folder, so that nothing in the user's keys or settings takes part.
    const QTemporaryDir home;
    if (!home.isValid()) {
        return {.data = {}, .error = failed};
    }
    QProcess process;
    process.setStandardErrorFile(QProcess::nullDevice());
    process.start(program, QStringList{u"--homedir"_s, home.path(), u"--no-options"_s, u"--batch"_s,
                                       u"--quiet"_s, u"--no-symkey-cache"_s, u"--pinentry-mode"_s,
                                       u"loopback"_s, u"--passphrase-fd"_s, u"0"_s} +
                               arguments);
    if (!process.waitForStarted()) {
        return {.data = {}, .error = failed};
    }
    // The first line is the passphrase, the rest the data.
    process.write(passphrase.toUtf8() + '\n' + data);
    process.closeWriteChannel();
    Result result;
    while (process.waitForReadyRead(kTimeoutMs)) {
        result.data += process.readAllStandardOutput();
        if (result.data.size() > kMaxOutput) {
            process.kill();
        }
    }
    if (process.state() != QProcess::NotRunning && !process.waitForFinished(kTimeoutMs)) {
        process.kill();
        process.waitForFinished();
    }
    result.data += process.readAllStandardOutput();
    // A wrong passphrase or a changed file ends with an error, after some output perhaps.
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        return {.data = {}, .error = failed};
    }
    return result;
}

} // namespace

bool available() {
    return !QStandardPaths::findExecutable(u"gpg"_s).isEmpty();
}

Result lock(const QByteArray& data, const QString& passphrase) {
    return gpg({u"--symmetric"_s, u"--cipher-algo"_s, u"AES256"_s, u"--s2k-digest-algo"_s,
                u"SHA512"_s, u"--s2k-count"_s, u"65011712"_s, u"--output"_s, u"-"_s},
               data, passphrase, tr("Could not encrypt the backup."));
}

Result unlock(const QByteArray& data, const QString& passphrase) {
    return gpg({u"--decrypt"_s}, data, passphrase,
               tr("Could not open it. The passphrase is wrong, or the file is damaged."));
}

} // namespace daylayer::app::encryption
