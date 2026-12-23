// SPDX-License-Identifier: GPL-3.0-or-later
import QtCore
import QtQuick
import QtQuick.Dialogs

// The tasks to a file, and from one.
Sheet {
    id: sheet
    required property var app
    property var inside: ({}) // what the file has: { tasks, lists }
    readonly property bool replaces: !app.todoist.linked && (app.store.counts.all > 0 || app.store.projects.length > 1)
    readonly property url documents: StandardPaths.writableLocation(StandardPaths.DocumentsLocation)
    glyph: "download"
    light: true
    title: qsTr("Import tasks")
    subtitle: qsTr("In the file: %1 tasks, %2 lists").arg(inside.tasks ?? 0).arg(inside.lists ?? 0)

    function save() {
        out.selectedFile = documents + "/vitro-tasks-" + Say.ahead(0) + ".json";
        out.open();
    }
    function load() { from.open(); }
    function bring(replace) {
        open = false;
        const done = app.store.bring(replace);
        if (done.tasks !== undefined || done.problem)
            app.toast(done.problem ?? qsTr("Imported: %1 tasks").arg(done.tasks), done.problem ? "error" : "task-alt");
    }
    onAccepted: bring(false)
    FileDialog {
        id: out
        currentFolder: sheet.documents
        title: qsTr("Export tasks")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        nameFilters: [qsTr("Tasks (*.json)")]
        onAccepted: {
            const problem = sheet.app.store.exportTo(selectedFile);
            sheet.app.toast(problem || qsTr("Tasks exported"), problem ? "error" : "task-alt");
        }
    }
    FileDialog {
        id: from
        currentFolder: sheet.documents
        title: qsTr("Import tasks")
        nameFilters: [qsTr("Tasks (*.json)")]
        onAccepted: {
            const found = sheet.app.store.look(selectedFile);
            if (found.problem)
                return sheet.app.toast(found.problem, "error");
            sheet.inside = found;
            sheet.open = true;
        }
    }
    Text {
        width: parent.width
        wrapMode: Text.Wrap
        lineHeight: 1.12
        text: qsTr("Adding keeps what is here and brings only what is missing.") + (sheet.replaces ? " " + qsTr("Replacing takes everything from here out, after a copy of it.") : sheet.app.todoist.linked ? " " + qsTr("What comes goes to Todoist too.") : "")
        color: Theme.text
        font.pixelSize: 13
    }
    buttons: [
        PillButton { text: qsTr("Cancel"); onClicked: sheet.dismiss() },
        PillButton { visible: sheet.replaces; danger: true; text: qsTr("Replace everything"); onClicked: sheet.bring(true) },
        PillButton { primary: true; text: qsTr("Add to mine"); onClicked: sheet.bring(false) }
    ]
}
