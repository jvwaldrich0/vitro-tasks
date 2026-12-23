// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// A task in a list, a column or My day.
Item {
    id: row
    required property var app
    required property var task
    property string place // its list
    property bool places: false // shown above the text
    property int subs: 0
    property int subsDone: 0
    property bool card: false // on its own glass
    property string plainDate // the day that the page already says: only the hour is left
    readonly property bool on: app.opened === task.id
    readonly property bool done: task.done || app.settling === task.id
    readonly property string when: plainDate !== "" && task.date === plainDate ? (task.time ? Say.hour(task.time) : "") : Say.when(task)
    readonly property bool more: when !== "" || subs > 0 || task.repeat !== "" || task.labels.length > 0 || task.notes !== ""
    implicitHeight: body.height + (card ? 24 : 20)
    opacity: app.dragged?.id === task.id ? 0.35 : 1
    activeFocusOnTab: true
    Accessible.role: Accessible.ListItem
    Accessible.name: task.text
    Accessible.onPressAction: app.open(task.id)
    Keys.onReturnPressed: app.open(task.id)
    Keys.onSpacePressed: app.toggle(task)
    Keys.onDeletePressed: app.drop(task)

    Rectangle {
        anchors.fill: parent
        radius: 13
        color: row.on ? Qt.alpha(Theme.accent, Theme.dark ? 0.22 : 0.14) : area.containsMouse ? Theme.hover : row.card ? Theme.row : "transparent"
        Behavior on color { ColorAnimation { duration: Theme.quick } }
        border.width: row.activeFocus ? 2 : row.card ? 1 : 0
        border.color: row.activeFocus ? Theme.accent : Theme.dark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0, 0, 0, 0.06)
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        property point from
        preventStealing: true
        onPressed: mouse => { from = Qt.point(mouse.x, mouse.y); }
        onPositionChanged: mouse => {
            if (!(pressedButtons & Qt.LeftButton))
                return;
            const at = mapToItem(null, mouse.x, mouse.y);
            if (row.app.dragged)
                row.app.dragTo(at);
            else if (Math.hypot(mouse.x - from.x, mouse.y - from.y) > 7 && !row.task.done)
                row.app.dragStart(row.task, at);
        }
        onReleased: if (row.app.dragged) row.app.dragEnd(true)
        onCanceled: row.app.dragEnd(false)
        onClicked: mouse => {
            if (mouse.button === Qt.RightButton)
                row.app.menu(row.task, mapToItem(null, mouse.x, mouse.y));
            else if (Math.hypot(mouse.x - from.x, mouse.y - from.y) <= 7)
                row.app.open(row.task.id);
        }
    }
    Check {
        id: check
        x: 13
        y: row.card ? 12 + (above.visible ? 17 : 0) : 10
        done: row.done
        priority: row.task.priority
        label: qsTr("Complete %1").arg(row.task.text)
        onToggled: row.app.toggle(row.task)
    }
    Column {
        id: body
        x: 42
        y: row.card ? 12 : 10
        width: parent.width - x - (tools.visible ? tools.width + 8 : 12)
        spacing: 3
        Text {
            id: above
            visible: row.places
            width: parent.width
            elide: Text.ElideRight
            text: row.place
            textFormat: Text.PlainText
            color: Theme.dim
            font.pixelSize: 11
        }
        Text {
            width: parent.width
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
            text: row.task.text
            textFormat: Text.PlainText
            color: row.done ? Theme.dim : Theme.text
            Behavior on color { ColorAnimation { duration: Theme.quick } }
            font.pixelSize: 14
            font.strikeout: row.done
        }
        Flow {
            visible: row.more && !row.task.done
            width: parent.width
            spacing: 9
            Row {
                visible: row.when !== "" || row.task.repeat !== ""
                spacing: 4
                readonly property color tint: Say.late(row.task) ? Theme.danger : Theme.dim
                Glyph { visible: row.task.repeat !== ""; anchors.verticalCenter: parent.verticalCenter; name: "repeat"; size: 13; color: parent.tint }
                Text { visible: text !== ""; text: row.when; color: parent.tint; font.pixelSize: 11 }
            }
            Row {
                visible: row.subs > 0
                spacing: 4
                Glyph { anchors.verticalCenter: parent.verticalCenter; name: "checklist"; size: 13; color: Theme.dim }
                Text { text: row.subsDone + "/" + row.subs; color: Theme.dim; font.pixelSize: 11; font.features: ({ "tnum": 1 }) }
            }
            Glyph { visible: row.task.notes !== ""; name: "subject"; size: 13; color: Theme.dim }
            Repeater {
                model: row.task.labels
                Text { required property string modelData; text: "@" + modelData; textFormat: Text.PlainText; color: Theme.accent; font.pixelSize: 11 }
            }
        }
    }
    Row {
        id: tools
        visible: opacity > 0
        opacity: area.containsMouse || hover.hovered ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.quick } }
        anchors { right: parent.right; rightMargin: 8 }
        y: row.card ? 10 : 6
        HoverHandler { id: hover }
        GlyphButton {
            activeFocusOnTab: false
            width: 26
            height: 26
            size: 16
            glyph: row.task.done ? "close" : "more-horiz"
            label: row.task.done ? qsTr("Clear") : qsTr("More")
            onClicked: row.task.done ? row.app.store.clearDone([row.task.id]) : row.app.menu(row.task, mapToItem(null, 0, height + 2))
        }
    }
}
