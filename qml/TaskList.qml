// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The tasks of a page under the names of their groups.
ListView {
    id: list
    required property var app
    property alias kind: rows.kind
    property alias key: rows.key
    property alias rows: rows
    property bool cards: false
    property bool places: false
    property bool groups: true
    property string plainDate // the day that the page already says
    acceptedButtons: Qt.NoButton // else a click while it still moves would only stop it
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    spacing: cards ? 8 : 2
    model: View { id: rows; store: list.app.store }
    section.property: groups ? "group" : ""
    section.delegate: Item {
        id: head
        required property string section
        width: list.width
        height: 34
        // a task dropped on a name takes its day
        DropArea {
            anchors.fill: parent
            enabled: head.section !== "done" && head.section !== "overdue" && list.kind === "all"
            onDropped: list.app.moveTo(({ today: Say.ahead(0), tomorrow: Say.ahead(1), upcoming: Say.ahead(7), someday: "" })[head.section])
            Rectangle { visible: parent.containsDrag; anchors.fill: parent; radius: 10; color: Qt.alpha(Theme.accent, 0.2); border.color: Theme.accent }
        }
        Text { x: 12; anchors.verticalCenter: parent.verticalCenter; text: Say.group(head.section); color: head.section === "overdue" ? Theme.danger : Theme.dim; font.pixelSize: 12; font.weight: Font.DemiBold }
        PillButton {
            visible: head.section === "done"
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            height: 24
            text: qsTr("Clear completed")
            onClicked: list.app.store.clearDone(rows.doneIds)
        }
    }
    delegate: TaskRow {
        required place
        required subs
        required subsDone
        places: list.places
        width: list.width
        app: list.app
        card: list.cards
        plainDate: list.plainDate
    }
    // when the page itself changes it is the page that moves
    add: Transition { enabled: !list.app.turning; NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.calm } NumberAnimation { property: "scale"; from: 0.97; to: 1; duration: Theme.calm; easing.type: Easing.OutCubic } }
    remove: Transition { enabled: !list.app.turning; NumberAnimation { property: "opacity"; to: 0; duration: Theme.quick } }
    displaced: Transition { enabled: !list.app.turning; NumberAnimation { property: "y"; duration: Theme.calm; easing.type: Easing.OutCubic } NumberAnimation { properties: "opacity,scale"; to: 1; duration: Theme.quick } }
    move: Transition { enabled: !list.app.turning; NumberAnimation { property: "y"; duration: Theme.calm; easing.type: Easing.OutCubic } }
    Thumb { list: list }
}
