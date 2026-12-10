// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QImage>
#include <QString>
#include <QVariantList>

#include <KSyntaxHighlighting/Repository>

namespace daylayer::app {

// The code screenshot themes offered (CAP-027), light first: {name, background, dark} each,
// `name` as KSyntaxHighlighting knows it.
[[nodiscard]] QVariantList codeThemes(KSyntaxHighlighting::Repository& repository);

// The language names offered, as KSyntaxHighlighting knows them; "Plain text" has no colours.
[[nodiscard]] QStringList codeLanguages();

// `code` highlighted as `language` in `theme`, with line numbers, on a card with `title` on top.
// Drawn at twice the size of the screen font so it stays sharp when shared.
[[nodiscard]] QImage renderCode(KSyntaxHighlighting::Repository& repository, const QString& code,
                                const QString& language, const QString& theme,
                                const QString& title);

} // namespace daylayer::app
