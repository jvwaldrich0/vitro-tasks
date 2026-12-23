// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window

Window {
    id: window
    required property var store // Tasks
    required property var todoist
    required property var control
    readonly property bool filled: visibility === Window.Maximized || visibility === Window.FullScreen
    readonly property bool compact: width < 700 // the lists and the open one take turns
    readonly property int sideWidth: compact ? 0 : 226
    readonly property bool sheetOpen: [ask, dates, listSheet, preferences, files, picker].some(s => s.open)

    property string kind: "today" // today, week, all, list, label or search
    property string key
    property bool inside: true // in a compact window, whether the page is what is seen
    property string opened // the id of the open task
    property string today: Say.ahead(0)
    property var dragged: null
    property string settling // the task that shows its check before it leaves
    readonly property bool turning: turn.running
    property real turned: inside ? 1 : 0 // in a compact window, from the lists to the page
    Behavior on turned { NumberAnimation { duration: Theme.calm; easing.type: Easing.OutCubic } }
    property point dragPoint

    readonly property var lists: store.projects
    readonly property var tools: [{ glyph: "refresh", label: qsTr("Synchronize"), on: todoist.linked, act: () => todoist.sync() }, { glyph: "search", label: qsTr("Search"), act: () => search() }, { glyph: "settings", label: qsTr("Preferences"), act: () => showPreferences() }].filter(t => t.on !== false)
    readonly property string name: ({ today: qsTr("My day"), week: qsTr("Next 7 days"), all: qsTr("All my tasks"), search: qsTr("Search"), label: "@" + key })[kind] ?? list(key).name

    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"
    title: name + " — Vitro Tasks"
    width: 1080
    height: 720
    minimumWidth: 380
    minimumHeight: 480

    function come(id) {
        show();
        raise();
        requestActivate();
        today = Say.ahead(0);
        if (id)
            open(id);
        todoist.sync();
    }
    function open(id) { opened = id; }
    function go(kind, key) {
        window.open("");
        if (window.kind !== kind || window.key !== (key ?? ""))
            turn.restart();
        window.kind = kind;
        window.key = key ?? "";
        inside = true;
        home.forceActiveFocus();
    }
    function search() {
        go("search", "");
        finder.input.forceActiveFocus();
    }
    function rest() { home.forceActiveFocus(); }
    function list(id) { return lists.find(l => l.id === id) ?? lists[0]; }
    function toast(text, glyph, action, run) { note.show(text, glyph, action, run); }
    function showPreferences() { preferences.open = true; }

    function exportTasks() { files.save(); }
    function importTasks() { files.load(); }

    function toggle(task) {
        const again = settling === task.id;
        if (again) // changed their mind
            settling = "";
        settle();
        if (again)
            return;
        if (task.done || !Theme.pace)
            return complete(task);
        settling = task.id;
        settled.restart();
    }
    function settle() { // what waits for the check to be seen
        settled.stop();
        const task = settling ? store.task(settling) : null;
        if (task)
            complete(task);
        settling = "";
    }
    function complete(task) {
        const before = store.task(task.id);
        store.setDone(task.id, !task.done);
        if (!task.done)
            toast(task.repeat && store.task(task.id)?.done === false ? qsTr("Next: %1").arg(Say.when(store.task(task.id))) : qsTr("Completed"), "task-alt", qsTr("Undo"), () => store.revert(before));
    }
    function drop(task) {
        const id = task.id;
        store.remove(id);
        toast(qsTr("Deleted: %1").arg(task.text), "delete", qsTr("Undo"), () => store.restore(id));
    }
    function change(fields) { // of the dragged task
        const before = store.task(dragged.id);
        store.edit(before.id, fields);
        const now = store.task(before.id);
        if (fields.project !== undefined && fields.project !== before.project)
            toast(qsTr("Moved to %1").arg(list(now.project).name), "inbox", qsTr("Undo"), () => store.revert(before));
        else if (fields.date !== undefined && fields.date !== before.date)
            toast(now.date ? qsTr("Moved to %1").arg(Say.when(now)) : qsTr("Moved to someday"), "event", qsTr("Undo"), () => store.revert(before));
    }
    function moveTo(date) { change({ date: date }); }
    function dragStart(task, at) { dragged = task; dragTo(at); }
    function dragTo(at) { dragPoint = at; }
    function dragEnd(drops) {
        if (!dragged)
            return;
        if (drops)
            ghost.Drag.drop();
        dragged = null;
    }

    function pickDate(task, done) { dates.show(task, done); }
    function pickList(current, at, done) { picker.show(lists.map(l => ({ name: l.name, color: l.tint })), lists.findIndex(l => l.id === current), i => done(lists[i].id), at); }
    function pickPriority(current, at, done) { picker.show([4, 3, 2, 1].map(p => ({ name: Say.priority(p), color: Say.flag(p) })), 4 - current, i => done(4 - i), at); }
    function pickLabel(task, at) {
        const free = store.labels.filter(l => !task.labels.includes(l.name));
        const add = name => store.edit(task.id, { labels: [...task.labels, name] });
        const fresh = () => ask.enter(qsTr("New label"), name => { const clean = name.trim().replace(/^@/, "").replace(/\s+/g, "-"); if (clean && !task.labels.includes(clean)) add(clean); });
        if (!free.length)
            return fresh();
        picker.show([...free.map(l => ({ name: l.name, glyph: "label" })), { name: qsTr("New label"), glyph: "add", line: true }], -1, i => i < free.length ? add(free[i].name) : fresh(), at);
    }
    function menu(task, at) {
        const set = fields => store.edit(task.id, fields);
        const all = [{ name: qsTr("Open"), glyph: "edit", act: () => window.open(task.id) },
            { name: qsTr("Today"), glyph: "today", off: task.date === Say.ahead(0), line: true, act: () => set({ date: Say.ahead(0) }) },
            { name: qsTr("Tomorrow"), glyph: "event", off: task.date === Say.ahead(1), act: () => set({ date: Say.ahead(1) }) },
            { name: qsTr("Another day"), glyph: "calendar-month", act: () => pickDate(task, set) },
            { name: qsTr("No date"), glyph: "event-busy", off: !task.date, act: () => set({ date: "" }) },
            { name: qsTr("Priority"), glyph: "flag", line: true, act: () => pickPriority(task.priority, at, p => set({ priority: p })) },
            { name: qsTr("Move to a list"), glyph: "inbox", act: () => pickList(task.project, at, id => set({ project: id })) },
            { name: qsTr("Delete"), glyph: "delete", danger: true, line: true, act: () => drop(task) }];
        picker.show(all, -1, i => all[i].act(), at);
    }
    function editList(list) { listSheet.show(list); }
    function listMenu(list, at) {
        if (list.id === "inbox")
            return;
        picker.show([{ name: qsTr("Edit list"), glyph: "palette" }, { name: qsTr("Delete list"), glyph: "delete", danger: true, line: true }], -1, i => i === 0 ? editList(list) : dropList(list), at);
    }
    function dropList(list) {
        ask.show(qsTr("Delete %1?").arg(list.name), qsTr("Its tasks go with it, and this can't be undone."), qsTr("Delete"), () => {
            if (kind === "list" && key === list.id)
                go("today");
            store.removeProject(list.id);
        });
    }
    function disconnectIt() {
        const left = todoist.waiting;
        ask.show(qsTr("Disconnect Todoist?"), (left ? qsTr("%1 changes weren't sent yet and will be lost.").arg(left) + " " : "") + qsTr("Your tasks stay in Todoist and leave this computer. The copies of the last days stay."), qsTr("Disconnect"), () => { go("today"); todoist.unlink(); });
    }

    Component.onCompleted: Theme.pace = control.pace
    onClosing: settle()
    Timer { id: settled; interval: Theme.slow; onTriggered: window.settle() }
    Connections { target: window.store; function onFailed(text) { window.toast(text, "error"); } function onChanged() { window.today = Say.ahead(0); } }
    Connections { target: window.todoist; function onTrouble(text) { window.toast(text, "error"); } }
    Frame { id: frame; window: window; radius: 12 }

    Shortcut { sequences: [StandardKey.Quit, StandardKey.Close]; onActivated: window.close() }
    Shortcut { sequences: ["Ctrl+R", StandardKey.Refresh]; onActivated: window.todoist.sync() }
    Shortcut { sequences: [StandardKey.Find]; enabled: !window.sheetOpen; onActivated: window.search() }
    Shortcut { sequences: [StandardKey.New]; enabled: !window.sheetOpen; onActivated: { if (window.kind === "week" || window.kind === "search") window.go("today"); add.input.forceActiveFocus(); } }
    Shortcut { sequence: "Ctrl+,"; enabled: !window.sheetOpen; onActivated: window.showPreferences() }
    Shortcut { sequence: "Alt+Left"; enabled: window.compact && window.inside && !window.sheetOpen; onActivated: window.opened ? window.open("") : window.inside = false }
    Repeater {
        model: ["today", "week", "all"]
        Item { required property int index; required property string modelData; Shortcut { sequence: "Ctrl+" + (index + 1); enabled: !window.sheetOpen; onActivated: window.go(modelData) } }
    }

    Rectangle {
        anchors.fill: parent
        radius: window.filled ? 0 : 12
        color: Theme.glass(frame.blur)
        border.width: window.filled ? 0 : 1
        border.color: Theme.dark ? Qt.rgba(1, 1, 1, 0.13) : Qt.rgba(0, 0, 0, 0.1)
    }
    Rectangle {
        visible: !window.compact
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom; margins: window.filled ? 0 : 1 }
        width: window.sideWidth - 1
        topLeftRadius: window.filled ? 0 : 11
        bottomLeftRadius: topLeftRadius
        color: Theme.sideGlass()
        Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Theme.line }
    }
    MouseArea { // any empty spot moves the window
        anchors.fill: parent
        property point from
        onPressed: mouse => { from = Qt.point(mouse.x, mouse.y); home.forceActiveFocus(); }
        onPositionChanged: mouse => {
            if (pressed && Math.hypot(mouse.x - from.x, mouse.y - from.y) > 5)
                window.startSystemMove();
        }
        onDoubleClicked: mouse => {
            if (mouse.y < 48)
                window.filled ? window.showNormal() : window.showMaximized();
        }
    }
    Item { id: home; focus: true; Keys.onEscapePressed: window.open("") }

    Sidebar {
        visible: !window.compact || window.turned < 1
        enabled: !window.compact || !window.inside
        opacity: window.compact ? 1 - window.turned : 1
        x: window.compact ? -30 * window.turned : 0
        width: window.compact ? parent.width : window.sideWidth
        height: parent.height
        app: window
    }

    Item {
        id: main
        visible: !window.compact || window.turned > 0
        enabled: !window.compact || window.inside
        opacity: window.compact ? window.turned : 1
        transform: Translate { x: window.compact ? 30 * (1 - window.turned) : 0 }
        anchors { fill: parent; leftMargin: window.sideWidth + (window.compact ? 12 : 18); rightMargin: window.compact ? 12 : 18; topMargin: 14; bottomMargin: 16 }
        readonly property bool split: width >= 720 // room for the task beside the page
        property real reveal: window.opened === "" ? 0 : 1 // of the open task
        Behavior on reveal { NumberAnimation { duration: Theme.calm; easing.type: Easing.OutCubic } }
        readonly property int whole: split ? Math.min(400, width * 0.46) : width
        readonly property int panel: whole * reveal

        GlyphButton { visible: window.compact; x: 66; y: -6; width: 32; height: 32; size: 20; glyph: "arrow-back"; label: qsTr("Lists"); onClicked: window.opened ? window.open("") : window.inside = false }
        Row {
            id: corner
            anchors.right: parent.right
            y: window.compact ? -4 : 0
            spacing: 4
            Repeater {
                model: window.tools
                GlyphButton { required property var modelData; glyph: modelData.glyph; label: modelData.label; spinning: glyph === "refresh" && window.todoist.busy; onClicked: modelData.act() }
            }
        }
        Item {
            id: page
            visible: main.split || main.reveal < 1
            enabled: main.split || window.opened === ""
            opacity: (main.split ? 1 : 1 - main.reveal) * fresh
            property real fresh: 1
            transform: Translate { id: slide }
            ParallelAnimation {
                id: turn
                NumberAnimation { target: page; property: "fresh"; from: 0.25; to: 1; duration: Theme.calm; easing.type: Easing.OutCubic }
                NumberAnimation { target: slide; property: "y"; from: 10; to: 0; duration: Theme.calm; easing.type: Easing.OutCubic }
            }
            anchors { fill: parent; rightMargin: main.panel && main.split ? main.panel + 14 : 0; topMargin: window.compact ? 34 : 0 }
            readonly property bool day: window.kind === "today"

            Column { // the greeting of My day
                id: hello
                visible: page.day
                y: 4
                width: parent.width - (window.compact ? 0 : 110)
                spacing: 3
                Text {
                    width: parent.width
                    elide: Text.ElideRight
                    readonly property int hour: { window.today; window.active; return new Date().getHours(); }
                    readonly property string greeting: hour < 5 || hour >= 18 ? qsTr("Good evening") : hour < 12 ? qsTr("Good morning") : qsTr("Good afternoon")
                    text: greeting + (window.control.person ? ", " + window.control.person : "")
                    textFormat: Text.PlainText
                    color: Theme.text
                    font.pixelSize: window.compact ? 22 : 26
                    font.weight: Font.Bold
                }
                Text {
                    readonly property int late: window.store.counts.overdue
                    readonly property int due: window.store.counts.today - late
                    width: parent.width
                    elide: Text.ElideRight
                    text: due + late === 0 ? qsTr("Nothing left for today") : [due ? qsTr("%1 for today").arg(due) : "", late ? qsTr("%1 overdue").arg(late) : ""].filter(t => t).join(", ")
                    color: Theme.faint
                    font.pixelSize: window.compact ? 15 : 18
                    font.weight: Font.DemiBold
                }
            }
            Row { // the name of any other page
                visible: !page.day && window.kind !== "search"
                height: 30
                spacing: 9
                Rectangle { visible: window.kind === "list" && window.key !== "inbox"; anchors.verticalCenter: parent.verticalCenter; width: 11; height: 11; radius: 5.5; antialiasing: true; color: window.list(window.key).tint }
                Text { anchors.verticalCenter: parent.verticalCenter; width: Math.min(implicitWidth, page.width - (main.panel && main.split ? 50 : 160)); elide: Text.ElideRight; text: window.name; textFormat: Text.PlainText; color: Theme.text; font.pixelSize: 19; font.weight: Font.DemiBold }
                GlyphButton { visible: window.kind === "list" && window.key !== "inbox"; anchors.verticalCenter: parent.verticalCenter; glyph: "more-horiz"; label: qsTr("More"); onClicked: window.listMenu(window.list(window.key), mapToItem(null, 0, height + 2)) }
            }
            TextBox {
                id: finder
                visible: window.kind === "search"
                y: -4
                width: Math.min(420, parent.width - (main.panel && main.split || window.compact ? 0 : 120))
                atRight: false
                label: qsTr("Search")
                onEdited: window.key = text
                onVisibleChanged: if (visible) text = window.key
            }

            Rectangle { // the day, as a leaf of a calendar
                id: leaf
                visible: page.day
                y: hello.y + hello.height + 16
                width: Math.min(640, parent.width)
                height: 70
                radius: 16
                color: Theme.row
                border.color: Theme.dark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0, 0, 0, 0.06)
                Column {
                    x: 16
                    width: 46
                    anchors.verticalCenter: parent.verticalCenter
                    Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: Say.date(window.today).toLocaleDateString(Qt.locale(), "ddd").replace(".", "").toUpperCase(); color: Theme.accent; font.pixelSize: 10; font.weight: Font.Bold }
                    Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: Say.date(window.today).getDate(); color: Theme.text; font.pixelSize: 24; font.weight: Font.Bold }
                }
                Rectangle { x: 74; anchors.verticalCenter: parent.verticalCenter; width: 1; height: 38; color: Theme.line }
                Text {
                    id: next
                    x: 90
                    width: parent.width - 106
                    anchors.verticalCenter: parent.verticalCenter
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    property var coming: null // the next one with an hour
                    function look() {
                        const now = Qt.formatTime(new Date(), "HH:mm");
                        coming = null;
                        for (let i = 0; i < day.rows.count; ++i) {
                            const task = day.rows.data(day.rows.index(i, 0), Qt.UserRole);
                            if (!task.done && task.date === window.today && task.time >= now && task.time !== "") {
                                coming = task;
                                break;
                            }
                        }
                    }
                    Timer { interval: 30000; running: leaf.visible && window.visible; repeat: true; triggeredOnStart: true; onTriggered: next.look() }
                    Connections { target: window.store; function onChanged() { Qt.callLater(next.look); } }
                    text: coming ? qsTr("Next, at %1: %2").arg(Say.hour(coming.time)).arg(coming.text) : qsTr("Nothing with an hour from here on")
                    textFormat: Text.PlainText
                    color: coming ? Theme.text : Theme.dim
                    font.pixelSize: 13
                }
            }
            TaskList {
                id: day
                visible: page.day
                anchors { top: leaf.bottom; topMargin: 8; bottom: add.top; bottomMargin: 10 }
                width: leaf.width
                app: window
                kind: "today"
                key: window.today
                cards: true
                places: true
                plainDate: window.today
            }
            TaskList {
                id: tasks
                visible: ["all", "list", "label", "search"].includes(window.kind)
                anchors { top: parent.top; topMargin: 44; bottom: add.visible ? add.top : parent.bottom; bottomMargin: add.visible ? 10 : 0 }
                width: parent.width
                app: window
                kind: visible ? window.kind : ""
                key: window.key
                groups: window.kind === "all" || rows.doneIds.length > 0
                places: window.kind !== "list"
            }
            Board { visible: window.kind === "week"; anchors { fill: parent; topMargin: 44 } app: window }
            AddBar {
                id: add
                visible: window.kind !== "week" && window.kind !== "search"
                anchors.bottom: parent.bottom
                width: page.day ? leaf.width : parent.width
                app: window
                defaults: page.day ? { date: window.today } : window.kind === "list" ? { project: window.key } : window.kind === "label" ? { labels: [window.key] } : {}
            }
            Column { // nothing here
                readonly property var shown: page.day ? day : tasks
                visible: opacity > 0
                opacity: window.kind !== "week" && shown.count === 0 ? 1 : 0
                Behavior on opacity { enabled: !window.turning; NumberAnimation { duration: Theme.slow } }
                x: ((page.day ? leaf.width : parent.width) - width) / 2
                y: Math.max(150, parent.height * 0.42)
                width: Math.min(300, parent.width - 30)
                spacing: 10
                Glyph { anchors.horizontalCenter: parent.horizontalCenter; size: 40; name: window.kind === "search" ? "search" : page.day ? "light-mode" : "task-alt"; color: Theme.faint }
                Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; color: Theme.dim; font.pixelSize: 13; text: window.kind === "search" ? (window.key ? qsTr("Nothing found") : qsTr("In the text, the notes and the labels")) : page.day ? qsTr("Your day is free. What is due today shows up here.") : qsTr("No tasks here yet") }
            }
        }
        Details {
            visible: main.reveal > 0
            enabled: window.opened !== ""
            opacity: main.reveal
            anchors { top: parent.top; bottom: parent.bottom; topMargin: 38 }
            x: main.width - width + 40 * (1 - main.reveal)
            width: main.whole
            app: window
        }
    }
    WindowButtons { x: 18; y: 17.5; window: window }

    Rectangle { // the task that follows the mouse
        id: ghost
        visible: window.dragged !== null
        scale: visible ? 1 : 0.86
        Behavior on scale { NumberAnimation { duration: Theme.calm; easing.type: Easing.OutBack } }
        x: window.dragPoint.x - 24
        y: window.dragPoint.y - 18
        z: 40
        width: Math.min(260, carried.implicitWidth + 28)
        height: 36
        radius: 12
        color: Theme.popup
        border.color: Theme.accent
        Drag.active: visible
        Drag.hotSpot: Qt.point(24, 18)
        Text { id: carried; x: 14; width: parent.width - 28; anchors.verticalCenter: parent.verticalCenter; elide: Text.ElideRight; text: window.dragged?.text ?? ""; textFormat: Text.PlainText; color: Theme.text; font.pixelSize: 13 }
    }

    Toast { id: note; z: 30; lift: 56 }
    AskSheet { id: ask }
    DateSheet { id: dates; store: window.store }
    ListSheet { id: listSheet; app: window }
    PreferencesSheet { id: preferences; app: window }
    ImportSheet { id: files; app: window }
    Picker { id: picker }

    Repeater { // the edges resize the window
        model: window.filled ? [] : [Qt.TopEdge, Qt.BottomEdge, Qt.LeftEdge, Qt.RightEdge, Qt.TopEdge | Qt.LeftEdge, Qt.TopEdge | Qt.RightEdge, Qt.BottomEdge | Qt.LeftEdge, Qt.BottomEdge | Qt.RightEdge]
        MouseArea {
            required property int modelData
            readonly property bool atLeft: modelData & Qt.LeftEdge
            readonly property bool atRight: modelData & Qt.RightEdge
            readonly property bool atTop: modelData & Qt.TopEdge
            readonly property bool atBottom: modelData & Qt.BottomEdge
            readonly property bool corner: (atLeft || atRight) && (atTop || atBottom)
            readonly property int thick: corner ? 10 : 5
            x: atRight ? window.width - thick : atLeft ? 0 : 10
            y: atBottom ? window.height - thick : atTop ? 0 : 10
            width: atLeft || atRight ? thick : window.width - 20
            height: atTop || atBottom ? thick : window.height - 20
            cursorShape: !corner ? (atLeft || atRight ? Qt.SizeHorCursor : Qt.SizeVerCursor) : atLeft === atTop ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor
            onPressed: window.startSystemResize(modelData)
        }
    }
}
