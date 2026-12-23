// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The next seven days side by side. A task dropped on a column moves to that day.
Item {
    id: board
    required property var app
    readonly property string first: { app.today; return Say.ahead(0); }
    Flickable {
        id: flick
        acceptedButtons: Qt.NoButton
        anchors { fill: parent; bottomMargin: 10 }
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: row.width
        Row {
            id: row
            height: flick.height
            spacing: 10
            Repeater {
                model: 7
                Rectangle {
                    id: column
                    required property int index
                    readonly property string date: { board.first; return Say.ahead(index); }
                    width: Math.max(232, (flick.width - 60) / 7)
                    property real grown: Math.max(0, list.contentHeight)
                    Behavior on grown { NumberAnimation { duration: Theme.calm; easing.type: Easing.OutCubic } }
                    height: Math.min(row.height, 40 + grown + add.implicitHeight + 14)
                    Behavior on color { ColorAnimation { duration: Theme.quick } }
                    Behavior on border.color { ColorAnimation { duration: Theme.quick } }
                    radius: 18
                    color: over.containsDrag ? Qt.alpha(Theme.accent, 0.16) : Theme.row
                    border.color: over.containsDrag ? Theme.accent : Theme.dark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0, 0, 0, 0.06)
                    Row {
                        x: 14
                        height: 40
                        spacing: 6
                        Text { anchors.verticalCenter: parent.verticalCenter; text: column.index < 2 ? Say.day(column.date) : Say.weekday(column.date); color: Theme.text; font.pixelSize: 13; font.weight: Font.DemiBold }
                        Text { anchors.verticalCenter: parent.verticalCenter; text: column.index < 2 ? Say.weekday(column.date) : Say.date(column.date).getDate(); color: Theme.dim; font.pixelSize: 13 }
                    }
                    TaskList {
                        id: list
                        x: 6
                        y: 40
                        width: parent.width - 12
                        height: parent.height - y - add.height - 10
                        app: board.app
                        kind: "day"
                        key: column.date
                        groups: false
                        places: true
                        cards: true
                        plainDate: column.date
                    }
                    AddBar {
                        id: add
                        x: 6
                        anchors { bottom: parent.bottom; bottomMargin: 6 }
                        width: parent.width - 12
                        app: board.app
                        slim: true
                        defaults: ({ date: column.date })
                    }
                    DropArea { id: over; width: parent.width; height: parent.height; onDropped: board.app.moveTo(column.date) }
                }
            }
        }
        WheelHandler { // where a column doesn't need the wheel, it goes sideways
            onWheel: event => flick.contentX = Math.max(0, Math.min(flick.contentWidth - flick.width, flick.contentX - (event.angleDelta.x || event.angleDelta.y)))
        }
    }
    Thumb { list: flick; flat: true }
    Timer { // the edges scroll while a task is dragged
        running: board.visible && board.app.dragged !== null
        repeat: true
        interval: 16
        onTriggered: {
            const x = board.mapFromItem(null, board.app.dragPoint.x, 0).x;
            const by = x > board.width - 50 ? 9 : x > 0 && x < 50 ? -9 : 0;
            flick.contentX = Math.max(0, Math.min(flick.contentWidth - flick.width, flick.contentX + by));
        }
    }
}
