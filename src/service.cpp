// SPDX-License-Identifier: GPL-3.0-or-later
#include "service.h"
#include "view.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QJsonDocument>

using namespace Qt::StringLiterals;

Service::Service(Tasks *store, Todoist *todoist, QObject *parent)
    : QObject(parent)
    , m_store(store)
    , m_todoist(todoist)
{
    connect(store, &Tasks::changed, this, &Service::Changed);
    connect(store, &Tasks::failed, this, &Service::Trouble);
    connect(todoist, &Todoist::changed, this, &Service::StatusChanged);
    connect(todoist, &Todoist::answered, this, &Service::Answered);
    connect(todoist, &Todoist::trouble, this, &Service::Trouble);
}

bool Service::claim()
{
    auto bus = QDBusConnection::sessionBus();
    // the object first: who starts the app over D-Bus calls it as soon as the name is there
    return bus.registerObject(u"/Tasks"_s, this, QDBusConnection::ExportScriptableContents) && bus.registerService(QStringLiteral(APP_ID));
}

QString Service::Today() const
{
    View view;
    view.setProperty("kind", u"today"_s);
    view.setStore(m_store);
    QJsonArray out;
    for (int i = 0; i < view.rowCount(); ++i) {
        const Task task = view.data(view.index(i), Qt::UserRole).value<Task>();
        const auto is = [&](int role) { return view.data(view.index(i), Qt::UserRole + role); };
        out << QJsonObject{{u"id"_s, task.id}, {u"text"_s, task.text}, {u"done"_s, task.done}, {u"created"_s, task.added}, {u"date"_s, task.date}, {u"time"_s, task.time},
                           {u"overdue"_s, is(1) == u"overdue"_s}, {u"place"_s, is(2).toString()}, {u"priority"_s, task.priority}, {u"repeats"_s, !task.repeat.isEmpty()},
                           {u"noted"_s, !task.notes.isEmpty()}, {u"labels"_s, QJsonArray::fromStringList(task.labels)}, {u"subs"_s, is(3).toInt()}, {u"subsDone"_s, is(4).toInt()}};
    }
    return QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact));
}

QString Service::Add(const QString &text)
{
    const QString id = m_store->addText(text, {{u"date"_s, QDate::currentDate().toString(Qt::ISODate)}});
    m_store->flush();
    return id;
}

void Service::SetDone(const QString &id, bool done)
{
    m_store->setDone(id, done);
    m_store->flush();
}

void Service::Remove(const QString &id)
{
    m_store->remove(id);
    m_store->flush();
}

void Service::Restore(const QString &id)
{
    m_store->restore(id);
    m_store->flush();
}

void Service::ClearDone()
{
    View view;
    view.setProperty("kind", u"today"_s);
    view.setStore(m_store);
    m_store->clearDone(view.doneIds());
    m_store->flush();
}

void Service::Show(const QString &id)
{
    // the bus starts the window when there is none
    auto call = QDBusMessage::createMethodCall(QStringLiteral(APP_ID) + u".Window"_s, u"/Window"_s, QStringLiteral(APP_ID) + u".Window"_s, u"Show"_s);
    QDBusConnection::sessionBus().asyncCall(call << id);
}

namespace
{
QJsonObject object(const QString &json)
{
    return QJsonDocument::fromJson(json.toUtf8()).object();
}

QString text(const QJsonObject &object)
{
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}
}

QString Service::State() const
{
    return text(m_store->state());
}

QString Service::Create(const QString &fields)
{
    const QString id = m_store->add(object(fields).toVariantMap());
    m_store->flush();
    return id;
}

void Service::Edit(const QString &id, const QString &fields)
{
    m_store->edit(id, object(fields).toVariantMap());
    m_store->flush();
}

void Service::Revert(const QString &task)
{
    m_store->revert(object(task));
    m_store->flush();
}

void Service::Forget(const QStringList &ids)
{
    m_store->clearDone(ids);
    m_store->flush();
}

QString Service::AddList(const QString &name, const QString &color)
{
    const QString id = m_store->addProject(name, color);
    m_store->flush();
    return id;
}

void Service::EditList(const QString &id, const QString &name, const QString &color)
{
    m_store->editProject(id, name, color);
    m_store->flush();
}

void Service::RemoveList(const QString &id)
{
    m_store->removeProject(id);
    m_store->flush();
}

QString Service::Export() const
{
    return QString::fromUtf8(QJsonDocument(m_store->exported()).toJson(QJsonDocument::Indented));
}

QString Service::Import(const QString &file, bool replace)
{
    const QJsonObject out = m_store->import(object(file), replace);
    m_store->flush();
    return text(out);
}

QString Service::Status() const
{
    static const QStringList states{u"off"_s, u"ready"_s, u"offline"_s, u"refused"_s, u"locked"_s}; // Todoist::State
    return text({{u"linked"_s, m_todoist->linked()}, {u"state"_s, states.value(m_todoist->state())}, {u"busy"_s, m_todoist->busy()}, {u"waiting"_s, m_todoist->waiting()}, {u"last"_s, m_todoist->last().toString(Qt::ISODate)}});
}

void Service::Connect(const QString &token)
{
    m_todoist->link(token);
}

void Service::Disconnect()
{
    m_todoist->unlink();
    m_store->flush();
}

void Service::Synchronize()
{
    m_todoist->sync();
}
