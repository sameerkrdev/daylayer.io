// SPDX-License-Identifier: GPL-3.0-or-later
// One file that is being made or was made or saved, with what can be done with it.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: row

    required property MediaBackend backend
    // One of the backend's jobs, or one of `saved`, which has no state.
    required property var job
    property string without // The tool this window is.
    readonly property string state_: job.state ?? "done"
    readonly property bool going: state_ === "running" || state_ === "waiting"
    readonly property bool done: state_ === "done"
    readonly property string kind: done ? backend.kindOf(job.path) : ""
    readonly property string says: {
        switch (state_) {
        case "waiting":
            return qsTr("Waiting");
        case "running":
            if (!(job.part >= 0))
                return qsTr("Working");
            const percent = qsTr("%1 %").arg(Math.floor(job.part * 100));
            if (!(job.left > 0))
                return percent;
            return job.left < 90 ? qsTr("%1, about %2 seconds left").arg(percent).arg(Math.ceil(job.left)) : qsTr("%1, about %2 minutes left").arg(percent).arg(Math.round(job.left / 60));
        case "done":
            return job.details ?? (job.before && job.size ? qsTr("%1 before, %2 now").arg(job.before).arg(job.size) : job.size ?? "");
        case "stopped":
            return qsTr("Stopped");
        default:
            return qsTr("Failed: %1").arg(job.note ?? "");
        }
    }

    implicitHeight: Math.max(picture.height, words.implicitHeight) + 2 * Tokens.padSmall
    onDoneChanged: cover()
    Component.onCompleted: cover()

    function cover(): void {
        if (done && !job.picture && kind !== "")
            backend.addCover(job.path);
    }

    Rectangle {
        anchors.fill: parent
        anchors.leftMargin: -Tokens.space
        anchors.rightMargin: -Tokens.space
        radius: Tokens.radiusControl
        color: opens.containsMouse ? Tokens.elevated : "transparent"
        border.color: activeFocus ? Tokens.focus : "transparent"
        border.width: Tokens.focusWidth
        activeFocusOnTab: row.done
        Accessible.role: row.done ? Accessible.Button : Accessible.Grouping
        Accessible.name: qsTr("Open %1").arg(name.text)
        Accessible.onPressAction: opens.clicked(null)
        Keys.onSpacePressed: opens.clicked(null)
        Keys.onReturnPressed: opens.clicked(null)

        MouseArea {
            id: opens

            enabled: row.done
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: row.backend.openFile(row.job.path)
        }
    }
    VideoCard {
        id: picture

        anchors.verticalCenter: parent.verticalCenter
        width: 64
        height: 40
        picture: row.job.picture ?? ""
        icon: row.kind === "sound" ? "sound" : row.kind === "pdf" ? "note" : row.kind === "image" ? "image" : row.done && row.kind === "" ? "folder" : "film"

        ClipStrip {
            visible: row.done && !row.job.picture
            anchors.fill: parent
            previews: row.backend.previews
            file: row.done ? row.job.path : ""
            cover: true
        }
    }
    Column {
        id: words

        x: picture.width + Tokens.padMedium
        width: actions.x - x - Tokens.padSmall
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2

        Text {
            id: name

            width: parent.width
            text: row.done && !row.job.details ? row.job.path.split("/").pop() : row.job.title ?? ""
            textFormat: Text.PlainText
            elide: row.job.details ? Text.ElideRight : Text.ElideMiddle
            color: Tokens.text
            font.pointSize: Tokens.textBody
            font.weight: Font.Medium
        }
        Text {
            width: parent.width
            text: row.says
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            maximumLineCount: 6
            elide: Text.ElideRight
            color: row.state_ === "failed" ? Tokens.error : Tokens.muted
            font.pointSize: Tokens.textHint
            Accessible.role: Accessible.StaticText
            Accessible.name: text
        }
        Rectangle {
            visible: row.state_ === "running"
            width: parent.width
            height: 4
            radius: 2
            color: Tokens.fill

            Rectangle {
                width: parent.width * Math.max(0, row.job.part ?? 0)
                height: parent.height
                radius: 2
                color: Tokens.accentFill
            }
        }
    }
    Row {
        id: actions

        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter

        IconButton {
            visible: row.going
            icon: "close"
            label: qsTr("Stop %1").arg(row.job.title ?? "")
            onActivated: row.backend.stop(row.job.id)
        }
        IconButton {
            visible: row.done
            width: Tokens.toolWidthSmall
            icon: "folder"
            label: qsTr("Show in folder")
            onActivated: row.backend.showInFolder(row.job.path)
        }
        UseInButton {
            anchors.verticalCenter: parent.verticalCenter
            width: Tokens.toolWidthSmall
            compact: true
            path: row.done ? row.job.path : ""
            kind: row.job.folder ? "folder" : row.kind
            without: row.without
        }
    }
}
