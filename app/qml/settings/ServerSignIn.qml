// SPDX-License-Identifier: GPL-3.0-or-later
// Signing in to one MCP server in the browser (AI-190, ADR 0030). It first says where the browser
// goes, and opens it only with the second button.
import QtQuick
import Daylayer

Column {
    id: signing

    required property AiToolsBackend tools
    required property var server // One of AiToolsBackend.servers.
    readonly property var attempt: tools.signIn.id === server.id ? tools.signIn : ({})
    readonly property string step: attempt.step ?? ""
    readonly property bool runs: ["looking", "asking", "waiting"].includes(step)

    spacing: Tokens.padSmall

    Text {
        visible: text !== ""
        width: parent.width
        text: {
            switch (signing.step) {
            case "looking":
                return qsTr("Asking the server where to sign in…");
            case "asking":
                return [qsTr("Your browser will open %1. Sign in there only if that is who you expect for this server.").arg(signing.attempt.host), signing.attempt.others ? qsTr("Daylayer also contacts: %1.").arg(signing.attempt.others) : "", signing.attempt.scope ? qsTr("It asks for these rights: %1").arg(signing.attempt.scope) : ""].filter(line => line !== "").join("\n");
            case "waiting":
                return qsTr("Go on in the browser. Daylayer waits five minutes at most.");
            case "failed":
                return signing.attempt.problem;
            }
            return signing.server.signedIn ? qsTr("Signed in. The tokens are in the keyring and go only to this server and to who gave them.") : "";
        }
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        color: signing.step === "failed" ? Tokens.error : Tokens.muted
        font.pointSize: Tokens.textHint
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text
    }
    Row {
        spacing: Tokens.padSmall

        TextButton {
            visible: !signing.runs
            text: signing.server.signedIn ? qsTr("Sign in again") : qsTr("Sign in")
            label: qsTr("Sign in to %1 in the browser").arg(signing.server.name)
            onClicked: signing.tools.startSignIn(signing.server.id)
        }
        TextButton {
            visible: !signing.runs && signing.server.signedIn
            text: qsTr("Sign out")
            label: qsTr("Sign out of %1 and delete its tokens").arg(signing.server.name)
            onClicked: signing.tools.signOut(signing.server.id)
        }
        TextButton {
            visible: signing.step === "asking"
            primary: true
            text: qsTr("Open the browser")
            onClicked: signing.tools.agreeToSignIn()
        }
        TextButton {
            visible: signing.runs
            text: qsTr("Cancel")
            label: qsTr("Cancel the sign-in")
            onClicked: signing.tools.cancelSignIn()
        }
    }
}
