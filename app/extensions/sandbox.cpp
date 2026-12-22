// SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/sandbox.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

#include <optional>

namespace daylayer::app::sandbox {

using namespace Qt::StringLiterals;

namespace {

constexpr auto kPath = "/usr/local/bin:/usr/bin:/bin"_L1;

QString tr(const char* text) {
    return QCoreApplication::translate("extensions", text);
}

// Only the system's own places, so that nothing in the home folder answers to "python3".
QString findProgram(const QString& name) {
    return QStandardPaths::findExecutable(name, QString(kPath).split(u':'));
}

// A few common values, and nothing that may hold a secret or lead out of the box, such as the
// address of the session bus.
QProcessEnvironment plainEnvironment() {
    const QProcessEnvironment all = QProcessEnvironment::systemEnvironment();
    QProcessEnvironment result;
    result.insert(u"PATH"_s, kPath);
    result.insert(u"HOME"_s, QDir::homePath());
    for (const QString& name : {u"LANG"_s, u"LC_ALL"_s, u"TZ"_s}) {
        if (all.contains(name)) {
            result.insert(name, all.value(name));
        }
    }
    return result;
}

// The box without anything of the user's: programs and libraries to read, a few files of /etc, an
// empty /tmp, and namespaces of its own.
QStringList emptyBox(const QString& bubblewrap, bool network) {
    QStringList line{bubblewrap,
                     u"--die-with-parent"_s,
                     u"--new-session"_s, // It cannot type into a terminal.
                     u"--unshare-user"_s,
                     u"--unshare-ipc"_s,
                     u"--unshare-pid"_s,
                     u"--unshare-uts"_s,
                     u"--unshare-cgroup-try"_s,
                     u"--ro-bind"_s,
                     u"/usr"_s,
                     u"/usr"_s};
    if (!network) {
        line << u"--unshare-net"_s;
    }
    for (const QString& name : {u"/bin"_s, u"/sbin"_s, u"/lib"_s, u"/lib64"_s}) {
        const QFileInfo place(name);
        if (place.isSymLink()) {
            line << u"--symlink"_s << u"usr"_s + name << name;
        } else if (place.exists()) {
            line << u"--ro-bind"_s << name << name;
        }
    }
    // What programs need to start, to know the time and, with a network, names and certificates.
    QStringList files{u"/etc/alternatives"_s, u"/etc/ld.so.cache"_s, u"/etc/localtime"_s};
    if (network) {
        files << u"/etc/resolv.conf"_s << u"/etc/nsswitch.conf"_s << u"/etc/hosts"_s
              << u"/etc/ssl"_s << u"/etc/ca-certificates"_s << u"/etc/pki"_s;
    }
    for (const QString& file : std::as_const(files)) {
        line << u"--ro-bind-try"_s << file << file;
    }
    return line << u"--proc"_s << u"/proc"_s << u"--dev"_s << u"/dev"_s << u"--tmpfs"_s
                << u"/tmp"_s;
}

QStringList folderMounts(const core::ExtensionPermissions& permissions) {
    QStringList line;
    const QString home = QDir::homePath();
    for (const core::FolderPermission& folder : permissions.folders) {
        const QString path = home + folder.path.sliced(1);
        // With its links followed, so that a link cannot lead to somewhere the user was not told.
        const QString real = QFileInfo(path).canonicalFilePath();
        if (core::isGrantable(real, QDir(home).canonicalPath()) && QFileInfo(real).isDir()) {
            line << (folder.write ? u"--bind"_s : u"--ro-bind"_s) << real << path;
        }
    }
    return line;
}

} // namespace

QString problem() {
    static const QString found = [] {
        const QString bubblewrap = findProgram(u"bwrap"_s);
        if (bubblewrap.isEmpty()) {
            return tr("The program bubblewrap (bwrap) is not installed.");
        }
        QProcess process;
        const QStringList line = emptyBox(bubblewrap, false) << u"/usr/bin/true"_s;
        process.setProcessEnvironment(plainEnvironment());
        process.start(line.constFirst(), line.sliced(1), QIODevice::ReadOnly);
        constexpr int kPatienceMs = 3000;
        if (!process.waitForFinished(kPatienceMs)) {
            process.kill();
            process.waitForFinished(kPatienceMs);
            return tr("The program bubblewrap (bwrap) does not work here.");
        }
        return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0
                   ? QString()
                   : tr("This system does not let bubblewrap (bwrap) make a sandbox.");
    }();
    return found;
}

Start prepare(const core::ExtensionManifest& manifest, const QString& folder, const QString& data,
              bool boxed) {
    Start start{.command = {}, .environment = plainEnvironment(), .problem = {}};
    start.environment.insert(u"DAYLAYER_DATA"_s, data);
    QString program = manifest.run.constFirst();
    if (const QFileInfo own(folder + u'/' + program); program.contains(u'/') || own.isFile()) {
        // A link in it could lead to any program.
        const QString real = own.canonicalFilePath();
        if (!real.startsWith(QFileInfo(folder).canonicalFilePath() + u'/') || !own.isExecutable()) {
            start.problem = tr("Its program %1 is missing or cannot be run.").arg(program);
            return start;
        }
        program = own.filePath();
    } else {
        const QString found = findProgram(program);
        if (found.isEmpty()) {
            start.problem = tr("It needs the program %1, which is not installed.").arg(program);
            return start;
        }
        program = found;
    }
    for (const QString& needed : manifest.permissions.programs) {
        if (findProgram(needed).isEmpty()) {
            start.problem = tr("It needs the program %1, which is not installed.").arg(needed);
            return start;
        }
    }
    if (boxed) {
        if (start.problem = problem(); !start.problem.isEmpty()) {
            return start;
        }
        start.command = emptyBox(findProgram(u"bwrap"_s), !manifest.permissions.hosts.isEmpty())
                        << u"--dir"_s << QDir::homePath();
        // Its own folders last, so that nothing it was granted lies over them.
        start.command += folderMounts(manifest.permissions);
        start.command << u"--ro-bind"_s << folder << folder << u"--bind"_s << data << data
                      << u"--chdir"_s << folder << u"--"_s;
    }
    start.command << program << manifest.run.sliced(1);
    return start;
}

} // namespace daylayer::app::sandbox
