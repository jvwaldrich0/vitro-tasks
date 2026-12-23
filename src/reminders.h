// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "tasks.h"

// Tells when the hour of a task comes, and when the day turns.
class Reminders : public QObject
{
    Q_OBJECT

public:
    explicit Reminders(Tasks *store, QObject *parent = nullptr);
    static QList<Task> between(const QList<Task> &tasks, const QDateTime &after, const QDateTime &until);

Q_SIGNALS:
    void opened(const QString &id); // asked for

private Q_SLOTS:
    void acted(uint number, const QString &action);
    void closed(uint number, uint reason);

private:
    void look();
    void tell(const Task &task);

    Tasks *m_store;
    QTimer m_timer;
    QDateTime m_seen;
    QHash<uint, QString> m_shown; // notification -> task
};
