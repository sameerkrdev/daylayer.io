// SPDX-License-Identifier: GPL-3.0-or-later
// Settings window: a left navigation with Dashboard, General and one page per module (the
// pages are files next to this one; SettingsModules lists the modules).
// Preferences are read and written through the Preferences singleton; `backend` does what QML
// cannot (desktop shortcuts, folder chooser, run at login).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property SettingsBackend backend
    property string page: "dashboard"
    property string extension: "" // On the Extensions page: the one whose detail page shows.
    property string message: ""

    function pageTitle(name) {
        if (name === "dashboard")
            return qsTr("Dashboard");
        if (name === "general")
            return qsTr("General");
        if (name === "shortcuts")
            return qsTr("Shortcuts");
        if (name === "extensions")
            return root.extension !== "" ? ExtensionCatalog.find(root.extension).name : qsTr("Extensions");
        const module = SettingsModules.find(name);
        return module ? module.name : "";
    }

    title: qsTr("Daylayer Settings")
    width: 1040
    height: 700
    minimumWidth: 760
    minimumHeight: 480
    color: Tokens.canvas
    // The recording toolbar, in another process, changes some of them.
    onActiveChanged: if (active)
        Preferences.reload()
    onPageChanged: extension = ""
    onExtensionChanged: flick.contentY = 0

    Connections {
        function onFolderChosen(key: string, path: string) {
            Preferences[key] = path;
        }
        function onFailed(text: string) {
            root.message = text;
        }

        target: root.backend
    }

    // Navigation.
    Rectangle {
        id: nav

        width: 248
        height: parent.height
        color: Tokens.side

        Rectangle {
            anchors.right: parent.right
            width: 1
            height: parent.height
            color: Tokens.border
        }

        Column {
            anchors.fill: parent
            anchors.margins: Tokens.padSmall
            spacing: 3

            Row {
                height: 60
                leftPadding: Tokens.padSmall
                spacing: Tokens.padMedium

                Logo {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 36
                    height: 36
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Daylayer")
                    color: Tokens.text
                    font.pointSize: 14
                    font.weight: Font.Bold
                }
            }
            NavItem {
                icon: "grid"
                label: qsTr("Dashboard")
                current: root.page === "dashboard"
                onSelected: root.page = "dashboard"
            }
            NavItem {
                icon: "sliders"
                label: qsTr("General")
                current: root.page === "general"
                onSelected: root.page = "general"
            }
            NavItem {
                icon: "layers"
                label: qsTr("Extensions")
                current: root.page === "extensions"
                onSelected: {
                    root.page = "extensions";
                    root.extension = "";
                }
            }
            NavItem {
                icon: "keyboard"
                label: qsTr("Shortcuts")
                current: root.page === "shortcuts"
                onSelected: root.page = "shortcuts"
            }
            Divider {}
            Repeater {
                model: SettingsModules.all

                NavItem {
                    required property var modelData

                    icon: modelData.icon
                    label: modelData.name
                    dimmed: modelData.setting !== "" && !Preferences[modelData.setting]
                    current: root.page === modelData.page
                    onSelected: root.page = modelData.page
                }
            }
        }
    }

    // Page content.
    Flickable {
        id: flick

        x: nav.width
        width: parent.width - nav.width
        height: parent.height
        contentHeight: pageColumn.implicitHeight + 2 * Tokens.padLarge * 2
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: pageColumn

            x: Tokens.padLarge * 2
            y: Tokens.padLarge * 2
            width: Math.min(flick.width - 4 * Tokens.padLarge, 900)
            spacing: Tokens.padMedium

            Text {
                text: root.pageTitle(root.page)
                color: Tokens.text
                font.pointSize: 22
                font.bold: true
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }

            Rectangle {
                visible: root.message !== ""
                width: parent.width
                height: messageText.implicitHeight + 2 * Tokens.padMedium
                radius: Tokens.radiusControl
                color: "transparent"
                border.color: Tokens.error

                Text {
                    id: messageText

                    anchors.fill: parent
                    anchors.margins: Tokens.padMedium
                    text: root.message
                    color: Tokens.error
                    wrapMode: Text.WordWrap
                    font.pointSize: Tokens.textBody
                }
            }

            Loader {
                width: parent.width
                sourceComponent: ({
                        dashboard: dashboardPage,
                        general: generalPage,
                        shortcuts: shortcutsPage,
                        extensions: root.extension !== "" ? extensionDetail : extensionsPage,
                        palette: palettePage,
                        screenshot: screenshotPage,
                        recording: recordingPage
                    })[root.page]
            }
        }
    }

    // Scroll position, as the window has no scroll bar of its own.
    Rectangle {
        visible: flick.visibleArea.heightRatio < 1
        x: parent.width - 6
        y: flick.visibleArea.yPosition * flick.height
        width: 4
        height: flick.visibleArea.heightRatio * flick.height
        radius: 2
        color: Tokens.muted
        opacity: 0.6
    }

    Component {
        id: dashboardPage

        DashboardPage {
            backend: root.backend
            onOpened: name => root.page = name
        }
    }
    Component {
        id: generalPage

        GeneralPage {
            backend: root.backend
        }
    }
    Component {
        id: extensionsPage

        ExtensionsPage {
            onOpened: id => root.extension = id
        }
    }
    Component {
        id: extensionDetail

        ExtensionDetail {
            entry: ExtensionCatalog.find(root.extension)
            backend: root.backend
            settingsPage: ({
                    screenshot: screenshotPage,
                    recording: recordingPage
                })[entry.page] ?? null
            onBack: root.extension = ""
            onPageWanted: name => root.page = name
        }
    }
    Component {
        id: shortcutsPage

        ShortcutsPage {
            backend: root.backend
        }
    }
    Component {
        id: palettePage

        PalettePage {
            backend: root.backend
        }
    }
    Component {
        id: screenshotPage

        ScreenshotPage {
            backend: root.backend
        }
    }
    Component {
        id: recordingPage

        RecordingPage {
            backend: root.backend
        }
    }
}
