// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "tasks.h"

// Today's tasks for other programs of the desktop, like Dynamic Island. See README.md.
class Service : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.jvwaldrich0.VitroTasks")

public:
    explicit Service(Tasks *store, QObject *parent = nullptr);
    bool claim(); // false when the app is already running

public Q_SLOTS:
    Q_SCRIPTABLE QString Today() const; // [{id, text, done, created, date, time, overdue, place, priority (4 is the highest), repeats, noted, labels, subs, subsDone}] in JSON
    Q_SCRIPTABLE QString Add(const QString &text); // for today, unless the text says another day
    Q_SCRIPTABLE void SetDone(const QString &id, bool done);
    Q_SCRIPTABLE void Remove(const QString &id);
    Q_SCRIPTABLE void Restore(const QString &id); // for some seconds after Remove
    Q_SCRIPTABLE void ClearDone();
    Q_SCRIPTABLE void Show(const QString &id); // the window, on this task when there is one

Q_SIGNALS:
    Q_SCRIPTABLE void Changed();
    void shown(const QString &id);

private:
    Tasks *m_store;
};
