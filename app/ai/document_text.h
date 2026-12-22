// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

#include <functional>

class QObject;

// The text of a PDF (AI-163) or an office document (AI-164), to attach it to a message. An
// optional program on this computer unpacks it: pdftotext or unzip. What they say stays in memory.
namespace daylayer::app {

struct DocumentText {
    QString text;
    bool cut = false; // The document has more.
    QString problem;  // Why there is no text, for the user.
};

// By the ending of its name.
[[nodiscard]] bool isDocument(const QString& path);

// `done` follows once, maybe at once, unless `context` is deleted before.
void readDocument(const QString& path, QObject* context,
                  const std::function<void(const DocumentText&)>& done);

} // namespace daylayer::app
