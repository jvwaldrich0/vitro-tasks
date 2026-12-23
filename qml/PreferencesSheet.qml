// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Todoist, the name and the files.
Sheet {
    id: sheet
    required property var app
    readonly property var todoist: app.todoist
    readonly property bool asks: !todoist.linked || todoist.state === "refused"
    property bool waiting: false
    property string problem
    glyph: "settings"
    light: true
    title: qsTr("Preferences")
    subtitle: "Vitro Tasks " + Qt.application.version
    onOpenChanged: { person.text = app.control.person; token.text = ""; problem = ""; }
    onAccepted: if (!asks) open = false
    function connectIt() {
        if (token.text.trim() === "" || waiting)
            return;
        problem = "";
        waiting = true;
        todoist.link(token.text);
    }
    Connections {
        target: sheet.todoist
        function onAnswered(ok, text) {
            sheet.waiting = false;
            sheet.problem = text;
            if (ok) {
                token.text = "";
                sheet.app.toast(qsTr("Todoist connected"), "cloud-done");
            }
        }
    }
    Card {
        width: parent.width
        title: "Todoist"
        Text {
            width: parent.width
            wrapMode: Text.Wrap
            lineHeight: 1.12
            text: sheet.todoist.linked && !sheet.asks ? (sheet.todoist.state === "locked" ? qsTr("The wallet of the system is closed. Open it and synchronize again.") : sheet.todoist.state === "offline" ? qsTr("Out of reach for now. What you change here goes there as soon as it answers.") : qsTr("Your tasks are the same here and in Todoist. Last look: %1.").arg(isNaN(sheet.todoist.last) ? "—" : sheet.todoist.last.toLocaleTimeString(Qt.locale(), Locale.ShortFormat)))
                : sheet.todoist.linked ? qsTr("Todoist no longer accepts the token. Paste a new one.") : qsTr("Optional. Your tasks from here go to Todoist and the ones from there come here. Without it, everything stays on this computer.")
            color: Theme.dim
            font.pixelSize: 12
        }
        TextBox { id: token; visible: sheet.asks; width: parent.width; label: qsTr("API token"); secret: true; onAccepted: sheet.connectIt() }
        Text { visible: sheet.problem !== ""; width: parent.width; wrapMode: Text.Wrap; text: sheet.problem; textFormat: Text.PlainText; color: Theme.danger; font.pixelSize: 12 }
        Flow {
            width: parent.width
            spacing: 8
            PillButton { visible: sheet.asks; primary: true; enabled: token.text.trim() !== "" && !sheet.waiting; text: sheet.waiting ? qsTr("Connecting…") : qsTr("Connect"); onClicked: sheet.connectIt() }
            PillButton { visible: sheet.asks; glyph: "open-in-new"; text: qsTr("Where is my token?"); onClicked: Qt.openUrlExternally("https://app.todoist.com/app/settings/integrations/developer") }
            PillButton { visible: !sheet.asks; glyph: "refresh"; enabled: !sheet.todoist.busy; text: qsTr("Synchronize"); onClicked: sheet.todoist.sync() }
            PillButton { visible: sheet.todoist.linked; glyph: "link-off"; text: qsTr("Disconnect"); onClicked: { sheet.open = false; sheet.app.disconnectIt(); } }
        }
    }
    TextBox { id: person; width: parent.width; label: qsTr("What to call you"); input.maximumLength: 40; onEdited: sheet.app.control.person = text; onAccepted: sheet.open = false }
    Card {
        width: parent.width
        title: qsTr("Your data")
        Text {
            width: parent.width
            wrapMode: Text.Wrap
            lineHeight: 1.12
            text: qsTr("A service of the system keeps your tasks on this computer, with or without this window, and makes a copy each day.")
            color: Theme.dim
            font.pixelSize: 12
        }
        Flow {
            width: parent.width
            spacing: 8
            PillButton { glyph: "upload"; text: qsTr("Export"); onClicked: { sheet.open = false; sheet.app.exportTasks(); } }
            PillButton { glyph: "download"; text: qsTr("Import"); onClicked: { sheet.open = false; sheet.app.importTasks(); } }
        }
    }
    buttons: PillButton { primary: !sheet.asks; text: qsTr("Done"); onClicked: sheet.open = false }
}
