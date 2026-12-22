// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDir>
#include <QFile>
#include <QString>
#include <QTemporaryDir>

// Small shell scripts that stand in for optional programs, as the only ones on PATH next to the
// system's own tools.
class StubPrograms {
public:
    StubPrograms() {
        QDir().mkpath(bin());
        qputenv("PATH", (bin() + QStringLiteral(":/usr/bin:/bin")).toUtf8());
    }
    void add(const QString& name, const QByteArray& script) const {
        QFile file(bin() + u'/' + name);
        if (file.open(QIODevice::WriteOnly)) {
            file.write("#!/bin/sh\n" + script);
            file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                                QFileDevice::ExeOwner);
        }
    }
    // Only the stubs, so that a program installed on this computer is not found.
    void only() const { qputenv("PATH", bin().toUtf8()); }
    [[nodiscard]] QString path(const QString& name) const { return m_folder.filePath(name); }

private:
    [[nodiscard]] QString bin() const { return m_folder.filePath(QStringLiteral("bin")); }

    QTemporaryDir m_folder;
};
