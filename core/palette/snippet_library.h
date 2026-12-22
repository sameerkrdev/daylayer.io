// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/palette/palette_store.h"

#include <QList>

namespace daylayer::core {

// Ready snippets that come with Daylayer, to add from (CLP-071). The first tag is what they are
// for. None is in the user's own list until they add it.
[[nodiscard]] QList<PaletteStore::Entry> snippetLibrary();

} // namespace daylayer::core
