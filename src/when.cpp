// SPDX-License-Identifier: GPL-3.0-or-later
#include "when.h"

#include <QHash>
#include <QRegularExpression>
#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
// Lowercase and without accents, with every letter in its place.
QString fold(const QString &text)
{
    QString out = text;
    for (QChar &c : out) {
        const QString parts = c.decomposition();
        if (c.isLetter() && !parts.isEmpty() && c.decompositionTag() == QChar::Canonical)
            c = parts.at(0);
        c = c.toLower();
    }
    return out;
}

const QString weekday = u"(?:segundas?|tercas?|quartas?|quintas?|sextas?|sabados?|domingos?|lunes|martes|miercoles|jueves|viernes|mondays?|tuesdays?|wednesdays?|thursdays?|fridays?|saturdays?|sundays?)(?:[- ]feiras?)?"_s;
const QString month = u"(jan(?:eiro|uary)?|ene(?:ro)?|fev(?:ereiro)?|feb(?:ruary|rero)?|mar(?:co|ch|zo)?|abr(?:il)?|apr(?:il)?|maio?|mayo?|jun(?:ho|e|io)?|jul(?:ho|y|io)?|ago(?:sto)?|aug(?:ust)?|set(?:embro)?|sep(?:tember|tiembre)?|out(?:ubro)?|oct(?:ober|ubre)?|nov(?:embro|ember|iembre)?|dez(?:embro)?|dec(?:ember)?|dic(?:iembre)?)"_s;
const QString unit = u"(dias?|days?|semanas?|weeks?|mes(?:es)?|months?|anos?|years?)"_s;
const QString lead = u"(?:(?:para|ate|by|for|on|na|no|em|el|en) (?:a |o |el |la )?)?"_s;

int dayNumber(const QString &word)
{
    static const QHash<QString, int> days{{u"seg"_s, 1}, {u"ter"_s, 2}, {u"qua"_s, 3}, {u"qui"_s, 4}, {u"sex"_s, 5}, {u"sab"_s, 6}, {u"dom"_s, 7},
                                          {u"lun"_s, 1}, {u"mar"_s, 2}, {u"mie"_s, 3}, {u"jue"_s, 4}, {u"vie"_s, 5},
                                          {u"mon"_s, 1}, {u"tue"_s, 2}, {u"wed"_s, 3}, {u"thu"_s, 4}, {u"fri"_s, 5}, {u"sat"_s, 6}, {u"sun"_s, 7}};
    return days.value(word.left(3));
}

int monthNumber(const QString &word)
{
    static const QHash<QString, int> months{{u"jan"_s, 1}, {u"ene"_s, 1}, {u"fev"_s, 2}, {u"feb"_s, 2}, {u"mar"_s, 3}, {u"abr"_s, 4}, {u"apr"_s, 4}, {u"mai"_s, 5}, {u"may"_s, 5},
                                            {u"jun"_s, 6}, {u"jul"_s, 7}, {u"ago"_s, 8}, {u"aug"_s, 8}, {u"set"_s, 9}, {u"sep"_s, 9}, {u"out"_s, 10}, {u"oct"_s, 10},
                                            {u"nov"_s, 11}, {u"dez"_s, 12}, {u"dec"_s, 12}, {u"dic"_s, 12}};
    return months.value(word.left(3));
}

char unitOf(const QString &word)
{
    switch (word.at(0).toLatin1()) {
    case 's':
    case 'w':
        return 'w';
    case 'm':
        return 'm';
    case 'a':
    case 'y':
        return 'y';
    }
    return 'd';
}

QDate plus(const QDate &date, char unit, int n)
{
    return unit == 'w' ? date.addDays(7 * n) : unit == 'm' ? date.addMonths(n) : unit == 'y' ? date.addYears(n) : date.addDays(n);
}

// Finds words and leaves blanks in their place, so that nothing is read twice.
struct Reader {
    QString left; // folded
    QString original;
    QRegularExpressionMatch match;

