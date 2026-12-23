// SPDX-License-Identifier: GPL-3.0-or-later
#include "mirror.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QFile>
#include <QJsonDocument>
#include <QMetaProperty>
#include <QSaveFile>

using namespace Qt::StringLiterals;

namespace
{
const QString Name = QStringLiteral(APP_ID), Path = u"/Tasks"_s;
constexpr qint64 Most = 50'000'000; // bytes of a file to import

QJsonObject object(const QString &json)
{
    return QJsonDocument::fromJson(json.toUtf8()).object();
}

QString text(const QJsonObject &object)
{
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}
}

Mirror::Mirror(QObject *parent)
    : Tasks({}, parent)
{
    auto bus = QDBusConnection::sessionBus();
    bus.connect(Name, Path, Name, u"Changed"_s, this, SLOT(refresh()));
    auto *watcher = new QDBusServiceWatcher(Name, bus, QDBusServiceWatcher::WatchForRegistration, this);
    connect(watcher, &QDBusServiceWatcher::serviceRegistered, this, &Mirror::refresh);
}

QString Mirror::call(const QString &method, const QVariantList &arguments, bool *ok)
{
    auto message = QDBusMessage::createMethodCall(Name, Path, Name, method);
    message.setArguments(arguments);
    const QDBusMessage reply = QDBusConnection::sessionBus().call(message, QDBus::Block, 8000);
    *ok = reply.type() == QDBusMessage::ReplyMessage;
    return reply.arguments().value(0).toString();
}

void Mirror::refresh()
{
    bool ok;
    const QString now = call(u"State"_s, {}, &ok);
    if (!ok)
        return Q_EMIT failed(tr("The service that keeps the tasks doesn't answer."));
    if (now == m_state) // it also tells of what was done from here
        return;
    m_state = now;
    setState(object(now));
    Q_EMIT changed();
}

QString Mirror::ask(const QString &method, const QVariantList &arguments)
{
    bool ok;
    const QString out = call(method, arguments, &ok);
    if (!ok)
        Q_EMIT failed(tr("The service that keeps the tasks doesn't answer. This change wasn't made."));
    else
        refresh();
    return out;
}

QString Mirror::add(const QVariantMap &fields)
{
    return ask(u"Create"_s, {text(QJsonObject::fromVariantMap(fields))});
}

void Mirror::edit(const QString &id, const QVariantMap &fields)
{
    // the details keep what was typed very often, mostly without a change
    const QVariant now = task(id);
    if (const Task *task = get_if<Task>(&now); !task || std::all_of(fields.keyValueBegin(), fields.keyValueEnd(), [&](const auto &field) {
            const int i = Task::staticMetaObject.indexOfProperty(field.first.toLatin1().constData());
            return i >= 0 && Task::staticMetaObject.property(i).readOnGadget(task) == field.second;
        }))
        return;
    ask(u"Edit"_s, {id, text(QJsonObject::fromVariantMap(fields))});
}

void Mirror::setDone(const QString &id, bool done)
{
    ask(u"SetDone"_s, {id, done});
}

void Mirror::remove(const QString &id)
{
    ask(u"Remove"_s, {id});
}

void Mirror::restore(const QString &id)
{
    ask(u"Restore"_s, {id});
}

void Mirror::revert(const QVariant &before)
{
    const Task task = before.value<Task>();
    QJsonObject out;
    for (int i = 0; i < Task::staticMetaObject.propertyCount(); ++i)
        out.insert(QLatin1String(Task::staticMetaObject.property(i).name()), QJsonValue::fromVariant(Task::staticMetaObject.property(i).readOnGadget(&task)));
    ask(u"Revert"_s, {text(out)});
}

void Mirror::clearDone(const QStringList &ids)
{
    ask(u"Forget"_s, {ids});
}

QString Mirror::addProject(const QString &name, const QString &color)
{
    return ask(u"AddList"_s, {name, color});
}

void Mirror::editProject(const QString &id, const QString &name, const QString &color)
{
    ask(u"EditList"_s, {id, name, color});
}

void Mirror::removeProject(const QString &id)
{
    ask(u"RemoveList"_s, {id});
}

QString Mirror::exportTo(const QUrl &to)
{
    bool ok;
    const QByteArray all = call(u"Export"_s, {}, &ok).toUtf8();
    if (!ok || all.isEmpty())
        return tr("The service that keeps the tasks doesn't answer.");
    QSaveFile file(to.toLocalFile());
    if (!file.open(QIODevice::WriteOnly) || file.write(all) != all.size() || !file.commit())
        return tr("The file couldn't be written: %1").arg(file.errorString());
    return {};
}

QVariantMap Mirror::look(const QUrl &from)
{
    m_file.clear();
    QFile file(from.toLocalFile());
    if (!file.open(QIODevice::ReadOnly))
        return {{u"problem"_s, tr("The file couldn't be read: %1").arg(file.errorString())}};
    if (file.size() > Most)
        return {{u"problem"_s, tr("This isn't a file of Vitro Tasks.")}};
    const QByteArray all = file.readAll();
    // tried on an empty store: what it says is what would come
    Tasks trial({});
    const QVariantMap out = trial.import(QJsonDocument::fromJson(all).object(), false).toVariantMap();
    if (!out.contains(u"problem"_s))
        m_file = QString::fromUtf8(all);
    return out;
}

QVariantMap Mirror::bring(bool replace)
{
    const QString file = std::exchange(m_file, {});
    const QVariantMap out = object(ask(u"Import"_s, {file, replace})).toVariantMap();
    return out;
}

Link::Link(QObject *parent)
    : QObject(parent)
{
    auto bus = QDBusConnection::sessionBus();
    bus.connect(Name, Path, Name, u"StatusChanged"_s, this, SLOT(refresh()));
    bus.connect(Name, Path, Name, u"Answered"_s, this, SIGNAL(answered(bool, QString)));
    bus.connect(Name, Path, Name, u"Trouble"_s, this, SIGNAL(trouble(QString)));
    auto *watcher = new QDBusServiceWatcher(Name, bus, QDBusServiceWatcher::WatchForRegistration, this);
    connect(watcher, &QDBusServiceWatcher::serviceRegistered, this, &Link::refresh);
}

void Link::refresh()
{
    bool ok;
    const QJsonObject now = object(Mirror::call(u"Status"_s, {}, &ok));
    if (!ok || now == m_now)
        return;
    m_now = now;
    Q_EMIT changed();
}

void Link::link(const QString &token)
{
    bool ok;
    Mirror::call(u"Connect"_s, {token}, &ok);
    if (!ok)
        Q_EMIT answered(false, tr("The service that keeps the tasks doesn't answer."));
}

void Link::unlink()
{
    bool ok;
    Mirror::call(u"Disconnect"_s, {}, &ok);
}

void Link::sync()
{
    bool ok;
    Mirror::call(u"Synchronize"_s, {}, &ok);
}
