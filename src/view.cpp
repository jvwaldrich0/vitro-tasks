// SPDX-License-Identifier: GPL-3.0-or-later
#include "view.h"

#include <QHash>
#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
QString plain(const QString &text) // for searching
{
    QString out;
    for (const QChar c : text.normalized(QString::NormalizationForm_D))
        if (c.category() != QChar::Mark_NonSpacing)
            out += c.toLower();
    return out;
}
}

View::View(QObject *parent)
    : QAbstractListModel(parent)
{
    connect(this, &View::asked, this, &View::refresh);
}

void View::setStore(Tasks *store)
{
    if (store == m_store)
        return;
    if (m_store)
        m_store->disconnect(this);
    m_store = store;
    if (store)
        connect(store, &Tasks::changed, this, &View::refresh);
    Q_EMIT asked();
}

QHash<int, QByteArray> View::roleNames() const
{
    return {{Qt::UserRole, "task"}, {Qt::UserRole + 1, "group"}, {Qt::UserRole + 2, "place"}, {Qt::UserRole + 3, "subs"}, {Qt::UserRole + 4, "subsDone"}};
}

QVariant View::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const Row &row = m_rows.at(index.row());
    switch (role - Qt::UserRole) {
    case 0:
        return QVariant::fromValue(row.task);
    case 1:
        return row.group;
    case 2:
        return row.place;
    case 3:
        return row.subs;
    case 4:
        return row.subsDone;
    }
    return {};
}

QStringList View::doneIds() const
{
    QStringList out;
    for (const Row &row : m_rows)
        if (row.task.done)
            out << row.task.id;
    return out;
}

QList<View::Row> View::rows() const
{
    QList<Row> out;
    if (!m_store || m_kind.isEmpty())
        return out;
    const QDate now = QDate::currentDate();
    const QString today = now.toString(Qt::ISODate), tomorrow = now.addDays(1).toString(Qt::ISODate), wanted = plain(m_key).simplified();
    QHash<QString, std::pair<int, int>> subs;
    for (const Task &task : m_store->all())
        if (!task.parent.isEmpty() && !task.gone) {
            ++subs[task.parent].first;
            subs[task.parent].second += task.done;
        }
    for (const Task &task : m_store->all()) {
        if (task.gone)
            continue;
        const bool dated = !task.date.isEmpty(), top = task.parent.isEmpty();
        QString group = task.done ? u"done"_s : !dated ? u"someday"_s : task.date < today ? u"overdue"_s : task.date == today ? u"today"_s : task.date == tomorrow ? u"tomorrow"_s : u"upcoming"_s;
        bool in = false;
        if (m_kind == "today"_L1 || (m_kind == "day"_L1 && m_key == today))
            in = task.done ? task.doneOn == today && dated && task.doneWith.isEmpty() : dated && task.date <= today;
        else if (m_kind == "day"_L1)
            in = !task.done && task.date == m_key;
        else if (m_kind == "all"_L1)
            in = (dated || top) && (!task.done || (task.doneOn == today && task.doneWith.isEmpty()));
        else if (m_kind == "list"_L1)
            in = top && task.project == m_key;
        else if (m_kind == "label"_L1)
            in = !task.done && task.labels.contains(m_key);
        else if (m_kind == "search"_L1)
            in = !wanted.isEmpty() && (plain(task.text).contains(wanted) || plain(task.notes).contains(wanted) || plain(task.labels.join(u' ')).contains(wanted));
        if (!in)
            continue;
        if (m_kind == "all"_L1 && group == "overdue"_L1)
            group = u"today"_s;
        out << Row{task, group, m_store->projectName(task.project), subs.value(task.id).first, subs.value(task.id).second};
    }
    const bool manual = m_kind == "list"_L1;
    const auto rank = [](const Row &row) {
        static const QStringList order{u"overdue"_s, u"today"_s, u"tomorrow"_s, u"upcoming"_s, u"someday"_s, u"done"_s};
        return order.indexOf(row.group);
    };
    std::stable_sort(out.begin(), out.end(), [&](const Row &a, const Row &b) {
        const Task &x = a.task, &y = b.task;
        if (manual && x.done == y.done)
            return x.done ? x.doneOn > y.doneOn : x.order < y.order;
        if (const int i = rank(a), j = rank(b); i != j)
            return i < j;
        if (x.date != y.date)
            return x.date < y.date;
        if (x.time != y.time) // the ones with an hour first
            return !x.time.isEmpty() && (y.time.isEmpty() || x.time < y.time);
        return x.priority != y.priority ? x.priority > y.priority : x.order < y.order;
    });
    return out;
}

void View::refresh()
{
    const QList<Row> wanted = rows();
    QHash<QString, QString> groups;
    for (const Row &row : wanted)
        groups.insert(row.task.id, row.group);
    for (int i = m_rows.size() - 1; i >= 0; --i)
        // a ListView doesn't look again at the section of a row, so one that changes group comes in anew
        if (const auto group = groups.constFind(m_rows.at(i).task.id); group == groups.cend() || *group != m_rows.at(i).group) {
            beginRemoveRows({}, i, i);
            m_rows.removeAt(i);
            endRemoveRows();
        }
    for (int i = 0; i < wanted.size(); ++i) {
        const Row &row = wanted.at(i);
        int at = i;
        while (at < m_rows.size() && m_rows.at(at).task.id != row.task.id)
            ++at;
        if (at == m_rows.size()) {
            beginInsertRows({}, i, i);
            m_rows.insert(i, row);
            endInsertRows();
            continue;
        }
        if (at != i) {
            beginMoveRows({}, at, at, {}, i);
            m_rows.move(at, i);
            endMoveRows();
        }
        if (!(m_rows.at(i) == row)) {
            m_rows[i] = row;
            Q_EMIT dataChanged(index(i), index(i));
        }
    }
    Q_EMIT counted();
}