    explicit Reader(const QString &text)
        : left(fold(text))
        , original(text)
    {
    }
    void take(const QRegularExpressionMatch &m)
    {
        match = m;
        const QString blank(m.capturedLength(), QChar(u'\1'));
        left.replace(m.capturedStart(), blank.size(), blank);
        original.replace(m.capturedStart(), blank.size(), blank);
    }
    bool take(const QString &pattern)
    {
        const auto m = QRegularExpression(u"(?<![\\w@#])(?:"_s + pattern + u")(?!\\w)"_s, QRegularExpression::UseUnicodePropertiesOption).match(left);
        if (m.hasMatch())
            take(m);
        return m.hasMatch();
    }
    QString cap(int n) const { return match.captured(n); }
    int num(int n) const { return match.captured(n).toInt(); }
};

When::Rule readRule(Reader &in)
{
    When::Rule rule;
    if (in.take(u"(?:todo dia|todos os dias|cada dia|el dia) (\\d{1,2})(?: de cada mes)?|every (\\d{1,2})(?:st|nd|rd|th)|every month on (?:the )?(\\d{1,2})(?:st|nd|rd|th)?"_s)) {
        const int day = in.num(1) + in.num(2) + in.num(3);
        if (day >= 1 && day <= 31)
            return {'m', 1, 0, day};
        return {};
    }
    if (in.take(u"(?:(?:todos? |todos os |cada |todos los )?dias? (?:uteis|util|laborables?|habil|habiles))|(?:every )?(?:weekdays?|workdays?)"_s))
        return {'w', 1, 0b111110};
    if (in.take(u"todos? os dias|todo dia|diariamente|todos los dias|cada dia|a diario|every(!?) ?day|daily"_s))
        return {'d', 1, 0, 0, !in.cap(1).isEmpty()};
    if (in.take(u"(?:tod[oa]s?(?: [oa]s| los| las)?|cada|every(!?)) ("_s + weekday + u"(?:(?:\\s*,\\s*|\\s+(?:e|y|and)\\s+)"_s + weekday + u")*)"_s)) {
        rule = {'w', 1, 0, 0, !in.cap(1).isEmpty()};
        static const QRegularExpression one(weekday);
        for (auto it = one.globalMatch(in.cap(2)); it.hasNext();)
            rule.days |= 1 << dayNumber(it.next().captured());
        return rule;
    }
    if (in.take(u"(?:a cada|cada|every(!?)) (\\d{1,3}|other|dois|duas|dos) "_s + unit)) {
        const int n = in.num(2);
        return {unitOf(in.cap(3)), n ? n : 2, 0, 0, !in.cap(1).isEmpty()};
    }
    if (in.take(u"(?:tod[oa]s?(?: [oa]s| los| las)?|cada|every(!?)) (semanas?|week|mes(?:es)?|month|anos?|year)"_s))
        return {unitOf(in.cap(2)), 1, 0, 0, !in.cap(1).isEmpty()};
    if (in.take(u"(semanal|mensal|mensual|anual)(?:mente)?|(weekly|monthly|yearly)"_s))
        return {unitOf(in.cap(1) + in.cap(2)), 1};
    return rule;
}

