// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <functional>

namespace daylayer::core {

// Something to do with a piece of text, all worked out on this computer.
struct TextTool {
    QString command; // Typed before the text in the palette ("sha256 hello"); empty if not offered.
    QString title;
    // The result, or an empty string when the tool does not fit the text.
    std::function<QString(const QString& text)> apply;
};

[[nodiscard]] const QList<TextTool>& textTools();

// `url` without the parameters that only track who follows it (utm_source, fbclid and so on).
[[nodiscard]] QUrl withoutTrackers(QUrl url);
// The web links in a text, in order, each once.
[[nodiscard]] QStringList linksIn(const QString& text);

} // namespace daylayer::core
