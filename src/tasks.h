// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <QVariantMap>
#include <QtQmlIntegration/qqmlintegration.h>

struct Task {
    Q_GADGET
    Q_PROPERTY(QString id MEMBER id) // of this computer, never changes
    Q_PROPERTY(QString rid MEMBER rid) // in Todoist, empty until it gets there
    Q_PROPERTY(QString text MEMBER text)
    Q_PROPERTY(QString notes MEMBER notes)
    Q_PROPERTY(QString project MEMBER project)
    Q_PROPERTY(QString parent MEMBER parent)
    Q_PROPERTY(QStringList labels MEMBER labels)
    Q_PROPERTY(QString date MEMBER date) // YYYY-MM-DD
    Q_PROPERTY(QString time MEMBER time) // HH:MM
    Q_PROPERTY(QString repeat MEMBER repeat) // the rule as Todoist writes it
    Q_PROPERTY(QString lang MEMBER lang)
    Q_PROPERTY(int priority MEMBER priority) // 4 is the highest
    Q_PROPERTY(int order MEMBER order)
    Q_PROPERTY(bool done MEMBER done)
    Q_PROPERTY(QString doneOn MEMBER doneOn) // YYYY-MM-DD
    Q_PROPERTY(QString doneWith MEMBER doneWith) // the parent that took it along
    Q_PROPERTY(bool gone MEMBER gone) // deleted, while it can still come back
    Q_PROPERTY(double added MEMBER added)
public:
    QString id, rid, text, notes, project, parent, date, time, repeat, lang, doneOn, doneWith;
    QStringList labels;
    int priority = 1, order = 0;
    bool done = false, gone = false;
    double added = 0;
    bool operator==(const Task &) const = default;
};

struct Project {
    Q_GADGET
    Q_PROPERTY(QString id MEMBER id)
    Q_PROPERTY(QString rid MEMBER rid)
    Q_PROPERTY(QString name MEMBER name)
    Q_PROPERTY(QString color MEMBER color) // the name that Todoist gives it
    Q_PROPERTY(int order MEMBER order)
public:
    QString id, rid, name, color;
    int order = 0;
    bool operator==(const Project &) const = default;
};

// The tasks and lists, in a file of this computer, and what Todoist hasn't been told yet.
// The service has the one with the file; the window has a Mirror of it, which has none.
class Tasks : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("one for the whole app")
    Q_PROPERTY(QVariantList projects READ projects NOTIFY changed) // [{id, name, color, count}], the inbox first
    Q_PROPERTY(QVariantList labels READ labels NOTIFY changed) // [{name, count}]
    Q_PROPERTY(QVariantMap counts READ counts NOTIFY changed) // {today, overdue, week, all}

public:
    static constexpr auto Inbox = "inbox";
    explicit Tasks(const QString &file, QObject *parent = nullptr); // without a file it is only in memory
    ~Tasks() override;

    const QList<Task> &all() const { return m_tasks; }
    QString projectName(const QString &id) const;
    QVariantList projects() const;
    QVariantList labels() const;
    QVariantMap counts() const;

    Q_INVOKABLE QVariant task(const QString &id) const; // null when it is gone
    Q_INVOKABLE QVariantList subtasks(const QString &id) const;
    Q_INVOKABLE QVariantMap read(const QString &text) const; // finds the date and the rest in it
    Q_INVOKABLE QVariantMap rule(const QString &repeat) const; // {unit, every, days, monthDay}, empty when it isn't understood
    Q_INVOKABLE virtual QString add(const QVariantMap &fields);
    Q_INVOKABLE QString addText(const QString &text, const QVariantMap &defaults);
    Q_INVOKABLE virtual void edit(const QString &id, const QVariantMap &fields);
    Q_INVOKABLE virtual void setDone(const QString &id, bool done);
    Q_INVOKABLE virtual void remove(const QString &id);
    Q_INVOKABLE virtual void restore(const QString &id);
    Q_INVOKABLE virtual void revert(const QVariant &before); // back to how task() gave it
    Q_INVOKABLE virtual void clearDone(const QStringList &ids); // from this computer; Todoist keeps its history
    Q_INVOKABLE virtual QString addProject(const QString &name, const QString &color);
    Q_INVOKABLE virtual void editProject(const QString &id, const QString &name, const QString &color);
    Q_INVOKABLE virtual void removeProject(const QString &id); // with its tasks

    QJsonObject state() const; // all there is
    void setState(const QJsonObject &all);
    void flush(); // what changed is on the disk when it returns

    // A file for the person: the tasks and lists, without what is between this computer and Todoist.
    QJsonObject exported() const;
    // Adds what isn't here yet, or takes the place of everything. {tasks, lists, problem}
    QJsonObject import(const QJsonObject &file, bool replace);
    QString backups() const; // the folder of the copies
    void backup(); // one for each day, the last Copies of them
    static constexpr int Copies = 14;

    // Todoist
    bool linked() const { return !m_user.isEmpty(); }
    QString user() const { return m_user; }
    QString syncToken() const { return m_sync; }
    int waiting() const { return m_queue.size(); }
    void link(const QString &user); // from now on everything goes there, what is already here too
    void unlink(); // forgets what is in Todoist
    QJsonArray batch(); // the next commands, with the ids that Todoist knows
    QString apply(const QJsonObject &response, const QStringList &sent); // returns what it refused
    static constexpr int Hold = 20; // seconds in which a deletion can be undone

Q_SIGNALS:
    void changed();
    void queued();
    void failed(const QString &text);

private:
    Task *find(const QString &id);
    const Task *find(const QString &id) const { return const_cast<Tasks *>(this)->find(id); }
    Project *findProject(const QString &id);
    QList<Task *> children(const QString &id);
    void queue(const QString &type, const QString &id, QJsonObject args = {}, int hold = 0);
    void queueAdd(const Task &task);
    void offer(); // to Todoist, what it doesn't have
    bool write(const QString &path, const QJsonObject &what);
    bool pending(const QString &id) const;
    QJsonValue due(const Task &task) const;
    void load();
    void save();
    void touch();

    QString m_known; // the account that the rids are of
    QString m_file, m_user, m_sync = QStringLiteral("*");
    QList<Task> m_tasks;
    QList<Project> m_projects; // the inbox is one of them
    QJsonArray m_queue; // [{type, uuid, args, temp_id, sent, after}], with the ids of this computer
    QTimer m_saving;
};
