// SPDX-License-Identifier: GPL-3.0-or-later
// What the file tools and the video editor are making and have made, newest first.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: root

    required property MediaBackend backend
    property string without
    // Without the downloads, which the downloader lists.
    readonly property var jobs: backend.jobs.filter(job => !job.download)

    visible: jobs.length > 0

    Item {
        width: parent.width
        height: 34

        SectionHeader {
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Made here")
        }
        TextButton {
            anchors.right: parent.right
            quiet: true
            text: qsTr("Clear")
            label: qsTr("Clear the list. The files stay")
            onClicked: root.backend.clearJobs()
        }
    }
    Repeater {
        // By number, so that progress does not make the rows anew.
        model: root.jobs.length

        JobRow {
            required property int index

            width: root.width
            backend: root.backend
            job: root.jobs[index] ?? ({})
            without: root.without
        }
    }
}
