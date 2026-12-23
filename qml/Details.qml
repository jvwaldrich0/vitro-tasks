// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The open task: text, date, list, labels, notes and subtasks.
Rectangle {
    id: panel
    required property var app
    readonly property var store: app.store
    property var task: null
    property var subs: []
    property string shownId
    radius: 18
    color: Theme.dark ? Qt.rgba(1, 1, 1, 0.045) : Qt.rgba(1, 1, 1, 0.6)
    border.color: Theme.dark ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.07)

    function follow() {
        const id = app.opened;
        if (id !== shownId)
            commit();
        if (!id) { // what was there stays while the panel leaves
            shownId = "";
            return;
        }
        const now = store.task(id);
        if (!now)
            return app.open("");
        const fresh = id !== shownId;
        shownId = id;
        task = now;
        subs = store.subtasks(id);
        if (task && (fresh || !title.input.activeFocus))
            title.text = task.text;
        if (task && (fresh || !notes.input.activeFocus))
            notes.text = task.notes;
        if (fresh) {
            flick.contentY = 0;
            sub.text = "";
            come.restart();
        }
    }
    function commit() { // what was typed and not kept yet
        if (shownId === "" || !task)
            return;
        typing.stop();
        store.edit(shownId, { text: title.text, notes: notes.text });
    }
    function edit(fields) { store.edit(shownId, fields); }
    Component.onCompleted: follow()
    Connections { target: panel.app; function onOpenedChanged() { panel.follow(); } }
    Connections { target: panel.store; function onChanged() { panel.follow(); } }
    NumberAnimation { id: come; target: flick; property: "opacity"; from: 0.2; to: 1; duration: Theme.calm }
    Timer { id: typing; interval: 700; onTriggered: panel.commit() }
    MouseArea { anchors.fill: parent; onPressed: panel.forceActiveFocus() }
    Keys.onEscapePressed: app.open("")

    Text {
        anchors { left: parent.left; leftMargin: 18; right: head.left; rightMargin: 8; verticalCenter: head.verticalCenter }
        elide: Text.ElideRight
        text: !panel.task ? "" : panel.task.parent ? (panel.store.task(panel.task.parent)?.text ?? "") : panel.app.list(panel.task.project).name
        textFormat: Text.PlainText
        color: Theme.dim
        font.pixelSize: 12
        MouseArea { anchors.fill: parent; enabled: !!panel.task?.parent; cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor; onClicked: panel.app.open(panel.task.parent) }
    }
    Row {
        id: head
        anchors { right: parent.right; rightMargin: 10; top: parent.top; topMargin: 10 }
        spacing: 4
        PillButton { height: 28; glyph: panel.task?.done ? "refresh" : "check"; text: panel.task?.done ? qsTr("Reopen") : qsTr("Complete"); onClicked: { panel.commit(); panel.app.toggle(panel.task); } }
        GlyphButton { glyph: "delete"; label: qsTr("Delete"); onClicked: panel.app.drop(panel.task) }
        GlyphButton { glyph: "close"; label: qsTr("Close"); onClicked: panel.app.open("") }
    }
    Flickable {
        id: flick
        acceptedButtons: Qt.NoButton
        anchors { fill: parent; topMargin: 48; bottomMargin: 12; leftMargin: 10; rightMargin: 10 }
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentHeight: all.height + 10
        Column {
            id: all
            width: flick.width
            spacing: 12
            TextArea {
                id: title
                width: parent.width
                bare: true
                big: true
                most: 200
                hint: qsTr("What has to be done")
                onAccepted: { panel.commit(); panel.forceActiveFocus(); }
                input.onTextChanged: if (input.activeFocus) typing.restart()
                input.onActiveFocusChanged: if (!input.activeFocus) panel.commit()
            }
            Flow {
                x: 8
                width: parent.width - 16
                spacing: 6
                visible: panel.task !== null
                Chip {
                    readonly property bool late: panel.task ? Say.late(panel.task) : false
                    glyph: "event"
                    set: !!panel.task?.date
                    tint: late ? Theme.danger : Theme.accent
                    text: set ? Say.when(panel.task) : qsTr("Date and time")
                    removable: set
                    onRemoved: panel.edit({ date: "" })
                    onClicked: panel.app.pickDate(panel.task, chosen => panel.edit(chosen))
                }
                Chip {
                    visible: !!panel.task?.repeat
                    glyph: "repeat"
                    set: true
                    tint: Theme.accent
                    text: Say.repeat(panel.task?.repeat ?? "", panel.store.rule(panel.task?.repeat ?? ""))
                    removable: true
                    onRemoved: panel.edit({ repeat: "" })
                    onClicked: panel.app.pickDate(panel.task, chosen => panel.edit(chosen))
                }
                Chip {
                    readonly property var list: panel.app.list(panel.task?.project ?? "inbox")
                    glyph: "inbox"
                    set: list.id !== "inbox"
                    tint: list.tint
                    text: list.name
                    onClicked: panel.app.pickList(list.id, mapToItem(null, 0, height + 4), id => panel.edit({ project: id }))
                }
                Chip {
                    readonly property int level: panel.task?.priority ?? 1
                    glyph: "flag"
                    set: level > 1
                    tint: Say.flag(level)
                    text: set ? Say.priority(level) : qsTr("Priority")
                    onClicked: panel.app.pickPriority(level, mapToItem(null, 0, height + 4), value => panel.edit({ priority: value }))
                }
                Repeater {
                    model: panel.task?.labels ?? []
                    Chip { required property string modelData; set: true; tint: Theme.accent; text: "@" + modelData; removable: true; onRemoved: panel.edit({ labels: panel.task.labels.filter(l => l !== modelData) }); onClicked: panel.app.go("label", modelData) }
                }
                Chip { glyph: "label"; text: qsTr("Label"); onClicked: panel.app.pickLabel(panel.task, mapToItem(null, 0, height + 4)) }
            }
            Text { x: 10; topPadding: 6; text: qsTr("Notes"); color: Theme.dim; font.pixelSize: 11; font.weight: Font.DemiBold }
            TextArea {
                id: notes
                width: parent.width
                least: 74
                most: 260
                radius: 14
                enterSends: false
                hint: qsTr("Add notes here")
                input.onTextChanged: if (input.activeFocus) typing.restart()
                input.onActiveFocusChanged: if (!input.activeFocus) panel.commit()
            }
            Text { x: 10; topPadding: 6; text: qsTr("Subtasks") + (panel.subs.length ? "  " + panel.subs.filter(s => s.done).length + "/" + panel.subs.length : ""); color: Theme.dim; font.pixelSize: 11; font.weight: Font.DemiBold }
            Column {
                width: parent.width
                spacing: 2
                Repeater {
                    model: panel.subs.length // by number, so that the rows stay while they change
                    Rectangle {
                        id: line
                        required property int index
                        readonly property var it: panel.subs[index] ?? null
                        width: parent.width
                        height: Math.max(34, words.height + 14)
                        radius: 11
                        color: area.containsMouse || away.visible ? Theme.hover : "transparent"
                        Behavior on color { ColorAnimation { duration: Theme.quick } }
                        MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; onClicked: panel.app.open(line.it.id) }
                        Check { x: 11; anchors.verticalCenter: parent.verticalCenter; done: line.it?.done ?? false; priority: line.it?.priority ?? 1; label: line.it?.text ?? ""; onToggled: panel.store.setDone(line.it.id, !line.it.done) }
                        Text {
                            id: words
                            x: 40
                            width: parent.width - 76
                            anchors.verticalCenter: parent.verticalCenter
                            wrapMode: Text.Wrap
                            text: line.it?.text ?? ""
                            textFormat: Text.PlainText
                            color: line.it?.done ? Theme.dim : Theme.text
                            font.pixelSize: 13
                            font.strikeout: line.it?.done ?? false
                        }
                        GlyphButton { id: away; visible: area.containsMouse || over.hovered; HoverHandler { id: over } anchors { right: parent.right; rightMargin: 5; verticalCenter: parent.verticalCenter } width: 24; height: 24; size: 14; glyph: "close"; label: qsTr("Delete"); activeFocusOnTab: false; onClicked: panel.app.drop(line.it) }
                    }
                }
                Item {
                    width: parent.width
                    height: 36
                    Glyph { x: 11; anchors.verticalCenter: parent.verticalCenter; name: "add"; size: 18; color: sub.activeFocus ? Theme.accent : Theme.faint }
                    TextInput {
                        id: sub
                        x: 40
                        width: parent.width - 50
                        height: parent.height
                        verticalAlignment: TextInput.AlignVCenter
                        clip: true
                        maximumLength: 500
                        selectByMouse: true
                        activeFocusOnTab: true
                        color: Theme.text
                        font.pixelSize: 13
                        Accessible.name: qsTr("Add subtask")
                        onAccepted: if (panel.store.addText(text, { parent: panel.shownId })) text = ""
                        Text { visible: sub.text === "" && sub.preeditText === ""; anchors.verticalCenter: parent.verticalCenter; text: qsTr("Add subtask"); color: Theme.faint; font.pixelSize: 13 }
                    }
                }
            }
        }
    }
    Thumb { list: flick }
}
