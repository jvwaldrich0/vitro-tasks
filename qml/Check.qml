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
        color: area.containsMouse && !check.done ? Qt.alpha(tint, 0.25) : check.priority > 1 ? Qt.alpha(tint, 0.12) : "transparent"
        border.width: check.activeFocus ? 2.5 : fill.scale === 1 ? 0 : 1.6
        border.color: check.activeFocus ? Theme.accent : tint
        Behavior on color { ColorAnimation { duration: Theme.quick } }
    }
    Rectangle { // grows from the middle
        id: fill
        anchors.fill: parent
        visible: scale > 0
        radius: width / 2
        antialiasing: true
        color: Theme.accent
        opacity: 0.9
        scale: check.done ? 1 : 0
        Behavior on scale { NumberAnimation { duration: Theme.quick; easing.type: Easing.OutCubic } }
    }
    Glyph {
        anchors.centerIn: parent
        visible: check.done || area.containsMouse
        name: "check"
        size: parent.width - 4
        color: check.done ? "#ffffff" : Theme.dim
        scale: check.done ? 1 : 0.8
        Behavior on scale { NumberAnimation { duration: Theme.slow; easing.type: Easing.OutBack; easing.overshoot: 3 } }
    }
    MouseArea {
        id: area
        anchors { fill: parent; margins: -7 }
        hoverEnabled: true
        onClicked: check.toggled()
    }
}
