// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "tasks.h"

#include <QUrl>
#include <QVariantMap>

// The tasks of the service, as the window sees them. It reads here and changes there.
class Mirror : public Tasks
{
    Q_OBJECT

public:
    explicit Mirror(QObject *parent = nullptr);
    static QString call(const QString &method, const QVariantList &arguments, bool *ok); // starts the service if it has to

    QString add(const QVariantMap &fields) override;
    void edit(const QString &id, const QVariantMap &fields) override;
    void setDone(const QString &id, bool done) override;
    void remove(const QString &id) override;
    void restore(const QString &id) override;
    void revert(const QVariant &before) override;
    void clearDone(const QStringList &ids) override;
    QString addProject(const QString &name, const QString &color) override;
    void editProject(const QString &id, const QString &name, const QString &color) override;
    void removeProject(const QString &id) override;

    Q_INVOKABLE QString exportTo(const QUrl &file); // the problem, when there is one
    Q_INVOKABLE QVariantMap look(const QUrl &file); // what is in it, before bring(): {tasks, lists, problem}
    Q_INVOKABLE QVariantMap bring(bool replace); // {tasks, lists, problem}

public Q_SLOTS:
    void refresh();

private:
    QString ask(const QString &method, const QVariantList &arguments = {});
    QString m_state, m_file; // m_file: what look() read
};

// Todoist, which only the service talks to.
class Link : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY changed) // off, ready, offline, refused (the token no longer works) or locked (the wallet didn't give it)
    Q_PROPERTY(bool linked READ linked NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(int waiting READ waiting NOTIFY changed) // changes that Todoist doesn't have yet
    Q_PROPERTY(QDateTime last READ last NOTIFY changed)

public:
    explicit Link(QObject *parent = nullptr);
    QString state() const { return m_now.value(QStringLiteral("state")).toString(QStringLiteral("off")); }
    bool linked() const { return m_now.value(QStringLiteral("linked")).toBool(); }
    bool busy() const { return m_now.value(QStringLiteral("busy")).toBool(); }
    int waiting() const { return m_now.value(QStringLiteral("waiting")).toInt(); }
    QDateTime last() const { return QDateTime::fromString(m_now.value(QStringLiteral("last")).toString(), Qt::ISODate); }

    Q_INVOKABLE void link(const QString &token); // the answer is answered()
    Q_INVOKABLE void unlink();
    Q_INVOKABLE void sync();

public Q_SLOTS:
    void refresh();

Q_SIGNALS:
    void changed();
    void answered(bool ok, const QString &text);
    void trouble(const QString &text);

private:
    QJsonObject m_now;
};
