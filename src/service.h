// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "todoist.h"

// The tasks on the session bus: all of them for the window, today's for other programs, like Dynamic Island.
// What it answers to a change is already on the disk.
class Service : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.jvwaldrich0.VitroTasks")

public:
    explicit Service(Tasks *store, Todoist *todoist, QObject *parent = nullptr);
    bool claim(); // false when it is already running

public Q_SLOTS:
    Q_SCRIPTABLE QString Today() const; // [{id, text, done, created, date, time, overdue, place, priority (4 is the highest), repeats, noted, labels, subs, subsDone}] in JSON
    Q_SCRIPTABLE QString Add(const QString &text); // for today, unless the text says another day
    Q_SCRIPTABLE void SetDone(const QString &id, bool done);
    Q_SCRIPTABLE void Remove(const QString &id);
    Q_SCRIPTABLE void Restore(const QString &id); // for some seconds after Remove
    Q_SCRIPTABLE void ClearDone();
    Q_SCRIPTABLE void Show(const QString &id); // the window, on this task when there is one

    // For the window. What it says about a task is in JSON.
    Q_SCRIPTABLE QString State() const;
    Q_SCRIPTABLE QString Create(const QString &fields);
    Q_SCRIPTABLE void Edit(const QString &id, const QString &fields);
    Q_SCRIPTABLE void Revert(const QString &task);
    Q_SCRIPTABLE void Forget(const QStringList &ids); // done ones
    Q_SCRIPTABLE QString AddList(const QString &name, const QString &color);
    Q_SCRIPTABLE void EditList(const QString &id, const QString &name, const QString &color);
    Q_SCRIPTABLE void RemoveList(const QString &id);
    Q_SCRIPTABLE QString Export() const;
    Q_SCRIPTABLE QString Import(const QString &file, bool replace); // {tasks, lists, problem}

    Q_SCRIPTABLE QString Status() const; // of Todoist: {linked, state, busy, waiting, last}
    Q_SCRIPTABLE void Connect(const QString &token); // the answer is Answered
    Q_SCRIPTABLE void Disconnect();
    Q_SCRIPTABLE void Synchronize();

Q_SIGNALS:
    Q_SCRIPTABLE void Changed();
    Q_SCRIPTABLE void StatusChanged();
    Q_SCRIPTABLE void Answered(bool ok, const QString &text);
    Q_SCRIPTABLE void Trouble(const QString &text);

private:
    Tasks *m_store;
    Todoist *m_todoist;
};
