// SPDX-License-Identifier: GPL-3.0-or-later
// A run of toolbar buttons: one row, or, when `vertical`, a grid `across` buttons wide.
import QtQuick
import Daylayer

// Not a Flow: one does not go back to a single row when its width limit is taken away.
Grid {
    property bool vertical: false
    property int across: 2

    columns: vertical ? across : 100 // 100: more than any row has.
    spacing: Tokens.space
}
