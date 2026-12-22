// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QColor>
#include <QString>

namespace daylayer::app {

// A model's Markdown as HTML that Qt Quick can show and that loads nothing: HTML in it stays text,
// pictures become their description, and only web and mail links stay links (AI-045).
[[nodiscard]] QString answerHtml(const QString& markdown, const QColor& link);

} // namespace daylayer::app
