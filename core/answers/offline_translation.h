// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

// Translation on this computer with Argos Translate, an optional program (CMD-157). It has one
// package for each pair of languages, and goes through English where a pair is missing.
namespace daylayer::core {

// The pairs in what `argospm list` says, "translate-en_de" on each line, as "en>de".
[[nodiscard]] QStringList offlinePairs(const QByteArray& listed);
// Whether these pairs lead from one language to the other. Codes as in languageCodes().
[[nodiscard]] bool translatesOffline(const QStringList& pairs, const QString& from,
                                     const QString& to);
// The command that translates its input. The addresses of a proxy that is not there keep the
// program off the network: it could otherwise fetch a model it misses.
[[nodiscard]] QStringList offlineTranslation(const QString& from, const QString& to);
// The commands that add the packages for a pair, for the user to copy.
[[nodiscard]] QString offlineInstall(const QString& from, const QString& to);

} // namespace daylayer::core
