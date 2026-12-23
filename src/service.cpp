// SPDX-License-Identifier: GPL-3.0-or-later
#include "service.h"
#include "view.h"

#include <QDBusConnection>
#include <QJsonDocument>

using namespace Qt::StringLiterals;

Service::Service(Tasks *store, QObject *parent)
    : QObject(parent)
    , m_store(store)
{
    connect(store, &Tasks::changed, this, &Service::Changed);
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
    return m_store->addText(text, {{u"date"_s, QDate::currentDate().toString(Qt::ISODate)}});
}

void Service::SetDone(const QString &id, bool done)
{
    m_store->setDone(id, done);
}

void Service::Remove(const QString &id)
{
    m_store->remove(id);
}

void Service::Restore(const QString &id)
{
    m_store->restore(id);
}

void Service::ClearDone()
{
    View view;
    view.setProperty("kind", u"today"_s);
    view.setStore(m_store);
    m_store->clearDone(view.doneIds());
}

void Service::Show(const QString &id)
{
    Q_EMIT shown(id);
}
