// SPDX-License-Identifier: GPL-3.0-or-later
pragma Singleton
import QtQuick

// Dates, rules and colors in words.
QtObject {
    function iso(date) { return Qt.formatDate(date, "yyyy-MM-dd"); }
    function date(text) { // "2026-12-23", at midnight of here
        const [y, m, d] = text.split("-").map(Number);
        return new Date(y, m - 1, d);
    }
    function ahead(days) {
        const now = new Date();
        return iso(new Date(now.getFullYear(), now.getMonth(), now.getDate() + days));
    }
    function capital(text) { return text.charAt(0).toUpperCase() + text.slice(1); }
    function weekday(text) { return capital(date(text).toLocaleDateString(Qt.locale(), "dddd").replace(/-feira$/, "")); }
    function day(text) {
        if (!text)
            return "";
        const days = Math.round((date(text) - date(ahead(0))) / 86400000);
        if (days === 0)
            return qsTr("Today");
        if (days === 1)
            return qsTr("Tomorrow");
        if (days === -1)
            return qsTr("Yesterday");
        if (days > 1 && days < 7)
            return weekday(text);
        const then = date(text), year = then.getFullYear() !== new Date().getFullYear();
        return then.toLocaleDateString(Qt.locale(), Locale.ShortFormat).length ? then.getDate() + " " + then.toLocaleDateString(Qt.locale(), "MMM").replace(".", "") + (year ? " " + then.getFullYear() : "") : text;
    }
    function hour(text) {
        const [h, m] = text.split(":").map(Number);
        return new Date(2000, 0, 1, h, m).toLocaleTimeString(Qt.locale(), Locale.ShortFormat);
    }
    function when(task) { return [day(task.date ?? ""), task.time ? hour(task.time) : ""].filter(t => t).join(", "); }
    function late(task) {
        if (!task.date || task.done)
            return false;
        const now = new Date();
        return task.date < ahead(0) || (task.date === ahead(0) && !!task.time && task.time < Qt.formatTime(now, "HH:mm"));
    }
    function repeat(text, rule) { // the rule as read by Tasks.rule()
        if (!text)
            return "";
        if (!rule.unit)
            return text;
        if (rule.monthDay)
            return qsTr("Every month on day %1").arg(rule.monthDay);
        if (rule.days.length === 5 && !rule.days.includes(6) && !rule.days.includes(7))
            return qsTr("Every weekday");
        if (rule.days.length)
            return qsTr("Every %1").arg(rule.days.map(d => Qt.locale().dayName(d % 7, Locale.ShortFormat).replace(".", "")).join(", "));
        const n = rule.every;
        switch (rule.unit) {
        case "w": return n === 1 ? qsTr("Every week") : qsTr("Every %1 weeks").arg(n);
        case "m": return n === 1 ? qsTr("Every month") : qsTr("Every %1 months").arg(n);
        case "y": return n === 1 ? qsTr("Every year") : qsTr("Every %1 years").arg(n);
        }
        return n === 1 ? qsTr("Every day") : qsTr("Every %1 days").arg(n);
    }
    function group(name) {
        return ({ overdue: qsTr("Overdue"), today: qsTr("Today"), tomorrow: qsTr("Tomorrow"), upcoming: qsTr("Upcoming"), someday: qsTr("Someday"), done: qsTr("Completed") })[name] ?? "";
    }
    function priority(value) { return [qsTr("No priority"), qsTr("Low priority"), qsTr("Medium priority"), qsTr("High priority")][value - 1]; }
    function flag(value) { return [Theme.faint, "#4180ff", Theme.warning, Theme.danger][value - 1]; }
}
