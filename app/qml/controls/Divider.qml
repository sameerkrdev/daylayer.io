// SPDX-License-Identifier: GPL-3.0-or-later
// A thin line: across its parent, or `vertical` between toolbar groups.
import QtQuick
import Daylayer

Rectangle {
    property bool vertical: false

    width: vertical ? 1 : (parent ? parent.width : 0)
    height: vertical ? 20 : 1
    y: vertical ? 4 : 0
    color: Tokens.border
}
