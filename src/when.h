// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QStringList>

// Dates as people write them, in Portuguese, Spanish and English.
namespace When
{
struct Rule {
    char unit = 0; // d, w, m or y; 0 is no rule
    int every = 1;
    int days = 0; // bit 1 for Monday ... bit 7 for Sunday
    int monthDay = 0;
    bool afterDone = false; // counts from the day it was done ("every!")
    explicit operator bool() const { return unit; }
};

struct Read {
    QString text; // what is left without the rest
    QString date, time, repeat; // YYYY-MM-DD, HH:MM and a rule in English
    QString project; // one of the given names
    QStringList labels;
    int priority = 0; // as in Todoist: 4 is the highest, 0 is not said
};

Rule rule(const QString &text);
QString english(const Rule &rule); // what Todoist understands
QDate next(const Rule &rule, const QDate &from, const QDate &after); // the first one later than after
Read read(const QString &text, const QStringList &projects, const QDateTime &now, bool monthFirst);
}