QDate readDate(Reader &in, const QDateTime &now, bool monthFirst, QTime &time)
{
    const QDate today = now.date();
    const auto coming = [&](int day, int month, int year) { // the next one, when the year isn't said
        if (year)
            return QDate(year < 100 ? 2000 + year : year, month, day);
        for (int y = today.year(); y < today.year() + 5; ++y) // the 29th of February waits for its year
            if (const QDate date(y, month, day); date.isValid() && date >= today)
                return date;
        return QDate();
    };
    if (in.take(u"(?:daqui a|em|in|en|dentro de) (\\d{1,3}) ?(min(?:utos?|utes?|s)?|h(?:oras?|ours?|s)?)"_s)) {
        const QDateTime then = now.addSecs(in.num(1) * (in.cap(2).startsWith(u'm') ? 60 : 3600));
        time = then.time();
        return then.date();
    }
    if (in.take(u"(?:daqui a|em|in|en|dentro de) (\\d{1,3}) "_s + unit))
        return plus(today, unitOf(in.cap(2)), in.num(1));
    if (in.take(lead + u"(?:depois de amanha|(?:the )?day after tomorrow|pasado manana)"_s))
        return today.addDays(2);
    if (in.take(lead + u"(?:amanha|tomorrow|(?<!la )(?<!de )manana)"_s))
        return today.addDays(1);
    if (in.take(lead + u"(?:hoje|today|hoy)"_s))
        return today;
    if (in.take(lead + u"(?:proxima semana|semana que vem|next week|semana que viene)"_s))
        return today.addDays(8 - today.dayOfWeek());
    if (in.take(lead + u"(?:proximo mes|mes que vem|next month|mes que viene)"_s))
        return QDate(today.year(), today.month(), 1).addMonths(1);
    if (in.take(lead + u"(\\d{4})-(\\d{2})-(\\d{2})"_s))
        return QDate(in.num(1), in.num(2), in.num(3));
    if (in.take(lead + u"(?:dia )?(\\d{1,2})/(\\d{1,2})(?:/(\\d{4}|\\d{2}))?(?!/)"_s))
        return monthFirst ? coming(in.num(2), in.num(1), in.num(3)) : coming(in.num(1), in.num(2), in.num(3));
    if (in.take(lead + u"(?:dia )?(\\d{1,2})(?:o|st|nd|rd|th)?(?: de| of)? "_s + month + u"(?:(?: de| of|,)? (\\d{4}))?"_s))
        return coming(in.num(1), monthNumber(in.cap(2)), in.num(3));
    if (in.take(lead + month + u" (\\d{1,2})(?:st|nd|rd|th)?(?:,? (\\d{4}))?"_s))
        return coming(in.num(2), monthNumber(in.cap(1)), in.num(3));
    if (in.take(lead + u"dia (\\d{1,2})"_s)) {
        for (QDate first(today.year(), today.month(), 1); first < today.addYears(1); first = first.addMonths(1))
            if (const QDate date(first.year(), first.month(), in.num(1)); date.isValid() && date >= today)
                return date;
        return {};
    }
    if (in.take(lead + u"(?:this |next |proxim[ao] |est[ae] )?("_s + weekday + u")(?: que vem| que viene| proxim[ao])?"_s)) {
        const int ahead = (dayNumber(in.cap(1)) - today.dayOfWeek() + 7) % 7;
        return today.addDays(ahead ? ahead : 7);
    }
    return {};
}

QTime readTime(Reader &in)
{
    if (in.take(u"(?:(?:ao|at|al) )?(meio[- ]dia|noon|mediodia)"_s))
        return QTime(12, 0);
    if (in.take(u"(?:a |at |a la )?(meia[- ]noite|midnight|medianoche)"_s))
        return QTime(0, 0);
    static const QRegularExpression clock(u"(?<![\\w/:.,@#-])(?:(as|a las|a la|at|pelas) )?(\\d{1,2})(?::(\\d{2})|(h)(\\d{2})?|( ?horas))?( ?[ap]m)?(?![\\w/:]|[.,]\\d)"_s);
    for (auto it = clock.globalMatch(in.left); it.hasNext();) {
        const auto m = it.next();
        // "as 3 provas" isn't an hour, "às 3" is
        const bool said = m.capturedLength(1) && (m.captured(1) != "as"_L1 || in.original.at(m.capturedStart(1)) != u'a');
        const bool written = m.capturedLength(3) || m.capturedLength(4) || m.capturedLength(7) || (m.capturedLength(6) && m.capturedLength(1));
        if (!said && !written)
            continue;
        int hour = m.captured(2).toInt();
        const QString half = m.captured(7).trimmed();
        if (!half.isEmpty() && (hour < 1 || hour > 12))
            continue;
        if (!half.isEmpty())
            hour = hour % 12 + (half == "pm"_L1 ? 12 : 0);
        const QTime time(hour, m.captured(3).toInt() + m.captured(5).toInt());
        if (!time.isValid())
            continue;
        in.take(m);
        return time;
    }
    return {};
}
}

When::Rule When::rule(const QString &text)
{
    Reader in(text);
    return readRule(in);
}

