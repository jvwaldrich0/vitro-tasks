// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "tasks.h"

#include <QAbstractListModel>
#include <QPointer>

// The rows of one page, in order. It changes row by row, so that a list keeps its place and can animate.
class View : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Tasks *store MEMBER m_store WRITE setStore NOTIFY asked)
    Q_PROPERTY(QString kind MEMBER m_kind NOTIFY asked) // today, day, all, list, label or search
    Q_PROPERTY(QString key MEMBER m_key NOTIFY asked) // the date, the id of the list, the label or the words
    Q_PROPERTY(int count READ count NOTIFY counted)
    Q_PROPERTY(QStringList doneIds READ doneIds NOTIFY counted)

public:
    struct Row {
        Task task;
        QString group; // overdue, today, tomorrow, upcoming, someday or done
        QString place; // the name of its list
        int subs = 0, subsDone = 0;
        bool operator==(const Row &) const = default;
    };
    explicit View(QObject *parent = nullptr);
    void setStore(Tasks *store);
    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : m_rows.size(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    int count() const { return m_rows.size(); }
    QStringList doneIds() const;

Q_SIGNALS:
    void asked();
    void counted();

private:
    void refresh();
    QList<Row> rows() const;

    QPointer<Tasks> m_store;
    QString m_kind, m_key;
    QList<Row> m_rows;
};
