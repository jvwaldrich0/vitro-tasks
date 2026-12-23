// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The days, the lists and the labels. A task can be dropped on a day or a list.
Item {
    id: side
    required property var app

    component Entry: Rectangle {
        id: entry
        property string glyph
        property color tint: Theme.dim
        property color dot: "transparent"
        property string name
        property int count: 0
        property string kind
        property string key
        property var drops: null // what a task dropped here changes
        signal menu(point at)
        readonly property bool on: !side.app.compact && side.app.kind === kind && side.app.key === key
        width: parent.width
        height: 32
        radius: 10
        color: over.containsDrag ? Qt.alpha(Theme.accent, 0.34) : on ? Qt.alpha(Theme.accent, Theme.dark ? 0.24 : 0.16) : area.containsMouse ? Theme.hover : "transparent"
        Behavior on color { ColorAnimation { duration: Theme.quick } }
        border.width: activeFocus ? 2 : 0
        border.color: Theme.accent
        activeFocusOnTab: true
        Accessible.role: Accessible.ListItem
        Accessible.name: name
        Accessible.onPressAction: side.app.go(kind, key)
        Keys.onReturnPressed: side.app.go(kind, key)
        Keys.onSpacePressed: side.app.go(kind, key)
        Glyph { visible: entry.glyph !== ""; x: 10; anchors.verticalCenter: parent.verticalCenter; size: 17; name: entry.glyph; color: entry.on ? Theme.accent : entry.tint; Behavior on color { ColorAnimation { duration: Theme.quick } } }
        Rectangle { visible: entry.glyph === ""; x: 14; anchors.verticalCenter: parent.verticalCenter; width: 9; height: 9; radius: 4.5; antialiasing: true; color: entry.dot }
        Text {
            anchors { left: parent.left; leftMargin: 36; right: number.left; rightMargin: 6; verticalCenter: parent.verticalCenter }
            elide: Text.ElideRight
            text: entry.name
            textFormat: Text.PlainText
            color: Theme.text
            font.pixelSize: 13
            font.weight: entry.on ? Font.DemiBold : Font.Normal
        }
        Text { id: number; anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter } text: entry.count || ""; color: Theme.dim; font.pixelSize: 11; font.features: ({ "tnum": 1 }) }
        MouseArea {
            id: area
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            onClicked: mouse => mouse.button === Qt.RightButton ? entry.menu(mapToItem(null, mouse.x, mouse.y)) : side.app.go(entry.kind, entry.key)
        }
        DropArea { id: over; anchors.fill: parent; enabled: entry.drops !== null; onDropped: side.app.change(entry.drops) }
    }
    component Title: Item {
        property alias text: words.text
        default property alias tool: spot.data
        width: parent.width
        height: 40
        Text { id: words; x: 10; anchors { bottom: parent.bottom; bottomMargin: 7 } color: Theme.dim; font.pixelSize: 11; font.weight: Font.DemiBold }
        Item { id: spot; anchors { right: parent.right; rightMargin: 3; bottom: parent.bottom } width: 28; height: 28 }
    }

    Flickable {
        id: flick
        acceptedButtons: Qt.NoButton
        anchors { fill: parent; topMargin: 46; bottomMargin: 46; leftMargin: 8; rightMargin: 8 }
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentHeight: all.height
        Column {
            id: all
            width: parent.width
            spacing: 2
            Entry { glyph: "light-mode"; name: qsTr("My day"); kind: "today"; count: side.app.store.counts.today; drops: ({ date: Say.ahead(0) }) }
            Entry { glyph: "view-week"; name: qsTr("Next 7 days"); kind: "week"; count: side.app.store.counts.week }
            Entry { glyph: "checklist"; name: qsTr("All my tasks"); kind: "all"; count: side.app.store.counts.all }
            Title {
                text: qsTr("My lists")
                GlyphButton { glyph: "add"; label: qsTr("New list"); onClicked: side.app.editList(null) }
            }
            Repeater {
                model: side.app.store.projects
                Entry {
                    required property var modelData
                    glyph: modelData.id === "inbox" ? "inbox" : ""
                    dot: modelData.tint
                    name: modelData.name
                    count: modelData.count
                    kind: "list"
                    key: modelData.id
                    drops: ({ project: modelData.id })
                    onMenu: at => side.app.listMenu(modelData, at)
                }
            }
            Title { visible: side.app.store.labels.length > 0; text: qsTr("Labels") }
            Repeater {
                model: side.app.store.labels
                Entry { required property var modelData; glyph: "label"; name: modelData.name; count: modelData.count; kind: "label"; key: modelData.name }
            }
        }
    }
    Thumb { list: flick }

    // Todoist, in one line
    Rectangle {
        id: cloud
        readonly property var todoist: side.app.todoist
        readonly property bool wrong: todoist.linked && (todoist.state === "refused" || todoist.state === "locked")
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 8 }
        height: 32
        radius: 10
        color: touch.containsMouse ? Theme.hover : "transparent"
        Behavior on color { ColorAnimation { duration: Theme.quick } }
        activeFocusOnTab: true
        border.width: activeFocus ? 2 : 0
        border.color: Theme.accent
        Accessible.role: Accessible.Button
        Accessible.name: state.text
        Accessible.onPressAction: side.app.showPreferences()
        Keys.onReturnPressed: side.app.showPreferences()
        Glyph {
            x: 10
            anchors.verticalCenter: parent.verticalCenter
            size: 17
            name: !cloud.todoist.linked ? "link" : cloud.wrong ? "warning" : cloud.todoist.state === "offline" ? "cloud-off" : "cloud-done"
            color: cloud.wrong ? Theme.warning : Theme.dim
        }
        Text {
            id: state
            anchors { left: parent.left; leftMargin: 36; right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
            elide: Text.ElideRight
            text: !cloud.todoist.linked ? qsTr("Connect Todoist") : cloud.wrong ? qsTr("Todoist needs you") : cloud.todoist.state === "offline" ? (cloud.todoist.waiting ? qsTr("Offline, %1 to send").arg(cloud.todoist.waiting) : qsTr("Offline")) : qsTr("Todoist up to date")
            color: Theme.dim
            font.pixelSize: 12
        }
        MouseArea { id: touch; anchors.fill: parent; hoverEnabled: true; onClicked: side.app.showPreferences() }
    }
}