QString When::english(const Rule &rule)
{
    static const char *names[] = {"", "monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday"};
    if (!rule)
        return {};
    QString out = rule.afterDone ? u"every! "_s : u"every "_s;
    if (rule.monthDay) {
        const int d = rule.monthDay;
        return out + QString::number(d) + (d / 10 == 1 ? u"th"_s : d % 10 == 1 ? u"st"_s : d % 10 == 2 ? u"nd"_s : d % 10 == 3 ? u"rd"_s : u"th"_s);
    }
    if (rule.days == 0b111110)
        return out + u"weekday"_s;
    if (rule.days) {
        QStringList days;
        for (int d = 1; d <= 7; ++d)
            if (rule.days & 1 << d)
                days << QString::fromLatin1(names[d]);
        return out + days.join(u", "_s);
    }
    const QString unit = rule.unit == 'w' ? u"week"_s : rule.unit == 'm' ? u"month"_s : rule.unit == 'y' ? u"year"_s : u"day"_s;
    return rule.every == 1 ? out + unit : out + QString::number(rule.every) + u' ' + unit + u's';
}

QDate When::next(const Rule &rule, const QDate &from, const QDate &after)
{
    if (rule.monthDay || rule.days) {
        for (QDate date = after.addDays(1); date < after.addYears(1); date = date.addDays(1))
            if (rule.days ? rule.days & 1 << date.dayOfWeek() : date.day() == qMin(rule.monthDay, date.daysInMonth()))
                return date;
        return {};
    }
    if (!rule || rule.every < 1 || !from.isValid())
        return {};
    // from the start, so that the 31st doesn't become the 28th for good
    const qint64 days = from.daysTo(after);
    int n = days <= 0 ? 1 : int(days / (rule.unit == 'd' ? 1 : rule.unit == 'w' ? 7 : rule.unit == 'm' ? 31 : 366) / rule.every);
    while (n < 1 || plus(from, rule.unit, n * rule.every) <= after)
        ++n;
    return plus(from, rule.unit, n * rule.every);
}

When::Read When::read(const QString &text, const QStringList &projects, const QDateTime &now, bool monthFirst)
{
    Read out;
    Reader in(text.normalized(QString::NormalizationForm_C));
    QStringList names = projects;
    std::sort(names.begin(), names.end(), [](const QString &a, const QString &b) { return a.size() > b.size(); });
    for (const QString &name : std::as_const(names)) {
        const auto m = QRegularExpression(u"(?<!\\S)#"_s + QRegularExpression::escape(fold(name)) + u"(?!\\w)"_s, QRegularExpression::UseUnicodePropertiesOption).match(in.left);
        if (name.isEmpty() || !m.hasMatch())
            continue;
        in.take(m);
        out.project = name;
        break;
    }
    static const QRegularExpression tag(u"(?<!\\S)@([\\w-]+)"_s, QRegularExpression::UseUnicodePropertiesOption);
    for (auto m = tag.match(in.original); m.hasMatch(); m = tag.match(in.original)) {
        if (!out.labels.contains(m.captured(1)))
            out.labels << m.captured(1);
        in.take(m);
    }
    if (in.take(u"(?<!\\S)p([1-4])(?!\\S)"_s))
        out.priority = 5 - in.num(1);

    const Rule rule = readRule(in);
    QTime time;
    QDate date = readDate(in, now, monthFirst, time);
    if (!time.isValid())
        time = readTime(in);
    if (rule) {
        out.repeat = english(rule);
        if (!date.isValid())
            date = time.isValid() && time <= now.time() ? next(rule, now.date(), now.date()) : rule.days || rule.monthDay ? next(rule, now.date(), now.date().addDays(-1)) : now.date();
    } else if (time.isValid() && !date.isValid()) {
        date = now.date().addDays(time <= now.time() ? 1 : 0);
    }
    if (date.isValid()) {
        out.date = date.toString(Qt::ISODate);
        if (time.isValid())
            out.time = time.toString(u"HH:mm"_s);
    }
    out.text = in.original.replace(u'\1', u' ').simplified();
    if (out.text.isEmpty()) { // "Domingo" alone is the task itself
        out = {};
        out.text = text.simplified();
    }
    return out;
}
