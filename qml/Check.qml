// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The circle that completes a task, in the color of its priority.
Item {
    id: check
    property bool done: false
    property int priority: 1
    property string label
    signal toggled
    implicitWidth: 18
    implicitHeight: 18
    activeFocusOnTab: true
    Accessible.role: Accessible.CheckBox
    Accessible.name: label
    Accessible.checked: done
    Accessible.onPressAction: toggled()
    Keys.onSpacePressed: toggled()
    Rectangle {
        anchors.fill: parent
        radius: width / 2
        antialiasing: true
        readonly property color tint: check.priority > 1 ? Say.flag(check.priority) : Theme.dim
        color: check.done ? Qt.alpha(Theme.accent, 0.9) : area.containsMouse ? Qt.alpha(tint, 0.25) : check.priority > 1 ? Qt.alpha(tint, 0.12) : "transparent"
        border.width: check.activeFocus ? 2.5 : check.done ? 0 : 1.6
        border.color: check.activeFocus ? Theme.accent : tint
    }
    Glyph {
        anchors.centerIn: parent
        visible: check.done || area.containsMouse
        name: "check"
        size: parent.width - 4
        color: check.done ? "#ffffff" : Theme.dim
    }
    MouseArea {
        id: area
        anchors { fill: parent; margins: -7 }
        hoverEnabled: true
        onClicked: check.toggled()
    }
}
