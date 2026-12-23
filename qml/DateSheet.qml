// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The day, the hour and the repetition of a task.
Sheet {
    id: sheet
    required property var store
    property string date
    property string time
    property string repeat
    property date month: new Date()
    property var done: null
    readonly property var rule: store.rule(repeat)
    cardWidth: 348
    light: true
    title: date ? Say.when(sheet) : qsTr("No date")
    subtitle: date ? Say.date(date).toLocaleDateString(Qt.locale(), Locale.LongFormat) : ""

    function show(task, done) {
        date = task.date ?? "";
        time = task.time ?? "";
        repeat = task.repeat ?? "";
        hours.text = time;
        month = date ? Say.date(date) : new Date();
        sheet.done = done;
        open = true;
    }
    function choose(day) {
        date = day;
        if (day)
            month = Say.date(day);
        else
            repeat = "";
    }
    function save() {
        open = false;
        done({ date: date, time: date ? time : "", repeat: date ? repeat : "" });
    }
    onAccepted: save()

    Flow {
        width: parent.width
        spacing: 6
        Repeater {
            model: [{ name: qsTr("Today"), days: 0 }, { name: qsTr("Tomorrow"), days: 1 }, { name: qsTr("Next week"), days: 8 - (new Date().getDay() || 7) }, { name: qsTr("No date"), days: -1 }]
            Chip { required property var modelData; readonly property string day: modelData.days < 0 ? "" : Say.ahead(modelData.days); text: modelData.name; set: sheet.date === day; tint: Theme.accent; onClicked: sheet.choose(day) }
        }
    }
    Item {
        width: parent.width
        height: 28
        GlyphButton { glyph: "chevron-left"; label: qsTr("Previous month"); onClicked: sheet.month = new Date(sheet.month.getFullYear(), sheet.month.getMonth() - 1, 1) }
        Text { anchors.centerIn: parent; text: Say.capital(sheet.month.toLocaleDateString(Qt.locale(), "MMMM yyyy")); color: Theme.text; font.pixelSize: 13; font.weight: Font.DemiBold }
        GlyphButton { anchors.right: parent.right; glyph: "chevron-right"; label: qsTr("Next month"); onClicked: sheet.month = new Date(sheet.month.getFullYear(), sheet.month.getMonth() + 1, 1) }
    }
    Grid {
        id: grid
        readonly property int start: Qt.locale().firstDayOfWeek % 7
        readonly property var first: { const f = new Date(sheet.month.getFullYear(), sheet.month.getMonth(), 1); return new Date(f.getFullYear(), f.getMonth(), 1 - (f.getDay() - start + 7) % 7); }
        readonly property real cell: width / 7
        width: parent.width
        columns: 7
        Repeater {
            model: 7
            Text { required property int index; width: grid.cell; height: 22; horizontalAlignment: Text.AlignHCenter; text: Qt.locale().dayName((grid.start + index) % 7, Locale.NarrowFormat).toUpperCase(); color: Theme.faint; font.pixelSize: 11 }
        }
        Repeater {
            model: 42
            Item {
                id: day
                required property int index
                readonly property var when: new Date(grid.first.getFullYear(), grid.first.getMonth(), grid.first.getDate() + index)
                readonly property string iso: Say.iso(when)
                readonly property bool on: iso === sheet.date
                width: grid.cell
                height: 32
                Accessible.role: Accessible.Button
                Accessible.name: when.toLocaleDateString(Qt.locale(), Locale.LongFormat)
                Accessible.onPressAction: sheet.choose(iso)
                Rectangle { anchors.centerIn: parent; width: 30; height: 30; radius: 15; antialiasing: true; color: day.on ? Theme.accent : area.containsMouse ? Theme.hover : "transparent"; border.width: day.iso === Say.ahead(0) && !day.on ? 1.5 : 0; border.color: Theme.accent }
                Text { anchors.centerIn: parent; text: day.when.getDate(); color: day.on ? "#ffffff" : day.when.getMonth() !== sheet.month.getMonth() ? Theme.faint : Theme.text; font.pixelSize: 13; font.features: ({ "tnum": 1 }) }
                MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; onClicked: sheet.choose(day.iso); onDoubleClicked: { sheet.choose(day.iso); sheet.save(); } }
            }
        }
    }
    TextBox {
        id: hours
        width: parent.width
        label: qsTr("Time")
        enabled: sheet.date !== ""
        // "14", "14:30", "2pm": read as in the add bar
        onEdited: sheet.time = text.trim() === "" ? "" : sheet.store.read("x " + (/^\d{1,2}$/.test(text.trim()) ? text.trim() + ":00" : text.trim())).time ?? ""
        onAccepted: sheet.save()
    }
    Flow {
        width: parent.width
        spacing: 6
        enabled: sheet.date !== ""
        opacity: enabled ? 1 : 0.45
        Repeater {
            model: [{ name: qsTr("Never"), rule: "" }, { name: qsTr("Day"), rule: "every day" }, { name: qsTr("Weekday"), rule: "every weekday" }, { name: qsTr("Week"), rule: "every week" }, { name: qsTr("Month"), rule: "every month" }, { name: qsTr("Year"), rule: "every year" }]
            Chip { required property var modelData; glyph: modelData.rule === "" ? "repeat" : ""; text: modelData.name; set: sheet.repeat === modelData.rule; tint: Theme.accent; onClicked: sheet.repeat = modelData.rule }
        }
        Chip { visible: sheet.repeat !== "" && !["every day", "every weekday", "every week", "every month", "every year"].includes(sheet.repeat); set: true; tint: Theme.accent; text: Say.repeat(sheet.repeat, sheet.rule) }
    }
    buttons: [
        PillButton { text: qsTr("Cancel"); onClicked: sheet.dismiss() },
        PillButton { primary: true; text: qsTr("Done"); onClicked: sheet.save() }
    ]
}
