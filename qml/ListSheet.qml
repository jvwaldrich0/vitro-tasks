// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The name and the color of a list.
Sheet {
    id: sheet
    required property var app
    property var list: null
    property string color: "blue"
    glyph: "inbox"
    cardWidth: 380
    title: list ? qsTr("Edit list") : qsTr("New list")
    first: name.input
    function show(list) {
        sheet.list = list;
        name.text = list?.name ?? "";
        color = list?.color ?? "blue";
        open = true;
    }
    function save() {
        if (name.text.trim() === "")
            return;
        open = false;
        if (list)
            app.store.editProject(list.id, name.text, color);
        else
            app.go("list", app.store.addProject(name.text, color));
    }
    onAccepted: save()
    TextBox { id: name; width: parent.width; label: qsTr("Name"); atRight: false; input.maximumLength: 120; onAccepted: sheet.save() }
    Flow {
        width: parent.width
        spacing: 6
        Repeater {
            model: [["red", "#dc4c3e"], ["orange", "#c77100"], ["yellow", "#b29104"], ["green", "#369307"], ["mint_green", "#42a393"], ["sky_blue", "#319dc0"], ["blue", "#4180ff"], ["violet", "#ca3fee"], ["magenta", "#e05095"], ["charcoal", "#808080"]]
            Rectangle {
                required property var modelData
                width: 28
                height: 28
                radius: 14
                antialiasing: true
                color: "transparent"
                border.width: sheet.color === modelData[0] ? 2 : 0
                border.color: Theme.text
                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData[0].replace("_", " ")
                Accessible.onPressAction: sheet.color = modelData[0]
                Rectangle { anchors { fill: parent; margins: 4 } radius: 10; antialiasing: true; color: parent.modelData[1] }
                MouseArea { anchors.fill: parent; onClicked: sheet.color = parent.modelData[0] }
            }
        }
    }
    buttons: [
        PillButton { text: qsTr("Cancel"); onClicked: sheet.dismiss() },
        PillButton { primary: true; enabled: name.text.trim() !== ""; text: sheet.list ? qsTr("Save") : qsTr("Create"); onClicked: sheet.save() }
    ]
}
