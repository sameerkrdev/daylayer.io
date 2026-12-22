// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

// The text of office documents for the AI (AI-164): Word, Excel, PowerPoint and OpenDocument files,
// which are zip archives of XML. Another program unpacks them; this reads the XML. The files may
// come from anyone, so everything here has a limit.
namespace daylayer::core {

inline constexpr qsizetype kMostOfficeXml = 8'000'000;  // Bytes that are unpacked of a file.
inline constexpr qsizetype kMostOfficeText = 1'000'000; // Characters that are read out of it.

// The parts of the archive that hold the text of a file with this ending, as patterns for
// unzip; empty when it is not one of these.
[[nodiscard]] QStringList officeParts(const QString& suffix);

struct OfficeText {
    QString text;
    bool cut = false; // There was more than kMostOfficeText.
};

// The text in `xml`: the parts of one file, one after another. It may end anywhere.
[[nodiscard]] OfficeText officeText(const QByteArray& xml);

} // namespace daylayer::core
