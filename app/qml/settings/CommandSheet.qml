// SPDX-License-Identifier: GPL-3.0-or-later
// Makes or changes one of the user's own window commands: at the left a picture of the screen
// with the window, at the right its name, size, offset and position. What it makes is the text
// that parsePlace() reads, such as "50% x 100% right". `start` is TilingBackend.wanted.
import QtQuick
import Daylayer

Sheet {
    id: sheet

    required property TilingBackend tiling
    property var start: ({})
    readonly property string old: start.old ?? ""
    property string name: start.name ?? ""
    property var wide: lengthOf(values.width)
    property var high: lengthOf(values.height)
    property var toRight: lengthOf(values.x)
    property var toDown: lengthOf(values.y)
    property string anchor: values.anchor ?? "center"
    property string screenName: values.screen ?? ""
    property string problem
    readonly property var values: tiling.placeValues(start.place || "50% x 50% center")
    readonly property string place: {
        const size = [wide, high].map(length => length.value === "" ? "*" : length.value + (length.percent ? "%" : ""));
        const signed = length => (length.value.startsWith("-") ? "" : "+") + (length.value || "0") + (length.percent ? "%" : "");
        const parts = [size.join(" x "), anchor.replace("-", " ")];
        if (Number(toRight.value) !== 0 || Number(toDown.value) !== 0)
            parts.push(signed(toRight), signed(toDown));
        if (screenName !== "")
            parts.push("screen " + screenName);
        return parts.filter(part => part !== "").join(" ");
    }
    readonly property bool understood: [wide, high].every(length => /^(\d+(\.\d+)?)?$/.test(length.value)) && [toRight, toDown].every(length => /^(-?\d+(\.\d+)?)?$/.test(length.value))
    readonly property var screen: tiling.screens[Math.max(0, tiling.screens.findIndex((one, at) => String(at + 1) === screenName))]

    function lengthOf(length: var): var {
        return {
            value: length?.value ? String(length.value) : "",
            percent: length?.percent ?? true
        };
    }
    function save(): void {
        problem = understood ? tiling.saveCommand(old, name, place) : qsTr("Type numbers for the size and the offset.");
        if (problem === "")
            closed();
    }

    title: old !== "" ? qsTr("Change %1").arg(old) : qsTr("New window command")
    icon: "grid"
    cardWidth: 860
    onSubmitted: save()

    component Label: Text {
        color: Tokens.muted
        font.pointSize: Tokens.textHint
    }

    Column {
        width: parent.width
        spacing: Tokens.padMedium

        Row {
            width: parent.width
            spacing: Tokens.padLarge

            ScreenPicture {
                width: parent.width - side.width - parent.spacing
                screenWidth: sheet.screen?.width ?? 1920
                screenHeight: sheet.screen?.height ?? 1080
                name: sheet.screen?.name ?? ""
                windows: [sheet.understood ? sheet.tiling.placed(sheet.place, screenWidth, screenHeight) : ({})]
            }
            Column {
                id: side

                width: 270
                spacing: Tokens.padSmall

                Label {
                    text: qsTr("Name")
                }
                TextArea {
                    width: parent.width
                    singleLine: true
                    tabMoves: true
                    label: qsTr("Name of the command")
                    text: sheet.name
                    onEdited: text => sheet.name = text
                    onAccepted: sheet.save()
                    Component.onCompleted: Qt.callLater(edit)
                }
                Label {
                    text: qsTr("Size")
                }
                Row {
                    width: parent.width
                    spacing: Tokens.padSmall

                    LengthField {
                        width: (parent.width - parent.spacing) / 2
                        letter: qsTr("W")
                        label: qsTr("Width")
                        length: sheet.wide
                        onChanged: length => sheet.wide = length
                    }
                    LengthField {
                        width: (parent.width - parent.spacing) / 2
                        letter: qsTr("H")
                        label: qsTr("Height")
                        length: sheet.high
                        onChanged: length => sheet.high = length
                    }
                }
                Label {
                    text: qsTr("Offset")
                }
                Row {
                    width: parent.width
                    spacing: Tokens.padSmall

                    LengthField {
                        width: (parent.width - parent.spacing) / 2
                        letter: "X"
                        label: qsTr("Offset to the right")
                        placeholder: "0"
                        length: sheet.toRight
                        onChanged: length => sheet.toRight = length
                    }
                    LengthField {
                        width: (parent.width - parent.spacing) / 2
                        letter: "Y"
                        label: qsTr("Offset down")
                        placeholder: "0"
                        length: sheet.toDown
                        onChanged: length => sheet.toDown = length
                    }
                }
                Label {
                    text: sheet.anchor === "" ? qsTr("Position: where the window is") : qsTr("Position")
                }
                AnchorGrid {
                    current: sheet.anchor
                    onChosen: anchor => sheet.anchor = anchor
                }
                Label {
                    text: qsTr("Screen")
                }
                PickList {
                    title: qsTr("Screen")
                    options: {
                        const own = [
                            {
                                value: "",
                                label: qsTr("The window's own")
                            }
                        ].concat(sheet.tiling.screens.map((one, at) => ({
                                    value: String(at + 1),
                                    label: one.name
                                })));
                        // A connector's name, or a screen that is not plugged in now.
                        return own.some(one => one.value === sheet.screenName) ? own : own.concat([
                            {
                                value: sheet.screenName,
                                label: qsTr("Screen %1").arg(sheet.screenName)
                            }
                        ]);
                    }
                    current: sheet.screenName
                    onChosen: value => sheet.screenName = value
                }
            }
        }
        Text {
            visible: sheet.problem !== ""
            width: parent.width
            text: sheet.problem
            color: Tokens.error
            wrapMode: Text.Wrap
            font.pointSize: Tokens.textBody
        }
        Row {
            anchors.right: parent.right
            spacing: Tokens.padSmall

            TextButton {
                text: qsTr("Cancel")
                onClicked: sheet.closed()
            }
            TextButton {
                primary: true
                text: sheet.old !== "" ? qsTr("Save") : qsTr("Create")
                label: text + " (Ctrl+Enter)"
                onClicked: sheet.save()
            }
        }
    }
}
