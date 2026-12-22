// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace daylayer::core {

// One line of the diagnostics page (SYS-080): "Session" "GNOME 50 on Wayland".
struct Fact {
    QString section;
    QString name;
    QString value;

    bool operator==(const Fact&) const = default;
};

// As text for a bug report, by section. Each of `privateWords` (the home folder, the user's and
// the computer's name) is replaced wherever it turns up as a word of its own, control characters
// go, and long values are cut: the facts come from the system, and nobody has read them yet.
[[nodiscard]] QString diagnosticsText(const QList<Fact>& facts, const QStringList& privateWords);

// PRETTY_NAME of /etc/os-release, "Ubuntu 26.04 LTS"; empty when it has none.
[[nodiscard]] QString systemName(const QString& osRelease);

} // namespace daylayer::core
