// SPDX-License-Identifier: GPL-3.0-or-later
// Web requests: the saved ones and those sent before on the left, the request and its answer on
// the right. A curl command pasted as the address fills in the whole request. Ctrl+Enter sends.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: page

    required property DevTools tools
    readonly property WebRequests backend: tools.requests
    property string id // Of the saved request that is shown.
    property string method: "GET"
    property string auth: "none"
    property bool follow: true
    property bool trusting: false
    property bool secretKnown: true // Whether the keyring gave what it has.
    property string removing // The saved request whose bin was pressed once.
    property string part: "headers" // Which part of the request is shown.
    property string side: "text" // Which part of the answer.
    readonly property var got: backend.answer
    readonly property bool sendsBody: !["GET", "HEAD"].includes(method)

    function request(): var {
        const list = [];
        for (let i = 0; i < headers.count; ++i) {
            const header = headers.get(i);
            if (header.name.trim() !== "" || header.value !== "")
                list.push({
                    name: header.name,
                    value: header.value,
                    on: header.on
                });
        }
        return {
            id: id,
            name: name.text,
            method: method,
            url: url.text,
            body: body.text,
            auth: auth,
            user: user.text,
            headers: list,
            follow: follow,
            trusting: trusting
        };
    }
    function show(from: var): void {
        id = from.id ?? "";
        removing = "";
        name.text = from.name ?? "";
        method = from.method ?? "GET";
        url.text = from.url ?? "";
        body.text = from.body ?? "";
        auth = from.auth ?? "none";
        user.text = from.user ?? "";
        follow = from.follow ?? true;
        trusting = from.trusting ?? false;
        secret.text = "";
        secretKnown = id === "" || auth === "none";
        headers.clear();
        for (const header of from.headers ?? [])
            headers.append({
                name: header.name,
                value: header.value,
                on: header.on ?? true
            });
        if (id !== "" && auth !== "none")
            backend.readSecret(id);
    }
    function send(): void {
        if (!backend.busy && url.text.trim() !== "")
            backend.send(request(), secret.text);
    }
    function save(): void {
        const kept = backend.save(request(), secret.text, secretKnown);
        id = kept.id;
        name.text = kept.name;
    }

    ListModel {
        id: headers
    }
    Connections {
        target: page.backend

        function onSecretRead(id: string, text: string): void {
            if (id !== page.id)
                return;
            page.secretKnown = true;
            if (secret.text === "")
                secret.text = text;
        }
    }
    Shortcut {
        enabled: page.visible
        sequences: ["Ctrl+Return", "Ctrl+Enter"]
        onActivated: page.send()
    }
    Shortcut {
        enabled: page.visible
        sequence: "Ctrl+S"
        onActivated: page.save()
    }

    component Entry: Rectangle {
        id: entry

        property string method
        property string words
        property bool current: false
        property bool removable: false
        property bool sure: false // The bin was pressed once.
        signal picked
        signal removed

        width: ListView.view.width
        height: 30 * Tokens.scale
        radius: Tokens.radiusControl
        color: current ? Tokens.selected : (over.hovered ? Tokens.elevated : "transparent")
        activeFocusOnTab: true
        border.color: Tokens.focus
        border.width: activeFocus ? Tokens.focusWidth : 0
        Accessible.role: Accessible.Button
        Accessible.name: method + " " + words
        Accessible.onPressAction: picked()
        Keys.onReturnPressed: picked()
        Keys.onSpacePressed: picked()

        HoverHandler {
            id: over
        }
        TapHandler {
            onTapped: entry.picked()
        }
        Text {
            id: verb

            x: Tokens.padSmall
            width: 46
            height: parent.height
            verticalAlignment: Text.AlignVCenter
            text: entry.method.slice(0, 6)
            color: Tokens.muted
            font.pointSize: Tokens.textHint - 1
            font.weight: Font.DemiBold
        }
        Text {
            x: verb.x + verb.width
            width: parent.width - x - (bin.visible ? bin.width : Tokens.padSmall)
            height: parent.height
            verticalAlignment: Text.AlignVCenter
            text: entry.words
            textFormat: Text.PlainText
            elide: Text.ElideMiddle
            color: Tokens.text
            font.pointSize: Tokens.textHint
        }
        IconButton {
            id: bin

            visible: entry.removable && (over.hovered || activeFocus)
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            icon: "trash"
            checked: entry.sure
            label: entry.sure ? qsTr("Press again to delete") : qsTr("Delete this request")
            onActivated: entry.removed()
        }
    }
    component Heading: Text {
        color: Tokens.muted
        font.pointSize: Tokens.textHint
        font.weight: Font.Medium
        Accessible.role: Accessible.Heading
        Accessible.name: text
    }

    Item {
        id: left

        width: 230
        height: parent.height

        TextButton {
            id: fresh

            icon: "plus"
            text: qsTr("New request")
            onClicked: {
                page.show({});
                url.startEditing();
            }
        }
        Heading {
            id: savedTitle

            y: fresh.height + Tokens.padMedium
            text: qsTr("Saved")
        }
        ListView {
            id: saved

            y: savedTitle.y + savedTitle.height + Tokens.space
            width: parent.width
            height: Math.min(Math.max(30, contentHeight), left.height * 0.5)
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollThumb {}

            model: page.backend.saved

            delegate: Entry {
                required property var modelData

                method: modelData.method
                words: modelData.name
                current: modelData.id === page.id
                removable: true
                sure: page.removing === modelData.id
                onPicked: page.show(modelData)
                onRemoved: {
                    if (!sure) {
                        page.removing = modelData.id;
                        return;
                    }
                    page.removing = "";
                    if (page.id === modelData.id)
                        page.id = "";
                    page.backend.remove(modelData.id);
                }
            }
            Text {
                visible: saved.count === 0
                text: qsTr("Ctrl+S saves a request")
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
        }
        Heading {
            id: sentTitle

            y: saved.y + saved.height + Tokens.padMedium
            text: qsTr("Sent since the start")
        }
        ListView {
            y: sentTitle.y + sentTitle.height + Tokens.space
            width: parent.width
            height: parent.height - y
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollThumb {}

            model: page.backend.sent

            delegate: Entry {
                required property var modelData

                method: modelData.method
                words: modelData.url
                onPicked: page.show(modelData)
            }
        }
    }

    Item {
        id: right

        x: left.width + Tokens.padLarge
        width: parent.width - x
        height: parent.height

        Row {
            id: line

            width: parent.width
            spacing: Tokens.padSmall

            PickList {
                id: verbs

                width: 100
                title: qsTr("Method")
                options: ["GET", "POST", "PUT", "PATCH", "DELETE", "HEAD", "OPTIONS"].map(verb => ({
                            value: verb,
                            label: verb
                        }))
                current: page.method
                onChosen: value => {
                    page.method = value;
                    if (page.sendsBody && value !== "DELETE" && value !== "OPTIONS")
                        page.part = "body";
                }
            }
            TextArea {
                id: url

                width: parent.width - verbs.width - go.width - keep.width - 3 * parent.spacing
                singleLine: true
                tabMoves: true
                label: qsTr("Address, or a curl command")
                onAccepted: page.send()
                onEdited: text => {
                    if (!/^\s*curl\s/.test(text))
                        return;
                    const found = page.backend.fromCurl(text);
                    if (found.request) {
                        page.show(found.request);
                        secret.text = found.secret;
                    }
                }
            }
            TextButton {
                id: go

                primary: true
                icon: page.backend.busy ? "stop" : "play"
                text: page.backend.busy ? qsTr("Stop") : qsTr("Send")
                onClicked: page.backend.busy ? page.backend.stop() : page.send()
            }
            TextButton {
                id: keep

                text: qsTr("Save")
                onClicked: page.save()
            }
        }
        Row {
            id: parts

            y: line.height + Tokens.padMedium
            spacing: Tokens.padSmall

            Segmented {
                options: [
                    {
                        value: "headers",
                        label: headers.count > 0 ? qsTr("Headers (%1)").arg(headers.count) : qsTr("Headers")
                    },
                    {
                        value: "body",
                        label: qsTr("Body")
                    },
                    {
                        value: "auth",
                        label: qsTr("Sign-in")
                    },
                    {
                        value: "values",
                        label: qsTr("Values")
                    },
                    {
                        value: "more",
                        label: qsTr("More")
                    }
                ]
                current: page.part
                onChosen: value => page.part = value
            }
            TextButton {
                visible: page.part === "body"
                text: qsTr("Set out JSON")
                onClicked: body.text = page.tools.tidied(body.text)
            }
            TextButton {
                visible: page.part === "headers"
                icon: "plus"
                text: qsTr("Header")
                onClicked: headers.append({
                    name: "",
                    value: "",
                    on: true
                })
            }
            TextButton {
                visible: page.part === "values"
                icon: "plus"
                text: qsTr("Value")
                onClicked: page.backend.values = page.backend.values.concat([
                    {
                        name: "",
                        value: ""
                    }
                ])
            }
        }
        Item {
            id: form

            y: parts.y + parts.height + Tokens.padSmall
            width: parent.width
            height: Math.round((right.height - y) * 0.36)

            TextArea {
                id: body

                visible: page.part === "body"
                anchors.fill: parent
                monospace: true
                label: qsTr("What to send, such as {\"name\": \"value\"}")
            }
            ListView {
                visible: page.part === "headers"
                anchors.fill: parent
                clip: true
                spacing: Tokens.space
                boundsBehavior: Flickable.StopAtBounds

                ScrollThumb {}

                model: headers

                delegate: Row {
                    id: header

                    required property int index
                    required property string name
                    required property string value
                    required property bool on

                    width: ListView.view.width
                    spacing: Tokens.space

                    Toggle {
                        id: onOff

                        anchors.verticalCenter: parent.verticalCenter
                        label: qsTr("Send this header")
                        checked: header.on
                        onToggled: headers.setProperty(header.index, "on", !header.on)
                    }
                    TextArea {
                        width: (header.width - onOff.width - drop.width - 3 * Tokens.space) * 0.4
                        singleLine: true
                        tabMoves: true
                        label: qsTr("Name")
                        Component.onCompleted: text = header.name
                        onEdited: text => headers.setProperty(header.index, "name", text)
                    }
                    TextArea {
                        width: (header.width - onOff.width - drop.width - 3 * Tokens.space) * 0.6
                        singleLine: true
                        tabMoves: true
                        label: qsTr("Value")
                        Component.onCompleted: text = header.value
                        onEdited: text => headers.setProperty(header.index, "value", text)
                    }
                    IconButton {
                        id: drop

                        icon: "trash"
                        label: qsTr("Remove this header")
                        onActivated: headers.remove(header.index)
                    }
                }
                Text {
                    visible: headers.count === 0
                    text: qsTr("None. JSON gets its Content-Type by itself.")
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
            }
            Column {
                visible: page.part === "auth"
                width: Math.min(520, parent.width)
                spacing: Tokens.padSmall

                Segmented {
                    options: [
                        {
                            value: "none",
                            label: qsTr("None")
                        },
                        {
                            value: "bearer",
                            label: qsTr("Bearer token")
                        },
                        {
                            value: "basic",
                            label: qsTr("User and password")
                        }
                    ]
                    current: page.auth
                    onChosen: value => page.auth = value
                }
                TextArea {
                    id: user

                    visible: page.auth === "basic"
                    width: parent.width
                    singleLine: true
                    tabMoves: true
                    label: qsTr("User")
                }
                PassphraseField {
                    id: secret

                    visible: page.auth !== "none"
                    width: parent.width
                    label: page.auth === "bearer" ? qsTr("Token") : qsTr("Password")
                    onAccepted: page.send()
                }
                Text {
                    visible: page.auth !== "none"
                    width: parent.width
                    text: qsTr("Saved with the request in your desktop's keyring, not in the file with the requests.")
                    color: Tokens.muted
                    wrapMode: Text.Wrap
                    font.pointSize: Tokens.textHint
                }
            }
            ListView {
                id: values

                visible: page.part === "values"
                anchors.fill: parent
                clip: true
                spacing: Tokens.space
                boundsBehavior: Flickable.StopAtBounds

                ScrollThumb {}

                model: page.backend.values.length

                function put(index: int, key: string, text: string): void {
                    const list = page.backend.values.map(one => Object.assign({}, one));
                    list[index][key] = text;
                    page.backend.values = list;
                }

                delegate: Row {
                    id: value

                    required property int index

                    width: ListView.view.width
                    spacing: Tokens.space

                    TextArea {
                        width: (value.width - away.width - 2 * Tokens.space) * 0.35
                        singleLine: true
                        tabMoves: true
                        label: qsTr("Name")
                        Component.onCompleted: text = page.backend.values[value.index].name
                        onEdited: text => values.put(value.index, "name", text)
                    }
                    TextArea {
                        width: (value.width - away.width - 2 * Tokens.space) * 0.65
                        singleLine: true
                        tabMoves: true
                        label: qsTr("Value")
                        Component.onCompleted: text = page.backend.values[value.index].value
                        onEdited: text => values.put(value.index, "value", text)
                    }
                    IconButton {
                        id: away

                        icon: "trash"
                        label: qsTr("Remove this value")
                        onActivated: {
                            const list = page.backend.values.filter((one, index) => index !== value.index);
                            // All rows anew, as they read their value only once.
                            page.backend.values = [];
                            page.backend.values = list;
                        }
                    }
                }
                footer: Text {
                    width: ListView.view.width
                    text: qsTr("Write {{name}} anywhere in a request to put the value there. They are in a file that only you can read, not in the keyring: no passwords here.")
                    color: Tokens.muted
                    wrapMode: Text.Wrap
                    font.pointSize: Tokens.textHint
                }
            }
            Column {
                visible: page.part === "more"
                width: Math.min(620, parent.width)
                spacing: Tokens.padSmall

                TextArea {
                    id: name

                    width: parent.width
                    singleLine: true
                    tabMoves: true
                    label: qsTr("Name of the request")
                }
                SettingRow {
                    width: parent.width
                    title: qsTr("Follow redirects")
                    description: qsTr("With headers or a sign-in only on the same server, so that no other gets them")

                    Toggle {
                        label: qsTr("Follow redirects")
                        checked: page.follow
                        onToggled: page.follow = !page.follow
                    }
                }
                SettingRow {
                    width: parent.width
                    title: qsTr("Do not check the certificate")
                    description: qsTr("For a server of your own with a certificate it made itself. Anyone in between could read along.")

                    Toggle {
                        label: qsTr("Do not check the certificate")
                        checked: page.trusting
                        onToggled: page.trusting = !page.trusting
                    }
                }
                TextButton {
                    icon: "duplicate"
                    text: qsTr("Copy as curl, without the token")
                    onClicked: page.backend.copyAsCurl(page.request())
                }
            }
        }

        Row {
            id: state

            y: form.y + form.height + Tokens.padMedium
            height: 32
            spacing: Tokens.padMedium

            Segmented {
                visible: page.got.status !== undefined
                options: [
                    {
                        value: "text",
                        label: qsTr("Answer")
                    },
                    {
                        value: "headers",
                        label: qsTr("Its headers")
                    }
                ]
                current: page.side
                onChosen: value => page.side = value
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: page.backend.busy ? qsTr("Waiting…") : (page.backend.problem !== "" ? page.backend.problem : (page.got.status !== undefined ? page.got.status + " " + page.got.reason : ""))
                textFormat: Text.PlainText
                color: !page.backend.busy && (page.backend.problem !== "" || page.got.good === false) ? Tokens.error : Tokens.text
                font.pointSize: Tokens.textBody
                font.weight: Font.DemiBold
                Accessible.role: Accessible.StatusBar
                Accessible.name: text
            }
            Text {
                visible: page.got.status !== undefined
                anchors.verticalCenter: parent.verticalCenter
                text: visible ? qsTr("%1 ms · %2").arg(page.got.took).arg(page.got.size) + (page.got.cut ? qsTr(" · only the beginning is shown") : "") : ""
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
        }
        Row {
            visible: page.got.status !== undefined
            anchors.right: parent.right
            y: state.y
            spacing: Tokens.space

            IconButton {
                icon: "duplicate"
                label: qsTr("Copy the answer")
                onActivated: page.tools.copy(answer.text)
            }
            IconButton {
                icon: "download"
                label: qsTr("Save the answer")
                onActivated: page.backend.saveBody()
            }
        }
        TextArea {
            id: answer

            y: state.y + state.height + Tokens.padSmall
            width: parent.width
            height: parent.height - y
            monospace: true
            label: qsTr("Answer")
            text: page.side === "text" ? (page.got.text ?? "") : (page.got.headers ?? []).map(header => header.name + ": " + header.value).join("\n")
        }
    }
}
