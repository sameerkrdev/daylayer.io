// SPDX-License-Identifier: GPL-3.0-or-later
// The bold heading above a group of cards.
import QtQuick
import Daylayer

Text {
    topPadding: Tokens.padSmall
    color: Tokens.text
    font.pointSize: Tokens.textBody
    font.bold: true
    Accessible.role: Accessible.Heading
    Accessible.name: text
}
