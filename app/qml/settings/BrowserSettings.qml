// SPDX-License-Identifier: GPL-3.0-or-later
// The Browser feature's settings (CMD-185): which browsers may start Daylayer, how to load the
// extension, what each part may see, and websites that rest in focus time.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property BrowserBackend backend
    property string problem
    property string badSite // Typed for the AI's list, but no website.
    property string tested // What the last test said.
    readonly property var linked: backend.browsers.filter(browser => browser.linked).map(browser => browser.name)
    property bool steps: linked.length === 0 // Folded once a browser is connected.

    spacing: Tokens.padMedium

    Connections {
        function onTested(ok: bool, message: string): void {
            page.tested = message;
        }
        function onChanged(): void {
            page.tested = "";
        }

        target: page.backend
    }

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Browser extension")
                description: page.tested !== "" ? page.tested : page.linked.length > 0 ? qsTr("Connected to %1.").arg(page.linked.join(", ")) : page.backend.old ? qsTr("The extension in the browser does not fit this Daylayer. Load it again.") : qsTr("No browser is connected. The two steps below set it up.")

                Row {
                    spacing: Tokens.padMedium

                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 10
                        height: 10
                        radius: 5
                        color: page.linked.length > 0 ? "#34C759" : page.backend.old ? Tokens.error : Tokens.muted
                        Accessible.role: Accessible.Indicator
                        Accessible.name: page.linked.length > 0 ? qsTr("Connected") : qsTr("Not connected")
                    }
                    TextButton {
                        text: qsTr("Test")
                        label: qsTr("Test the connection to the browser")
                        onClicked: {
                            page.tested = qsTr("Asking the browser…");
                            page.backend.test();
                        }
                    }
                }
            }
            TextButton {
                visible: page.linked.length > 0
                quiet: true
                text: page.steps ? qsTr("Hide the steps") : qsTr("Connect another browser, or disconnect one")
                onClicked: page.steps = !page.steps
            }
        }
    }

    SectionHeader {
        visible: page.steps
        text: qsTr("1. Let the browser start Daylayer")
    }
    Card {
        visible: page.steps
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Repeater {
                model: page.backend.browsers

                SettingRow {
                    id: browser

                    required property var modelData

                    title: modelData.name
                    description: {
                        if (modelData.linked)
                            return qsTr("Connected now.");
                        if (modelData.confined && modelData.id !== "firefox")
                            return qsTr("Only its Flatpak or Snap was found. Those keep a browser apart from the computer's programs, so it most likely cannot reach Daylayer. Use the browser's own package instead.");
                        if (modelData.allowed)
                            return modelData.confined ? qsTr("Allowed. This is a Flatpak or Snap: it may ask you once more, or not let the extension reach Daylayer.") : qsTr("Allowed. Load the extension below, or start the browser again.");
                        return qsTr("Connect writes one small file, %1. Disconnect removes it.").arg(modelData.path);
                    }

                    TextButton {
                        visible: browser.modelData.allowed || !browser.modelData.confined || browser.modelData.id === "firefox"
                        text: browser.modelData.allowed ? qsTr("Disconnect") : qsTr("Connect")
                        label: browser.modelData.allowed ? qsTr("Disconnect %1").arg(browser.modelData.name) : qsTr("Connect %1").arg(browser.modelData.name)
                        onClicked: page.problem = browser.modelData.allowed ? page.backend.forbid(browser.modelData.id) : page.backend.allow(browser.modelData.id)
                    }
                }
            }
            Text {
                visible: page.backend.browsers.length === 0
                width: parent.width
                text: qsTr("No browser was found. Daylayer knows Chrome, Chromium, Edge, Brave, Vivaldi and Firefox.")
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textBody
            }
            Text {
                visible: text !== ""
                width: parent.width
                text: page.problem !== "" ? page.problem : (page.backend.old ? qsTr("The extension in a browser does not fit this Daylayer. Load it again as below.") : "")
                textFormat: Text.PlainText
                color: Tokens.error
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textBody
            }
        }
    }

    SectionHeader {
        visible: page.steps
        text: qsTr("2. Load the extension")
    }
    Card {
        visible: page.steps
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("The extension's folder")
                description: page.backend.folder !== "" ? page.backend.folder : qsTr("It is not installed with this Daylayer. It is in extensions/browser of the source code.")

                Row {
                    visible: page.backend.folder !== ""
                    spacing: Tokens.padSmall

                    TextButton {
                        text: qsTr("Open")
                        label: qsTr("Open the extension's folder")
                        onClicked: page.backend.openFolder()
                    }
                    TextButton {
                        text: qsTr("Copy the path")
                        onClicked: page.backend.copy(page.backend.folder)
                    }
                }
            }
            SettingRow {
                title: qsTr("Chrome, Chromium, Edge, Brave and Vivaldi")
                description: qsTr("Open chrome://extensions, turn on Developer mode, press Load unpacked and choose the folder.")

                TextButton {
                    text: qsTr("Copy the address")
                    label: qsTr("Copy the address chrome://extensions")
                    onClicked: page.backend.copy("chrome://extensions")
                }
            }
            SettingRow {
                title: qsTr("Firefox")
                description: qsTr("Open about:debugging#/runtime/this-firefox, press Load Temporary Add-on and choose manifest.json in the folder. Firefox forgets it when it closes, as it keeps only extensions that Mozilla has signed.")

                TextButton {
                    text: qsTr("Copy the address")
                    label: qsTr("Copy the address about:debugging")
                    onClicked: page.backend.copy("about:debugging#/runtime/this-firefox")
                }
            }
            Text {
                width: parent.width
                text: qsTr("It is in no browser store yet, so the browser does not update it: after an update of Daylayer, load it again. Private windows are left out, always.")
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
        }
    }

    SectionHeader {
        text: qsTr("What Daylayer may see")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Open tabs")
                description: qsTr("Titles and addresses, each time you open the page Open tabs or make a quick link from a tab. They are not kept.")

                Toggle {
                    checked: Preferences.browserTabs
                    label: qsTr("Open tabs")
                    onToggled: value => Preferences.browserTabs = value
                }
            }
            SettingRow {
                title: qsTr("Pages for the AI")
                description: qsTr("The text of one page, only when you ask about it. It goes to the AI you chose with your question. For asking from the palette, press the extension's button once and allow it there.")

                Toggle {
                    checked: Preferences.browserPages
                    label: qsTr("Pages for the AI")
                    onToggled: value => Preferences.browserPages = value
                }
            }
            SettingRow {
                title: qsTr("Dictation style by website")
                description: qsTr("The address of the tab in front, when you start to dictate into a browser. Then a line such as mail.google.com: polite works under Dictation, styles. Needs the GNOME extension and rewriting by an AI, which gets the style and not the address.")

                Toggle {
                    checked: Preferences.browserDictation
                    label: qsTr("Dictation style by website")
                    onToggled: value => Preferences.browserDictation = value
                }
            }
        }
    }

    SectionHeader {
        text: qsTr("Websites the AI may not read")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Text {
                width: parent.width
                text: qsTr("Pages of these websites never go to an AI, not even when you ask about them. bank.example also means login.bank.example.")
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
            LineList {
                width: parent.width
                label: qsTr("Websites the AI may not read")
                hint: qsTr("A website, such as bank.example, then Enter")
                text: Preferences.browserPrivateSites
                onEdited: text => {
                    // One word is no website, and would protect nothing.
                    page.badSite = text.split("\n").find(line => line !== "" && !/\S\.\S|^localhost/.test(line)) ?? "";
                    if (page.badSite === "")
                        Preferences.browserPrivateSites = text;
                }
            }
            Text {
                visible: page.badSite !== ""
                width: parent.width
                text: qsTr("“%1” is no website. Type it as bank.example.").arg(page.badSite)
                textFormat: Text.PlainText
                color: Tokens.error
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
        }
    }

    SectionHeader {
        text: qsTr("Websites in focus time")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Websites that rest")
                description: qsTr("The browser shows a calm page in their place until the round is over, and in tabs that had them open. Breaks and pauses are free. The browser does this itself. Daylayer learns of a site only when you open it for a moment from that page.")

                PickList {
                    title: qsTr("Websites that rest")
                    options: [
                        {
                            value: "off",
                            label: qsTr("None")
                        },
                        {
                            value: "block",
                            label: qsTr("These")
                        },
                        {
                            value: "allow",
                            label: qsTr("All but these")
                        }
                    ]
                    current: Preferences.browserSiteMode
                    onChosen: value => Preferences.browserSiteMode = value
                }
            }
            TextArea {
                visible: Preferences.browserSiteMode !== "off"
                width: parent.width
                implicitHeight: 110
                label: qsTr("One website per line, such as youtube.com")
                text: Preferences.browserSites
                onEdited: text => Preferences.browserSites = text
            }
            Text {
                visible: Preferences.browserSiteMode !== "off"
                width: parent.width
                text: qsTr("A line stands for the whole site and its parts: youtube.com also means m.youtube.com. With an empty list nothing rests. You can open a site for some minutes after a wait of ten seconds; how long, or never, is under Everyday tools, “Snooze a blocked app for”. Private windows and browsers without the extension are not covered.")
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
        }
    }
}
