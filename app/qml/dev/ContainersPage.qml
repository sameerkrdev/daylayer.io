// SPDX-License-Identifier: GPL-3.0-or-later
// What runs in Docker or in a Kubernetes cluster, read again every few seconds while it is in
// sight, with the log of the chosen one below.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: page

    required property Containers backend
    required property bool shown
    property var asking: null // The action that waits for a yes, with its row.
    // Read again with the rows, as what is possible changes with the state.
    readonly property var actions: list.rows.count > 0 && list.row >= 0 ? backend.actions(list.row) : []
    readonly property var kinds: backend.cluster ? [["pods", qsTr("Pods")], ["deployments", qsTr("Deployments")], ["statefulsets", qsTr("Stateful sets")], ["daemonsets", qsTr("Daemon sets")], ["jobs", qsTr("Jobs")], ["cronjobs", qsTr("Cron jobs")], ["services", qsTr("Services")], ["ingresses", qsTr("Ingresses")], ["configmaps", qsTr("Config maps")], ["secrets", qsTr("Secrets")], ["persistentvolumeclaims", qsTr("Volume claims")], ["nodes", qsTr("Nodes")], ["events", qsTr("Events")]] : [["containers", qsTr("Containers")], ["images", qsTr("Images")], ["volumes", qsTr("Volumes")], ["networks", qsTr("Networks")]]

    function act(action: var): void {
        if (action.asks !== "")
            asking = {
                row: list.row,
                name: JSON.stringify(list.rows.entry(list.row)),
                action: action
            };
        else
            backend.act(list.row, action.id);
    }

    Timer {
        interval: 5000
        repeat: true
        running: page.shown
        triggeredOnStart: true
        // Not while it asks: another row could come to that place.
        onTriggered: if (page.asking === null)
            page.backend.refresh()
    }
    Connections {
        target: page.backend

        function onPlaceChanged(): void {
            list.row = -1;
            page.asking = null;
        }
    }

    Row {
        id: tools

        spacing: Tokens.padSmall

        Segmented {
            visible: !page.backend.cluster
            options: page.kinds.map(kind => ({
                        value: kind[0],
                        label: kind[1]
                    }))
            current: page.backend.kind
            onChosen: value => page.backend.kind = value
        }
        PickList {
            visible: page.backend.cluster
            title: qsTr("Kind")
            options: page.kinds.map(kind => ({
                        value: kind[0],
                        label: kind[1]
                    }))
            current: page.backend.kind
            onChosen: value => page.backend.kind = value
        }
        PickList {
            visible: page.backend.cluster && page.backend.contexts.length > 0
            title: qsTr("Cluster")
            options: page.backend.contexts.map(name => ({
                        value: name,
                        label: name
                    }))
            current: page.backend.context
            onChosen: value => page.backend.context = value
        }
        PickList {
            visible: page.backend.cluster && page.backend.namespaces.length > 0
            title: qsTr("Namespace")
            options: [
                {
                    value: "",
                    label: qsTr("All namespaces")
                }
            ].concat(page.backend.namespaces.map(name => ({
                        value: name,
                        label: name
                    })))
            current: page.backend.space
            onChosen: value => page.backend.space = value
        }
    }
    TextArea {
        anchors.right: parent.right
        width: 200
        singleLine: true
        tabMoves: true
        label: qsTr("Search")
        onEdited: text => page.backend.rows.search = text
    }
    DevTable {
        id: list

        y: tools.height + Tokens.padMedium
        width: parent.width
        height: buttons.y - y - Tokens.padSmall
        rows: page.backend.rows
        empty: page.backend.problem !== "" ? page.backend.problem : (page.backend.busy ? qsTr("Reading…") : qsTr("There are none"))
        onPicked: page.asking = null
    }
    Row {
        id: buttons

        y: (log.visible ? log.y : page.height) - height - (log.visible ? Tokens.padSmall : 0)
        height: 32
        spacing: Tokens.padSmall

        Text {
            visible: page.asking !== null
            anchors.verticalCenter: parent.verticalCenter
            text: page.asking?.action.asks ?? ""
            textFormat: Text.PlainText
            color: Tokens.text
            font.pointSize: Tokens.textBody
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        TextButton {
            visible: page.asking !== null
            text: qsTr("Cancel")
            onClicked: page.asking = null
        }
        TextButton {
            visible: page.asking !== null
            primary: true
            text: page.asking?.action.title ?? ""
            onClicked: {
                const asked = page.asking;
                page.asking = null;
                // An answer that was on its way may have moved the rows.
                if (JSON.stringify(list.rows.entry(asked.row)) === asked.name)
                    page.backend.act(asked.row, asked.action.id);
            }
        }
        Repeater {
            model: page.asking === null ? page.actions : []

            TextButton {
                required property var modelData

                icon: modelData.icon
                text: modelData.title
                onClicked: page.act(modelData)
            }
        }
        Text {
            visible: page.asking === null && (page.actions.length === 0 || page.backend.problem !== "")
            anchors.verticalCenter: parent.verticalCenter
            text: page.backend.problem !== "" && list.rows.count > 0 ? page.backend.problem : (list.rows.count > 0 ? qsTr("Choose a row for its log and what else can be done") : "")
            textFormat: Text.PlainText
            color: page.backend.problem !== "" ? Tokens.error : Tokens.muted
            font.pointSize: Tokens.textHint
        }
    }
    Rectangle {
        id: log

        visible: page.backend.linesTitle !== ""
        y: page.height - height
        width: parent.width
        height: Math.round(page.height * 0.42)
        radius: Tokens.radiusCard
        color: Tokens.surface

        Text {
            id: title

            x: Tokens.padMedium
            height: 36
            verticalAlignment: Text.AlignVCenter
            text: page.backend.linesTitle + (page.backend.following ? qsTr(" · goes on") : "")
            textFormat: Text.PlainText
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
        Row {
            anchors.right: parent.right
            anchors.rightMargin: Tokens.padSmall
            y: 2

            IconButton {
                icon: "duplicate"
                label: qsTr("Copy it all")
                onActivated: page.backend.copyLines()
            }
            IconButton {
                icon: "close"
                label: qsTr("Close")
                onActivated: page.backend.closeLines()
            }
        }
        ListView {
            id: lines

            property bool atEnd: true // Then new lines push it along.

            x: Tokens.padMedium
            y: title.height
            width: parent.width - 2 * x
            height: parent.height - y - Tokens.padSmall
            clip: true
            model: page.backend.lines
            boundsBehavior: Flickable.StopAtBounds

            ScrollThumb {}

            onMovementEnded: atEnd = atYEnd
            onCountChanged: if (atEnd && page.backend.following)
                Qt.callLater(positionViewAtEnd)
            Connections {
                target: page.backend

                function onLinesChanged(): void {
                    if (page.backend.following)
                        lines.atEnd = true;
                }
            }

            delegate: Text {
                required property string display

                width: ListView.view.width
                text: display
                textFormat: Text.PlainText
                color: Tokens.text
                wrapMode: Text.WrapAnywhere
                font.family: "monospace"
                font.pointSize: Tokens.textHint
            }
        }
    }
}
