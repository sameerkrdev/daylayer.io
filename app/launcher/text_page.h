// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/answers/answers.h"
#include "palette_item.h"

#include <QList>
#include <QString>

#include <functional>

namespace daylayer::app {

// How the user has the calculator read and write numbers.
[[nodiscard]] core::AnswerSettings answerSettings();

// What can be done with a piece of text that was selected or copied: open it, search for it,
// change it, show it as a QR code and so on.
[[nodiscard]] QList<PaletteItem> textItems(const QString& text,
                                           const std::function<void(const QVariantMap&)>& present,
                                           const std::function<void(const QString&)>& saveSnippet);

} // namespace daylayer::app
