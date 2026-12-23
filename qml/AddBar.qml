// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// "Add task": what is typed is read as it goes, and shows below as chips that can be changed.
Rectangle {
    id: bar
    required property var app
    property var defaults: ({}) // of the page: { date, project, labels }
    property string hint: qsTr("Add task")
    property bool slim: false // at the end of a column
    property bool literal: false // the text is only text
    property var picked: ({}) // chosen by hand, over what was read
    readonly property var said: literal || input.text === "" ? ({ text: input.text }) : app.store.read(input.text)
    readonly property var fields: Object.assign({}, defaults, said, picked)
    readonly property bool typing: input.text !== ""
    readonly property alias input: input
    signal added(string id)
    implicitHeight: 44 + (chips.visible ? chips.height + 10 : 0)
    Behavior on implicitHeight { NumberAnimation { duration: Theme.calm; easing.type: Easing.OutCubic } }
    radius: slim ? 13 : 16
    color: slim ? (input.activeFocus ? Theme.field : hover.hovered ? Theme.hover : "transparent") : Theme.field
    border.width: input.activeFocus ? 1.5 : slim ? 0 : 1
    border.color: input.activeFocus ? Theme.accent : Theme.line
    Behavior on color { ColorAnimation { duration: Theme.quick } }
    Behavior on border.color { ColorAnimation { duration: Theme.quick } }

    function set(more) { picked = Object.assign({}, picked, more); input.forceActiveFocus(); }
    function send() {
        const id = app.store.add(fields);
        if (id === "")
            return;
        clear();
        added(id);
    }
    function clear() {
        input.text = "";
        picked = {};
        literal = false;
    }
    HoverHandler { id: hover; cursorShape: Qt.IBeamCursor }
    MouseArea { anchors.fill: parent; onPressed: input.forceActiveFocus() }
    Glyph { x: 14; y: 13; name: "add"; size: 18; color: input.activeFocus ? Theme.accent : Theme.dim }
    TextInput {
        id: input
        x: 42
        width: parent.width - x - (go.visible ? 44 : 12)
        height: 44
        verticalAlignment: TextInput.AlignVCenter
        clip: true
        maximumLength: 500
        selectByMouse: true
        activeFocusOnTab: true
        color: Theme.text
        selectionColor: Qt.alpha(Theme.accent, 0.5)
        selectedTextColor: Theme.text
        font.pixelSize: 14
        Accessible.role: Accessible.EditableText
        Accessible.name: bar.hint
        onAccepted: bar.send()
        Keys.onEscapePressed: bar.typing ? bar.clear() : bar.app.rest()
        Text {
            visible: input.text === "" && input.preeditText === ""
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            elide: Text.ElideRight
            text: input.activeFocus && !bar.slim ? qsTr("Dentist tomorrow at 2pm #list @label p1") : bar.hint
            color: Theme.faint
            font.pixelSize: 14
        }
    }
    GlyphButton { id: go; visible: bar.typing; anchors { right: parent.right; rightMargin: 9 } y: 8; glyph: "keyboard-return"; tint: Theme.accent; label: qsTr("Add"); above: true; onClicked: bar.send() }
    Flow {
        id: chips
        visible: bar.typing
        opacity: visible ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.calm } }
        x: 10
        y: 44
        width: parent.width - 20
        spacing: 6
        Chip {
            glyph: bar.fields.repeat ? "repeat" : "event"
            set: !!bar.fields.date
            tint: Theme.accent
            text: !set ? qsTr("Date") : [Say.when(bar.fields), Say.repeat(bar.fields.repeat ?? "", bar.app.store.rule(bar.fields.repeat ?? ""))].filter(t => t).join(" · ")
            removable: set
            // what was read goes back to being text
            onRemoved: bar.said.date && !bar.picked.date ? bar.literal = true : bar.set({ date: "", time: "", repeat: "" })
            onClicked: bar.app.pickDate(bar.fields, chosen => bar.set(chosen))
        }
        Chip {
            readonly property var list: bar.app.list(bar.fields.project ?? "inbox")
            glyph: "inbox"
            set: list.id !== "inbox"
            tint: list.tint
            text: list.name
            onClicked: bar.app.pickList(list.id, mapToItem(null, 0, 0), id => bar.set({ project: id }))
        }
        Chip {
            readonly property int level: bar.fields.priority ?? 1
            glyph: "flag"
            set: level > 1
            tint: Say.flag(level)
            text: set ? Say.priority(level) : qsTr("Priority")
            onClicked: bar.app.pickPriority(level, mapToItem(null, 0, 0), value => bar.set({ priority: value }))
        }
        Repeater {
            model: bar.fields.labels ?? []
            Chip { required property string modelData; set: true; tint: Theme.accent; text: "@" + modelData }
        }
    }
}
