// SPDX-License-Identifier: GPL-3.0-or-later
// How things move, grow and turn: quickly off and softly into place. For a Behavior or Transition.
import QtQuick
import Daylayer

NumberAnimation {
    duration: Tokens.smooth
    easing.type: Easing.OutQuint
}
