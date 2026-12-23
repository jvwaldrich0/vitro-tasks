// SPDX-License-Identifier: GPL-3.0-or-later
#include "todoist.h"

#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <qt6keychain/keychain.h>

using namespace Qt::StringLiterals;

namespace
{
constexpr auto Every = 120; // seconds between two looks
template<typename Job>
Job *wallet(QObject *parent)
{
    auto *job = new Job(u"vitro-tasks"_s, parent);
    job->setKey(u"todoist"_s);
    job->setInsecureFallback(false); // never in a plain file
    return job;
}
}

Todoist::Todoist(Tasks *store, const QUrl &server, const QString &token, QObject *parent)
    : QObject(parent)
    , m_store(store)
    , m_server(server.isEmpty() ? QUrl(u"https://api.todoist.com/api/v1/sync"_s) : server)
    , m_wallet(server.isEmpty())
    , m_token(token)
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &Todoist::sync);
    connect(store, &Tasks::queued, this, [this] {
        m_again = m_busy;
        if (m_state == Ready && !m_busy)
            later(1);
        Q_EMIT changed();
    });
}

void Todoist::set(State state)
{
    m_state = state;
    Q_EMIT changed();
}

void Todoist::later(int seconds)
{
    m_timer.start(seconds * 1000);
}

void Todoist::start()
{
    if (!linked())
        return;
    if (!m_token.isEmpty() || !m_wallet) {
        set(Ready);
        return sync();
    }
    auto *job = wallet<QKeychain::ReadPasswordJob>(this);
    connect(job, &QKeychain::Job::finished, this, [this, job] {
        m_token = job->textData();
        if (m_token.isEmpty())
            return set(job->error() == QKeychain::EntryNotFound ? Refused : Locked);
        set(Ready);
        sync();
    });
    job->start();
}

void Todoist::request(const QString &token, const QString &syncToken, const QJsonArray &commands, const std::function<void(int, const QJsonObject &)> &done)
{
    QNetworkRequest request(m_server);
    request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/x-www-form-urlencoded"_s);
    request.setRawHeader("Authorization", "Bearer " + token.toUtf8());
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy); // the token goes nowhere else
    request.setTransferTimeout(std::chrono::seconds(30));
    QByteArray form = "sync_token=" + QUrl::toPercentEncoding(syncToken) + "&resource_types=" + QUrl::toPercentEncoding(u"[\"items\",\"projects\",\"user\"]"_s);
    if (!commands.isEmpty())
        form += "&commands=" + QUrl::toPercentEncoding(QString::fromUtf8(QJsonDocument(commands).toJson(QJsonDocument::Compact)));
    m_busy = true;
    Q_EMIT changed();
    QNetworkReply *reply = m_net.post(request, form);
    connect(reply, &QNetworkReply::finished, this, [this, reply, done] {
        reply->deleteLater();
        m_busy = false;
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QJsonObject answer = QJsonDocument::fromJson(reply->readAll()).object();
        done(code == 200 && !answer.contains("sync_token"_L1) ? 0 : code, answer);
        Q_EMIT changed();
    });
}

void Todoist::link(const QString &given)
{
    const QString token = given.simplified();
    if (m_busy || token.isEmpty())
        return;
    request(token, u"*"_s, {}, [this, token](int code, const QJsonObject &answer) {
        if (code == 401 || code == 403)
            return Q_EMIT answered(false, tr("Todoist doesn't know this token."));
        const QString user = answer.value("user"_L1).toObject().value("id"_L1).toVariant().toString();
        if (code != 200 || user.isEmpty())
            return Q_EMIT answered(false, tr("Todoist didn't answer. Try again in a moment."));
        if (linked() && m_store->user() != user)
            return Q_EMIT answered(false, tr("This token is of another account. Disconnect this one first."));
        const auto go = [this, token, user, answer] {
            m_token = token;
            if (!linked())
                m_store->link(user);
            m_store->apply(answer, {});
            m_last = QDateTime::currentDateTime();
            m_wait = 0;
            set(Ready);
            Q_EMIT answered(true, {});
            sync(); // what was already here
        };
        if (!m_wallet)
            return go();
        auto *job = wallet<QKeychain::WritePasswordJob>(this);
        job->setTextData(token);
        connect(job, &QKeychain::Job::finished, this, [this, job, go] {
            if (job->error())
                return Q_EMIT answered(false, tr("The wallet of the system didn't keep the token: %1").arg(job->errorString()));
            go();
        });
        job->start();
    });
}

void Todoist::unlink()
{
    m_timer.stop();
    m_token.clear();
    m_store->unlink();
    if (m_wallet)
        wallet<QKeychain::DeletePasswordJob>(this)->start();
    set(Off);
}

void Todoist::sync()
{
    if (!linked() || m_state == Refused)
        return;
    if (m_token.isEmpty())
        return start();
    if (m_busy) {
        m_again = true;
        return;
    }
    m_timer.stop();
    m_again = false;
    const QJsonArray commands = m_store->batch();
    QStringList sent;
    for (const auto &command : commands)
        sent << command.toObject().value("uuid"_L1).toString();
    const QString token = m_token;
    request(token, m_store->syncToken(), commands, [this, sent, token](int code, const QJsonObject &answer) {
        if (token != m_token || !linked())
            return; // disconnected meanwhile
        if (code == 401 || code == 403) {
            m_token.clear();
            return set(Refused);
        }
        if (code != 200) {
            m_wait = qBound(10, m_wait * 2, 300);
            later(m_wait);
            return set(Offline);
        }
        m_wait = 0;
        m_last = QDateTime::currentDateTime();
        const int before = m_store->waiting();
        const QString refused = m_store->apply(answer, sent);
        if (!refused.isEmpty())
            Q_EMIT trouble(tr("Todoist refused a change: %1").arg(refused));
        set(Ready);
        const int left = m_store->waiting();
        // more to send, or a deletion that waits for its undo
        later(!refused.isEmpty() || m_again || (left && left < before) ? 1 : left ? Tasks::Hold : Every);
    });
}
