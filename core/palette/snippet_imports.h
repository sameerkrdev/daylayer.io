// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/palette/palette_store.h"

#include <QByteArray>
#include <QList>

// Snippets of TextExpander and aText (CLP-070). snippetsFromFile() calls these for files that are
// not JSON.
namespace daylayer::core {

// A .textexpander file, which is an XML property list. Plain and formatted snippets come as text;
// scripts are left out. Empty for any other property list.
[[nodiscard]] QList<PaletteStore::Entry> snippetsFromTextExpander(const QByteArray& plist);

// A table with commas, semicolons or tabs between its columns: abbreviation, text and maybe a
// label, as TextExpander and aText export them. A first row with column names may put them in
// another order. Empty when a row has fewer than two columns or more than the names say.
[[nodiscard]] QList<PaletteStore::Entry> snippetsFromCsv(const QByteArray& csv);

// TextExpander's %-codes as placeholders: %clipboard, %|, %snippet:x%, fill-ins and dates.
[[nodiscard]] QString withoutTextExpanderCodes(const QString& text);

} // namespace daylayer::core
