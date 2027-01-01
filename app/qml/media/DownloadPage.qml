// SPDX-License-Identifier: GPL-3.0-or-later
// The video downloader. It starts with a field for a web address and what was saved before; once
// something is found, it shows what there is to choose from, with one button to save it.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: root

    required property MediaBackend backend
    readonly property var found: backend.found
    readonly property bool ready: found.title !== undefined
    // A playlist, a channel, a post with several things or a gallery.
    readonly property bool several: (found.items ?? []).length > 0
    readonly property bool busy: downloads.length > 0
    // The list beside the choices: what is going on, then what was saved.
    readonly property var downloads: backend.jobs.filter(job => job.download)
    readonly property var kinds: [
        {
            value: "video",
            label: qsTr("Video")
        },
        {
            value: "sound",
            label: qsTr("Sound")
        },
        {
            value: "pictures",
            label: qsTr("Pictures")
        }
    ].filter(kind => choices[kind.value].length > 0)
    // Each as {name, kind, size, format, url}.
    readonly property var choices: {
        const sounds = found.sounds ?? [];
        const videos = found.videos ?? [];
        return {
            video: videos.concat((found.silent ?? []).map(one => Object.assign({}, one, {
                    kind: qsTr("%1, no sound").arg(one.kind)
                }))),
            sound: (sounds.length + videos.length > 0 ? [
                    {
                        name: "MP3",
                        kind: qsTr("Plays everywhere"),
                        size: "",
                        format: "sound"
                    }
                ] : []).concat(sounds),
            pictures: found.pictures ?? []
        };
    }
    property string wanted: "video"
    readonly property string kind: kinds.some(kind => kind.value === wanted) ? wanted : (kinds[0]?.value ?? "video")
    readonly property var rows: choices[kind]
    property int picked: 0
    readonly property var choice: rows[picked] ?? null
    property bool subtitles: false
    property string message: ""
    property string copied: ""

    // 1080p if there is one: more is large, and few screens show it.
    function pickUsual(): void {
        picked = kind === "video" ? Math.max(0, rows.findIndex(row => parseInt(row.name) <= 1080)) : 0;
    }
    function look(address: string, how: string): void {
        message = "";
        backend.lookUp(address, how);
    }
    function save(): void {
        if (kind === "pictures")
            backend.savePictureFrom(choice.url);
        else
            message = backend.download(choice.format, subtitles && kind === "video", choice.name);
    }
    function readCopied(): void {
        copied = backend.copiedLink();
    }

    onRowsChanged: pickUsual()
    Window.onActiveChanged: if (Window.active)
        readCopied()

    // The address, large in the middle at first, then a bar at the top.
    Rectangle {
        visible: root.ready
        width: parent.width
        height: bar.y + bar.height + Tokens.padMedium
        color: Tokens.surface

        Divider {
            anchors.bottom: parent.bottom
        }
    }
    Text {
        id: heading

        visible: !root.ready
        y: Math.max(Tokens.padLarge, root.height * 0.08)
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        text: qsTr("Save a video, a playlist, a post or a picture")
        color: Tokens.text
        font.pointSize: Tokens.textTitle + 4
        font.weight: Font.DemiBold
        Accessible.role: Accessible.Heading
        Accessible.name: text
    }
    Rectangle {
        id: bar

        x: (parent.width - width) / 2
        y: root.ready ? Tokens.padMedium : heading.y + heading.height + 2 * Tokens.padMedium
        width: root.ready ? parent.width - 4 * Tokens.padMedium : Math.min(720, parent.width - 4 * Tokens.padLarge)
        height: root.ready ? 46 : 56
        radius: 14
        color: Tokens.surface
        border.color: link.editing ? Tokens.focus : Tokens.border

        Icon {
            x: Tokens.padLarge
            anchors.verticalCenter: parent.verticalCenter
            name: "link"
            color: Tokens.muted
        }
        TextArea {
            id: link

            x: 2 * Tokens.padLarge + Tokens.padSmall
            width: buttons.x - x - Tokens.padSmall
            anchors.verticalCenter: parent.verticalCenter
            singleLine: true
            tabMoves: true
            color: "transparent"
            border.width: 0
            label: qsTr("Paste the address of a video, playlist, story, post or picture")
            onAccepted: root.look(text, "")
        }
        Row {
            id: buttons

            anchors.right: parent.right
            anchors.rightMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            spacing: Tokens.padSmall

            TextButton {
                height: bar.height - 12
                icon: "clipboard"
                text: qsTr("Paste")
                onClicked: link.pasteOver()
            }
            TextButton {
                height: bar.height - 12
                primary: true
                icon: "search"
                enabled: root.backend.downloaderMissing === "" && !root.backend.looking && link.text.trim() !== ""
                text: root.backend.looking ? qsTr("Looking...") : qsTr("Look it up")
                onClicked: root.look(link.text, "")
            }
        }
    }

    // The start.
    Column {
        id: start

        visible: !root.ready
        x: bar.x
        y: bar.y + bar.height + Tokens.padMedium
        width: bar.width
        spacing: Tokens.padMedium

        Rectangle {
            visible: root.copied !== "" && link.text.trim() !== root.copied && !root.backend.looking
            width: parent.width
            height: 44
            radius: Tokens.radiusCard
            color: Qt.alpha(Tokens.accentFill, 0.1)

            Icon {
                id: copiedIcon

                x: Tokens.padLarge
                anchors.verticalCenter: parent.verticalCenter
                width: 16
                height: 16
                name: "clipboard"
                color: Tokens.focus
            }
            Text {
                x: copiedIcon.x + copiedIcon.width + Tokens.padSmall
                width: use.x - x - Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("You copied %1").arg(root.copied.replace(/^https?:\/\/(www\.)?/, ""))
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: Tokens.text
                font.pointSize: Tokens.textBody
            }
            TextButton {
                id: use

                anchors.right: parent.right
                anchors.rightMargin: 7
                anchors.verticalCenter: parent.verticalCenter
                enabled: root.backend.downloaderMissing === ""
                text: qsTr("Use it")
                onClicked: {
                    link.text = root.copied;
                    root.look(root.copied, "");
                }
            }
        }
        Text {
            visible: text !== ""
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: root.backend.downloaderMissing !== "" ? qsTr("Not installed on this computer: %1").arg(root.backend.downloaderMissing) : root.found.problem ?? ""
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: Tokens.error
            font.pointSize: Tokens.textBody
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("YouTube, TikTok, Instagram, Facebook, X, Pinterest, Reddit and many more. You are responsible for what you save.")
            wrapMode: Text.Wrap
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
    }
    Row {
        id: signIn

        visible: !root.ready && browser.options.length > 1
        anchors.horizontalCenter: parent.horizontalCenter
        y: start.y + start.height + Tokens.padMedium
        height: visible ? implicitHeight : 0
        spacing: Tokens.padMedium

        Text {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, bar.width - browser.width - Tokens.padMedium)
            text: qsTr("For stories and what only you can see, use the sign-in of")
            elide: Text.ElideRight
            color: Tokens.text
            font.pointSize: Tokens.textBody
        }
        PickList {
            id: browser

            anchors.verticalCenter: parent.verticalCenter
            title: qsTr("Browser whose sign-in is used")
            options: [
                {
                    value: "",
                    label: qsTr("No browser")
                }
            ].concat(root.backend.browsers())
            current: Preferences.downloadBrowser
            onChosen: value => Preferences.downloadBrowser = value
        }
    }
    Flickable {
        visible: !root.ready && (root.backend.saved.length > 0 || root.busy)
        x: 3 * Tokens.padLarge
        y: signIn.y + signIn.height + Tokens.padLarge
        width: parent.width - 2 * x
        height: parent.height - y
        contentHeight: shelf.implicitHeight + 2 * Tokens.padLarge
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollThumb {}

        Column {
            id: shelf

            width: parent.width
            spacing: Tokens.padMedium

            Repeater {
                model: root.downloads.length

                JobRow {
                    required property int index

                    width: shelf.width
                    backend: root.backend
                    job: root.downloads[index] ?? ({})
                }
            }
            Item {
                visible: root.backend.saved.length > 0
                width: parent.width
                height: 32

                SectionHeader {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Saved here")
                }
                TextButton {
                    anchors.right: parent.right
                    icon: "folder"
                    text: qsTr("Open the folder")
                    onClicked: root.backend.openDownloads()
                }
            }
            Grid {
                id: cards

                width: parent.width
                columns: 4
                spacing: Tokens.padLarge

                Repeater {
                    model: root.backend.saved

                    Rectangle {
                        id: card

                        required property var modelData

                        width: (cards.width - (cards.columns - 1) * cards.spacing) / cards.columns
                        height: cover.height + about.implicitHeight + 2 * Tokens.padMedium
                        radius: Tokens.radiusCard
                        color: cardMouse.containsMouse ? Tokens.elevated : Tokens.surface
                        border.color: activeFocus ? Tokens.focus : Tokens.border
                        border.width: activeFocus ? Tokens.focusWidth : 1
                        activeFocusOnTab: true
                        Accessible.role: Accessible.Button
                        Accessible.name: qsTr("Open %1").arg(modelData.title)
                        Accessible.onPressAction: root.backend.openFile(modelData.path)
                        Keys.onReturnPressed: root.backend.openFile(modelData.path)
                        Keys.onSpacePressed: root.backend.openFile(modelData.path)

                        VideoCard {
                            id: cover

                            x: 1
                            y: 1
                            width: parent.width - 2
                            height: width * 0.49
                            picture: card.modelData.picture ?? ""
                            seconds: card.modelData.seconds ?? 0
                        }
                        Column {
                            id: about

                            x: Tokens.padMedium
                            y: cover.height + Tokens.padMedium
                            width: more.x - x - Tokens.space
                            spacing: 2

                            Text {
                                width: parent.width
                                text: card.modelData.title
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                color: Tokens.text
                                font.pointSize: Tokens.textBody
                                font.weight: Font.Medium
                            }
                            Text {
                                width: parent.width
                                text: card.modelData.details
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                color: Tokens.muted
                                font.pointSize: Tokens.textHint
                            }
                        }
                        MouseArea {
                            id: cardMouse

                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.backend.openFile(card.modelData.path)
                        }
                        UseInButton {
                            id: more

                            anchors.right: parent.right
                            anchors.rightMargin: Tokens.space
                            y: about.y
                            compact: true
                            path: card.modelData.path
                            kind: card.modelData.folder ? "folder" : root.backend.kindOf(path)
                        }
                    }
                }
            }
        }
    }

    // What was found.
    Item {
        id: page

        visible: root.ready
        y: bar.y + bar.height + Tokens.padMedium
        width: parent.width - side.width
        height: parent.height - y

        VideoCard {
            id: picture

            x: 2 * Tokens.padMedium
            y: 2 * Tokens.padMedium
            width: 272
            height: 153
            radius: Tokens.radiusCard
            picture: root.found.picture ?? ""
            seconds: root.found.seconds ?? 0
        }
        Column {
            x: picture.x + picture.width + Tokens.padLarge
            y: picture.y
            width: parent.width - x - 2 * Tokens.padMedium
            spacing: Tokens.space

            Text {
                width: parent.width
                text: root.found.title ?? ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
                color: Tokens.text
                font.pointSize: Tokens.textTitle - 2
                font.weight: Font.DemiBold
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            Text {
                width: parent.width
                text: [root.found.who, root.found.site].filter(part => part).join(", ")
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: Tokens.muted
                font.pointSize: Tokens.textBody
            }
        }
        Segmented {
            x: picture.x + picture.width + Tokens.padLarge
            y: picture.y + picture.height - height
            visible: !root.several
            options: root.kinds
            current: root.kind
            onChosen: value => root.wanted = value
        }
        Row {
            anchors.right: parent.right
            anchors.rightMargin: picture.x
            y: picture.y + picture.height - height
            spacing: Tokens.padSmall

            TextButton {
                visible: root.found.inList === true
                icon: "layers"
                text: qsTr("The whole playlist")
                onClicked: root.look(root.found.link, "list")
            }
            TextButton {
                visible: root.found.gallery === false && root.backend.picturesToo
                quiet: true
                icon: "image"
                text: qsTr("Pictures of the post")
                onClicked: root.look(root.found.link, "pictures")
            }
        }
        DownloadItems {
            visible: root.several
            x: picture.x
            y: picture.y + picture.height + Tokens.padLarge
            width: parent.width - 2 * x
            height: parent.height - y - 2 * Tokens.padMedium
            backend: root.backend
            onInside: address => {
                link.text = address;
                root.look(address, "");
            }
        }
        ListView {
            id: list

            visible: !root.several

            x: picture.x
            y: picture.y + picture.height + Tokens.padLarge
            width: parent.width - 2 * x
            height: foot.y - y - Tokens.padMedium
            clip: true
            spacing: Tokens.padSmall
            boundsBehavior: Flickable.StopAtBounds

            ScrollThumb {}

            model: root.rows
            Accessible.role: Accessible.List
            Accessible.name: qsTr("What to save")

            delegate: Rectangle {
                id: row

                required property var modelData
                required property int index
                readonly property bool checked: root.picked === index

                width: ListView.view.width
                height: 46
                radius: Tokens.radiusCard
                color: checked ? Qt.tint(Tokens.surface, Qt.alpha(Tokens.accentFill, 0.08)) : (rowMouse.containsMouse ? Tokens.elevated : Tokens.surface)
                border.color: checked || activeFocus ? Tokens.accentFill : Tokens.border
                border.width: activeFocus ? Tokens.focusWidth : 1
                activeFocusOnTab: true
                Accessible.role: Accessible.RadioButton
                Accessible.name: [modelData.name, modelData.kind, modelData.size].filter(part => part).join(", ")
                Accessible.checked: checked
                Accessible.onPressAction: root.picked = index
                Keys.onSpacePressed: root.picked = index
                Keys.onReturnPressed: root.save()

                Rectangle {
                    id: ring

                    x: Tokens.padMedium
                    anchors.verticalCenter: parent.verticalCenter
                    width: 16
                    height: 16
                    radius: 8
                    color: row.checked ? Tokens.accentFill : "transparent"
                    border.color: row.checked ? Tokens.accentFill : Tokens.muted

                    Rectangle {
                        visible: row.checked
                        anchors.centerIn: parent
                        width: 6
                        height: 6
                        radius: 3
                        color: Tokens.onAccent
                    }
                }
                Text {
                    id: name

                    x: ring.x + ring.width + Tokens.padMedium
                    width: Math.max(86, implicitWidth + Tokens.padMedium)
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.modelData.name
                    textFormat: Text.PlainText
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                    font.weight: Font.DemiBold
                }
                Text {
                    x: name.x + name.width
                    width: size.x - x - Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.modelData.kind
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Tokens.muted
                    font.pointSize: Tokens.textBody
                }
                Text {
                    id: size

                    anchors.right: parent.right
                    anchors.rightMargin: Tokens.padMedium
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.modelData.size ?? ""
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                }
                MouseArea {
                    id: rowMouse

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.picked = row.index
                }
            }
        }
        Column {
            id: foot

            visible: !root.several
            x: picture.x
            width: list.width
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 2 * Tokens.padMedium
            spacing: Tokens.padSmall

            Text {
                visible: text !== ""
                width: parent.width
                text: root.message
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: Tokens.error
                font.pointSize: Tokens.textBody
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
            Item {
                width: parent.width
                height: 44

                Row {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Tokens.padLarge

                    Row {
                        visible: root.found.subtitles === true && root.kind === "video"
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Tokens.padSmall

                        CheckBox {
                            anchors.verticalCenter: parent.verticalCenter
                            label: qsTr("Subtitles as well")
                            checked: root.subtitles
                            onToggled: value => root.subtitles = value
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Subtitles as well")
                            color: Tokens.text
                            font.pointSize: Tokens.textBody
                        }
                    }
                    TextButton {
                        anchors.verticalCenter: parent.verticalCenter
                        quiet: true
                        icon: "folder"
                        text: qsTr("Downloads")
                        label: qsTr("It is saved in Downloads. Open that folder")
                        onClicked: root.backend.openDownloads()
                    }
                }
                TextButton {
                    anchors.right: parent.right
                    height: parent.height
                    primary: true
                    enabled: root.choice !== null
                    icon: "download"
                    text: root.choice === null ? qsTr("Download") : root.choice.size ? qsTr("Download %1, %2").arg(root.choice.name).arg(root.choice.size) : qsTr("Download %1").arg(root.choice.name)
                    onClicked: root.save()
                }
            }
        }
    }
    Rectangle {
        id: side

        visible: root.ready
        anchors.right: parent.right
        y: page.y
        width: visible ? Math.max(300, Math.min(360, root.width * 0.31)) : 0
        height: page.height
        color: Tokens.side

        Rectangle {
            width: 1
            height: parent.height
            color: Tokens.border
        }
        Item {
            id: sideTop

            x: Tokens.padLarge
            y: 2 * Tokens.padMedium
            width: parent.width - 2 * x
            height: 32

            SectionHeader {
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Downloads")
            }
            TextButton {
                visible: root.busy || root.backend.saved.length > 0
                anchors.right: parent.right
                text: qsTr("Clear")
                label: qsTr("Clear the list. The files stay")
                onClicked: root.backend.clearDownloads()
            }
        }
        Flickable {
            x: sideTop.x
            y: sideTop.y + sideTop.height + Tokens.padSmall
            width: sideTop.width
            height: parent.height - y
            contentHeight: sideList.implicitHeight + Tokens.padLarge
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollThumb {}

            Column {
                id: sideList

                width: parent.width

                Text {
                    visible: !root.busy && root.backend.saved.length === 0
                    width: parent.width
                    text: qsTr("What you download is listed here.")
                    wrapMode: Text.Wrap
                    color: Tokens.muted
                    font.pointSize: Tokens.textBody
                }
                Repeater {
                    model: root.downloads.length

                    JobRow {
                        required property int index

                        width: sideList.width
                        backend: root.backend
                        job: root.downloads[index] ?? ({})
                    }
                }
                Repeater {
                    model: root.backend.saved

                    JobRow {
                        required property var modelData

                        width: sideList.width
                        backend: root.backend
                        job: modelData
                    }
                }
            }
        }
    }
}
