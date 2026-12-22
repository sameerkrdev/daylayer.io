// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/palette/palette_store.h"

#include <QByteArray>
#include <QList>

// Snippets and quick links to and from files (CLP-026, CMD-032). The JSON is Raycast's export
// format, so files go both ways: snippets [{name, text, keyword}], quick links [{name, link,
// openWith}], plus Daylayer's own tags, pinned and hidden.
namespace daylayer::core {

[[nodiscard]] QByteArray snippetsToJson(const QList<PaletteStore::Entry>& snippets);
[[nodiscard]] QByteArray linksToJson(const QList<PaletteStore::Entry>& links);

// Snippets in any of: the JSON above (Raycast's or Daylayer's), one Alfred snippet file (the JSON
// files inside an .alfredsnippets archive), an Espanso match file (YAML), a .textexpander file, or
// a CSV file from TextExpander or aText (snippet_imports.h). Empty when it is none of them.
[[nodiscard]] QList<PaletteStore::Entry> snippetsFromFile(const QByteArray& data);
[[nodiscard]] QList<PaletteStore::Entry> linksFromJson(const QByteArray& data);

} // namespace daylayer::core
