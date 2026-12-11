// SPDX-License-Identifier: GPL-3.0-or-later
// Frame controls: background (none, colour, gradient, picture), padding, rounded corners, shadow
// and aspect ratio. They edit Preferences directly; FrameStyle.style is the result. Used by the
// image editor's sidebar and the screenshot overlay's frame panel.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: settings

    // The user asked for a background picture; the owner opens a file chooser and stores the
    // chosen path in Preferences.studioImage.
    signal pictureWanted

    spacing: Tokens.padMedium

    SectionHeader {
        text: qsTr("Background")
    }
    Segmented {
        wrapWidth: settings.width
        options: [
            {
                value: "none",
                label: qsTr("None")
            },
            {
                value: "solid",
                label: qsTr("Colour")
            },
            {
                value: "gradient",
                label: qsTr("Gradient")
            },
            {
                value: "image",
                label: qsTr("Picture")
            }
        ]
        current: Preferences.studioBackground
        onChosen: value => {
            if (value === "image" && Preferences.studioImage === "")
                settings.pictureWanted();
            else
                Preferences.studioBackground = value;
        }
    }
    Flow {
        visible: Preferences.studioBackground === "gradient"
        width: parent.width
        spacing: Tokens.padSmall

        Repeater {
            model: FrameStyle.gradients.length

            Rectangle {
                id: gradientSwatch

                required property int index
                readonly property bool checked: Preferences.studioGradient === index

                width: 40
                height: 40
                radius: Tokens.radiusControl
                border.color: checked ? Tokens.focus : Tokens.border
                border.width: checked ? 3 : 1
                gradient: Gradient {
                    orientation: Gradient.Horizontal

                    GradientStop {
                        position: 0
                        color: FrameStyle.gradients[gradientSwatch.index][0]
                    }
                    GradientStop {
                        position: 1
                        color: FrameStyle.gradients[gradientSwatch.index][1]
                    }
                }
                activeFocusOnTab: true
                Accessible.role: Accessible.RadioButton
                Accessible.name: qsTr("Gradient %1").arg(index + 1)
                Accessible.checked: checked
                Accessible.onPressAction: Preferences.studioGradient = index
                Keys.onSpacePressed: Preferences.studioGradient = index

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: Preferences.studioGradient = gradientSwatch.index
                }
            }
        }
    }
    Flow {
        visible: Preferences.studioBackground === "solid"
        width: parent.width
        spacing: Tokens.padSmall

        Repeater {
            model: FrameStyle.solids

            Rectangle {
                id: solidSwatch

                required property string modelData
                readonly property bool checked: Preferences.studioColor.toUpperCase() === modelData

                width: 40
                height: 40
                radius: Tokens.radiusControl
                color: modelData
                border.color: checked ? Tokens.focus : Tokens.border
                border.width: checked ? 3 : 1
                activeFocusOnTab: true
                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData
                Accessible.checked: checked
                Accessible.onPressAction: Preferences.studioColor = modelData
                Keys.onSpacePressed: Preferences.studioColor = modelData

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: Preferences.studioColor = solidSwatch.modelData
                }
            }
        }
    }
    Row {
        visible: Preferences.studioBackground === "image"
        width: parent.width
        spacing: Tokens.padSmall

        Text {
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - chooseBackground.width - Tokens.padSmall
            text: Preferences.studioImage.split("/").pop()
            color: Tokens.muted
            elide: Text.ElideMiddle
            font.pointSize: Tokens.textHint
        }
        TextButton {
            id: chooseBackground

            icon: "folder"
            text: qsTr("Choose…")
            label: qsTr("Choose a background picture")
            onClicked: settings.pictureWanted()
        }
    }

    SectionHeader {
        text: qsTr("Padding")
    }
    Slider {
        width: parent.width
        label: qsTr("Padding")
        value: Preferences.studioPadding
        to: 30
        suffix: "%"
        onMoved: value => Preferences.studioPadding = value
    }
    SectionHeader {
        text: qsTr("Rounded corners")
    }
    Slider {
        width: parent.width
        label: qsTr("Rounded corners")
        value: Preferences.studioRadius
        to: 60
        onMoved: value => Preferences.studioRadius = value
    }
    SectionHeader {
        text: qsTr("Shadow")
    }
    Slider {
        width: parent.width
        label: qsTr("Shadow")
        value: Preferences.studioShadow
        suffix: "%"
        onMoved: value => Preferences.studioShadow = value
    }

    SectionHeader {
        text: qsTr("Aspect ratio")
    }
    Flow {
        width: parent.width
        spacing: Tokens.space

        Repeater {
            model: FrameStyle.ratios

            IconButton {
                required property var modelData

                text: modelData.label
                label: modelData.label
                bordered: true
                checked: Preferences.studioRatio === modelData.value
                onActivated: Preferences.studioRatio = modelData.value
            }
        }
    }
}
