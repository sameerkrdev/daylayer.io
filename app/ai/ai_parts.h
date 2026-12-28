// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/ai/provider.h"

#include <QString>

// What the files of the class Ai share.
namespace daylayer::app {

inline constexpr QLatin1StringView kOllamaId("ollama");
inline constexpr QLatin1StringView kClaudeId("claude");
inline constexpr qsizetype kShownText = 2000; // Of an attachment, for the user to look at.

// Ollama on this computer, without its models.
[[nodiscard]] core::AiProvider ollamaProvider();
// The Icon.qml name for an AiAttachment's kind.
[[nodiscard]] QString attachmentIcon(const QString& kind);
// As an address that QML shows; empty without a picture, as for one of a saved chat.
[[nodiscard]] QString attachmentPicture(const QByteArray& picture);
// Selected text of any app, or else copied text, as far as it fits a question.
[[nodiscard]] QString textToWorkOn();

} // namespace daylayer::app
