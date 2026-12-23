// SPDX-License-Identifier: GPL-3.0-or-later
#include "reminders.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QLocale>
#include <QSettings>

using namespace Qt::StringLiterals;

namespace
{
const QString Name = u"org.freedesktop.Notifications"_s, Path = u"/org/freedesktop/Notifications"_s;
}

Reminders::Reminders(Tasks *store, QObject *parent)
    : QObject(parent)
    , m_store(store)
{
    // what came while the app wasn't there, but not of days ago
    m_seen = qBound(QDateTime::currentDateTime().addSecs(-12 * 3600), QSettings().value(u"reminded"_s, QDateTime::currentDateTime()).toDateTime(), QDateTime::currentDateTime());
    auto bus = QDBusConnection::sessionBus();
    bus.connect(Name, Path, Name, u"ActionInvoked"_s, this, SLOT(acted(uint, QString)));
    bus.connect(Name, Path, Name, u"NotificationClosed"_s, this, SLOT(closed(uint, uint)));
    connect(&m_timer, &QTimer::timeout, this, &Reminders::look);
    m_timer.start(15'000); // looking often is simpler than a timer that has to survive the computer sleeping
    look();
}

QList<Task> Reminders::between(const QList<Task> &tasks, const QDateTime &after, const QDateTime &until)
{
    QList<Task> out;
    for (const Task &task : tasks) {
        if (task.done || task.gone || task.date.isEmpty() || task.time.isEmpty())
            continue;
        const QDateTime when(QDate::fromString(task.date, Qt::ISODate), QTime::fromString(task.time, u"HH:mm"_s));
        if (when > after && when <= until)
            out << task;
    }
    return out;
}

void Reminders::look()
{
    const QDateTime now = QDateTime::currentDateTime();
    const auto due = between(m_store->all(), m_seen, now);
    for (const Task &task : due)
        tell(task);
    if (m_seen.date() != now.date())
        Q_EMIT m_store->changed(); // today is another day
    if (!due.isEmpty() || m_seen.secsTo(now) >= 60 || now < m_seen || m_seen.date() != now.date() || !QSettings().contains(u"reminded"_s))
        QSettings().setValue(u"reminded"_s, now);
    m_seen = now;
}

void Reminders::tell(const Task &task)
{
    auto call = QDBusMessage::createMethodCall(Name, Path, Name, u"Notify"_s);
    QStringList body{QLocale().toString(QTime::fromString(task.time, u"HH:mm"_s), QLocale::ShortFormat)};
    if (task.project != QLatin1String(Tasks::Inbox))
        body << m_store->projectName(task.project);
    const QStringList actions{u"default"_s, tr("Open"), u"done"_s, tr("Complete"), u"later"_s, tr("In 1 hour")};
    call << u"Vitro Tasks"_s << 0u << QStringLiteral(APP_ID) << task.text << body.join(u" · "_s).toHtmlEscaped() << actions << QVariantMap{{u"desktop-entry"_s, QStringLiteral(APP_ID)}, {u"urgency"_s, QVariant::fromValue(uchar(1))}} << 0;
    auto *watch = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watch, &QDBusPendingCallWatcher::finished, this, [this, watch, id = task.id] {
        const QDBusPendingReply<uint> reply = *watch;
        if (reply.isValid())
            m_shown.insert(reply.value(), id);
        watch->deleteLater();
    });
}

void Reminders::acted(uint number, const QString &action)
{
    const QString id = m_shown.value(number);
    if (id.isEmpty())
        return;
    if (action == "done"_L1) {
        m_store->setDone(id, true);
    } else if (action == "later"_L1) {
        const QDateTime then = QDateTime::currentDateTime().addSecs(3600);
        m_store->edit(id, {{u"date"_s, then.date().toString(Qt::ISODate)}, {u"time"_s, then.time().toString(u"HH:mm"_s)}});
    } else {
        Q_EMIT opened(id);
    }
}

void Reminders::closed(uint number, uint)
{
    m_shown.remove(number);
}
