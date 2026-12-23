// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "tasks.h"

#include <QNetworkAccessManager>
#include <QUrl>

// Keeps the tasks the same here and in Todoist. The token of the person stays in the wallet of the system.
class Todoist : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("one for the whole app")
    Q_PROPERTY(State state READ state NOTIFY changed)
    Q_PROPERTY(bool linked READ linked NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(int waiting READ waiting NOTIFY changed) // changes that Todoist doesn't have yet
    Q_PROPERTY(QDateTime last MEMBER m_last NOTIFY changed)

public:
    enum State { Off, Ready, Offline, Refused, Locked }; // Refused: the token no longer works; Locked: the wallet didn't give it
    Q_ENUM(State)
    // server and token are only given by the tests, which have no wallet
    explicit Todoist(Tasks *store, const QUrl &server = {}, const QString &token = {}, QObject *parent = nullptr);
    State state() const { return m_state; }
    bool linked() const { return m_store->linked(); }
    bool busy() const { return m_busy; }
    int waiting() const { return m_store->waiting(); }

    Q_INVOKABLE void start(); // with the token of the wallet
    Q_INVOKABLE void link(const QString &token);
    Q_INVOKABLE void unlink();
    Q_INVOKABLE void sync();

Q_SIGNALS:
    void changed();
    void answered(bool ok, const QString &text); // to link()
    void trouble(const QString &text);

private:
    void request(const QString &token, const QString &syncToken, const QJsonArray &commands, const std::function<void(int, const QJsonObject &)> &done);
    void set(State state);
    void later(int seconds);

    Tasks *m_store;
    QUrl m_server;
    bool m_wallet;
    QString m_token;
    QNetworkAccessManager m_net;
    QTimer m_timer;
    QDateTime m_last;
    State m_state = Off;
    bool m_busy = false, m_again = false;
    int m_wait = 0; // seconds until the next try after an error
};
