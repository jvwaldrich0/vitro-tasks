// SPDX-License-Identifier: GPL-3.0-or-later
#include "tasks.h"
#include "when.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLocale>
#include <QMetaProperty>
#include <QSaveFile>
#include <QSet>
#include <QRegularExpression>
#include <QUuid>
#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
template<typename T>
QJsonObject toJson(const T &gadget)
{
    QJsonObject out;
    const QMetaObject &meta = T::staticMetaObject;
    for (int i = 0; i < meta.propertyCount(); ++i)
        out.insert(QLatin1String(meta.property(i).name()), QJsonValue::fromVariant(meta.property(i).readOnGadget(&gadget)));
    return out;
}

template<typename T>
void write(T &gadget, const QVariantMap &fields)
{
    const QMetaObject &meta = T::staticMetaObject;
    for (auto it = fields.begin(); it != fields.end(); ++it)
        if (const int i = meta.indexOfProperty(it.key().toLatin1().constData()); i >= 0)
            meta.property(i).writeOnGadget(&gadget, it.value());
}

QString newId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QString today()
{
    return QDate::currentDate().toString(Qt::ISODate);
}
}

Tasks::Tasks(const QString &file, QObject *parent)
    : QObject(parent)
    , m_file(file)
{
    m_saving.setSingleShot(true);
    m_saving.setInterval(0); // what changes together is written once
    connect(&m_saving, &QTimer::timeout, this, &Tasks::save);
    load();
    if (!findProject(QString::fromLatin1(Inbox)))
        m_projects.prepend({QString::fromLatin1(Inbox), {}, {}, u"charcoal"_s, -1});
}

Tasks::~Tasks()
{
    flush();
}

void Tasks::flush()
{
    if (m_saving.isActive()) {
        m_saving.stop();
        save();
    }
}

void Tasks::load()
{
    QFile file(m_file);
    if (!file.exists())
        return;
    QJsonParseError error{};
    const QJsonObject all = file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll(), &error).object() : QJsonObject();
    if (!all.isEmpty())
        return setState(all);
    // never write over what can't be read, and go on from the last copy
    const QString aside = m_file + u".broken-"_s + QString::number(QDateTime::currentSecsSinceEpoch());
    qWarning("%s can't be read, it is now %s", qPrintable(m_file), qPrintable(aside));
    QFile::rename(m_file, aside);
    const auto copies = QDir(backups()).entryList({u"[0-9]*.json"_s}, QDir::Files, QDir::Name | QDir::Reversed);
    for (const QString &name : copies) {
        QFile copy(backups() + u'/' + name);
        if (copy.open(QIODevice::ReadOnly) && !import(QJsonDocument::fromJson(copy.readAll()).object(), true).contains("problem"_L1))
            return;
    }
}

QJsonObject Tasks::state() const
{
    QJsonArray tasks, projects;
    for (const Task &task : m_tasks)
        tasks << toJson(task);
    for (const Project &project : m_projects)
        projects << toJson(project);
    return {{u"tasks"_s, tasks}, {u"projects"_s, projects}, {u"queue"_s, m_queue}, {u"user"_s, m_user}, {u"sync"_s, m_sync}, {u"known"_s, m_known}};
}

void Tasks::setState(const QJsonObject &all)
{
    m_tasks.clear();
    m_projects.clear();
    const auto tasks = all.value("tasks"_L1).toArray(), projects = all.value("projects"_L1).toArray();
    for (const auto &value : tasks)
        ::write(m_tasks.emplaceBack(), value.toObject().toVariantMap());
    for (const auto &value : projects)
        ::write(m_projects.emplaceBack(), value.toObject().toVariantMap());
    m_queue = all.value("queue"_L1).toArray();
    m_user = all.value("user"_L1).toString();
    m_known = all.value("known"_L1).toString(m_user);
    m_sync = all.value("sync"_L1).toString(u"*"_s);
    if (!linked() && !m_file.isEmpty()) // with Todoist it is the queue that ends it
        m_tasks.removeIf([](const Task &task) { return task.gone; });
}

bool Tasks::write(const QString &path, const QJsonObject &what)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path); // the old one stays until the new one is whole on the disk
    if (file.open(QIODevice::WriteOnly) && file.setPermissions(QFile::ReadOwner | QFile::WriteOwner) && file.write(QJsonDocument(what).toJson(QJsonDocument::Compact)) >= 0 && file.commit())
        return true;
    Q_EMIT failed(tr("The tasks couldn't be saved: %1").arg(file.errorString()));
    return false;
}

void Tasks::save()
{
    if (!m_file.isEmpty())
        write(m_file, state());
}

// ---- Files

QString Tasks::backups() const
{
    return QFileInfo(m_file).absolutePath() + u"/backups"_s;
}

void Tasks::backup()
{
    const QString path = backups() + u'/' + today() + u".json"_s;
    if (m_tasks.isEmpty() || QFile::exists(path) || !write(path, exported()))
        return;
    const auto names = QDir(backups()).entryList({u"[0-9]*.json"_s}, QDir::Files, QDir::Name | QDir::Reversed);
    for (const QString &old : names.mid(Copies))
        QFile::remove(backups() + u'/' + old);
}

QJsonObject Tasks::exported() const
{
    QJsonArray tasks, projects;
    for (const Task &task : m_tasks)
        if (!task.gone)
            tasks << toJson(task);
    for (const Project &project : m_projects)
        projects << toJson(project);
    return {{u"app"_s, u"vitro-tasks"_s}, {u"version"_s, 1}, {u"exported"_s, QDateTime::currentDateTime().toString(Qt::ISODate)}, {u"account"_s, m_known}, {u"projects"_s, projects}, {u"tasks"_s, tasks}};
}

QJsonObject Tasks::import(const QJsonObject &file, bool replace)
{
    if (file.value("app"_L1) != "vitro-tasks"_L1 || !file.value("tasks"_L1).isArray())
        return {{u"problem"_s, tr("This isn't a file of Vitro Tasks.")}};
    if (file.value("version"_L1).toInt() > 1)
        return {{u"problem"_s, tr("This file is of a newer version of Vitro Tasks.")}};
    if (replace && linked())
        return {{u"problem"_s, tr("Disconnect Todoist to replace everything.")}};
    const QString account = file.value("account"_L1).toString();
    if (replace) {
        if (!m_tasks.isEmpty() && !write(backups() + u"/before-import-"_s + QDateTime::currentDateTime().toString(u"yyyyMMdd-HHmmss"_s) + u".json"_s, exported()))
            return {{u"problem"_s, tr("What is here couldn't be copied first, so nothing was changed.")}};
        m_tasks.clear();
        m_projects.removeIf([](const Project &project) { return project.id != QLatin1String(Inbox); });
        m_known = account;
    }
    const bool same = !account.isEmpty() && account == m_known; // the rids are of the same Todoist
    int lists = 0, added = 0;

    QHash<QString, QString> list{{QString::fromLatin1(Inbox), QString::fromLatin1(Inbox)}}; // of the file -> here
    const auto projects = file.value("projects"_L1).toArray(), tasks = file.value("tasks"_L1).toArray();
    for (const auto &value : projects) {
        Project one;
        ::write(one, value.toObject().toVariantMap());
        one.name = one.name.simplified().left(120);
        const QString id = one.id;
        if (id.isEmpty() || one.name.isEmpty() || list.contains(id))
            continue;
        const auto here = std::find_if(m_projects.cbegin(), m_projects.cend(), [&](const Project &other) {
            return other.id == id || (same && !one.rid.isEmpty() && other.rid == one.rid) || (other.id != QLatin1String(Inbox) && other.name.compare(one.name, Qt::CaseInsensitive) == 0);
        });
        if (here != m_projects.cend()) {
            list.insert(id, here->id);
            continue;
        }
        if (linked() || !same)
            one.rid.clear(); // Todoist doesn't have it, or not any more
        list.insert(id, id);
        m_projects << one;
        ++lists;
        queue(u"project_add"_s, id, {{u"name"_s, one.name}, {u"color"_s, one.color}});
    }

    QHash<QString, QString> known; // of the file -> here
    QHash<QString, QString> rids;
    for (const Task &task : std::as_const(m_tasks)) {
        known.insert(task.id, task.id);
        if (same && !task.rid.isEmpty())
            rids.insert(task.rid, task.id);
    }
    const qsizetype first = m_tasks.size();
    static const QRegularExpression hour(u"^([01]\\d|2[0-3]):[0-5]\\d$"_s);
    for (const auto &value : tasks) {
        Task task;
        ::write(task, value.toObject().toVariantMap());
        task.text = task.text.simplified().left(500);
        if (task.id.isEmpty() || task.text.isEmpty() || task.gone || known.contains(task.id))
            continue;
        if (rids.contains(task.rid)) {
            known.insert(task.id, rids.value(task.rid));
            continue;
        }
        known.insert(task.id, task.id);
        task.notes.truncate(16000);
        task.priority = qBound(1, task.priority, 4);
        task.project = list.value(task.project, QString::fromLatin1(Inbox));
        if (!QDate::fromString(task.date, Qt::ISODate).isValid()) {
            task.date.clear();
            task.repeat.clear();
        }
        if (task.date.isEmpty() || !hour.match(task.time).hasMatch())
            task.time.clear();
        if (linked() || !same)
            task.rid.clear();
        m_tasks << task;
        ++added;
    }
    for (qsizetype i = first; i < m_tasks.size(); ++i) { // a parent that didn't come, or a circle of them, leaves it alone
        Task &task = m_tasks[i];
        task.parent = known.value(task.parent);
        QSet<QString> above{task.id};
        for (const Task *up = find(task.parent); up; up = find(up->parent)) {
            if (above.contains(up->id)) {
                task.parent.clear();
                break;
            }
            above << up->id;
        }
        const Task *parent = find(task.parent);
        if (!parent || parent->gone)
            task.parent.clear();
        else
            task.project = parent->project;
    }
    offer();
    touch();
    return {{u"tasks"_s, added}, {u"lists"_s, lists}};
}

void Tasks::touch()
{
    m_saving.start();
    Q_EMIT changed();
}

Task *Tasks::find(const QString &id)
{
    const auto it = std::find_if(m_tasks.begin(), m_tasks.end(), [&](const Task &task) { return task.id == id; });
    return it == m_tasks.end() ? nullptr : &*it;
}

Project *Tasks::findProject(const QString &id)
{
    const auto it = std::find_if(m_projects.begin(), m_projects.end(), [&](const Project &project) { return project.id == id; });
    return it == m_projects.end() ? nullptr : &*it;
}

QList<Task *> Tasks::children(const QString &id) // of any depth
{
    QList<Task *> out;
    for (Task &task : m_tasks)
        if (task.parent == id && task.id != id)
            out << &task << children(task.id);
    return out;
}

QString Tasks::projectName(const QString &id) const
{
    if (id == QLatin1String(Inbox))
        return tr("Inbox");
    const Project *project = const_cast<Tasks *>(this)->findProject(id);
    return project ? project->name : QString();
}

QVariantList Tasks::projects() const
{
    static const QHash<QString, QString> colors{{u"berry_red"_s, u"#b8255f"_s}, {u"red"_s, u"#dc4c3e"_s}, {u"orange"_s, u"#c77100"_s}, {u"yellow"_s, u"#b29104"_s}, {u"olive_green"_s, u"#949c31"_s},
                                                {u"lime_green"_s, u"#65a33a"_s}, {u"green"_s, u"#369307"_s}, {u"mint_green"_s, u"#42a393"_s}, {u"teal"_s, u"#148fad"_s}, {u"sky_blue"_s, u"#319dc0"_s},
                                                {u"light_blue"_s, u"#6988a4"_s}, {u"blue"_s, u"#4180ff"_s}, {u"grape"_s, u"#692ec2"_s}, {u"violet"_s, u"#ca3fee"_s}, {u"lavender"_s, u"#a4698c"_s},
                                                {u"magenta"_s, u"#e05095"_s}, {u"salmon"_s, u"#c9766f"_s}, {u"grey"_s, u"#999999"_s}, {u"taupe"_s, u"#8f7a69"_s}};
    QHash<QString, int> open;
    for (const Task &task : m_tasks)
        if (!task.done && !task.gone && task.parent.isEmpty())
            ++open[task.project];
    QList<Project> sorted = m_projects;
    std::stable_sort(sorted.begin(), sorted.end(), [](const Project &a, const Project &b) { return a.order < b.order; });
    QVariantList out;
    for (const Project &project : std::as_const(sorted)) {
        const QVariantMap row{{u"id"_s, project.id}, {u"name"_s, projectName(project.id)}, {u"color"_s, project.color}, {u"tint"_s, colors.value(project.color, u"#808080"_s)}, {u"count"_s, open.value(project.id)}};
        project.id == QLatin1String(Inbox) ? out.prepend(row) : out.append(row);
    }
    return out;
}

QVariantList Tasks::labels() const
{
    QMap<QString, int> names;
    for (const Task &task : m_tasks)
        if (!task.done && !task.gone)
            for (const QString &name : task.labels)
                ++names[name];
    QVariantList out;
    for (auto it = names.cbegin(); it != names.cend(); ++it)
        out << QVariantMap{{u"name"_s, it.key()}, {u"count"_s, it.value()}};
    return out;
}

QVariantMap Tasks::counts() const
{
    const QString now = ::today(), last = QDate::currentDate().addDays(6).toString(Qt::ISODate);
    int today = 0, overdue = 0, week = 0, all = 0;
    for (const Task &task : m_tasks) {
        if (task.done || task.gone)
            continue;
        const bool dated = !task.date.isEmpty();
        today += dated && task.date <= now;
        overdue += dated && task.date < now;
        week += dated && task.date <= last;
        all += dated || task.parent.isEmpty();
    }
    return {{u"today"_s, today}, {u"overdue"_s, overdue}, {u"week"_s, week}, {u"all"_s, all}};
}

QVariant Tasks::task(const QString &id) const
{
    const Task *task = find(id);
    return task && !task->gone ? QVariant::fromValue(*task) : QVariant();
}

QVariantList Tasks::subtasks(const QString &id) const
{
    QList<Task> found;
    for (const Task &task : m_tasks)
        if (task.parent == id && !task.gone)
            found << task;
    std::stable_sort(found.begin(), found.end(), [](const Task &a, const Task &b) { return a.order < b.order; });
    QVariantList out;
    for (const Task &task : std::as_const(found))
        out << QVariant::fromValue(task);
    return out;
}

QVariantMap Tasks::read(const QString &text) const
{
    QStringList names;
    for (const Project &project : m_projects)
        names << projectName(project.id);
    const When::Read read = When::read(text, names, QDateTime::currentDateTime(), QLocale().dateFormat(QLocale::ShortFormat).startsWith(u'M', Qt::CaseInsensitive));
    QVariantMap out{{u"text"_s, read.text}};
    if (!read.date.isEmpty()) {
        out.insert(u"date"_s, read.date);
        out.insert(u"time"_s, read.time);
        out.insert(u"repeat"_s, read.repeat);
    }
    if (!read.project.isEmpty())
        out.insert(u"project"_s, m_projects.at(names.indexOf(read.project)).id);
    if (!read.labels.isEmpty())
        out.insert(u"labels"_s, read.labels);
    if (read.priority)
        out.insert(u"priority"_s, read.priority);
    return out;
}

QVariantMap Tasks::rule(const QString &repeat) const
{
    const When::Rule rule = When::rule(repeat);
    if (!rule)
        return {};
    QVariantList days;
    for (int d = 1; d <= 7; ++d)
        if (rule.days & 1 << d)
            days << d;
    return {{u"unit"_s, QString(QLatin1Char(rule.unit))}, {u"every"_s, rule.every}, {u"days"_s, days}, {u"monthDay"_s, rule.monthDay}};
}

QString Tasks::add(const QVariantMap &fields)
{
    Task task;
    ::write(task, fields);
    task.id = newId();
    task.rid.clear();
    task.text = task.text.simplified().left(500);
    task.notes.truncate(16000); // Todoist takes 16383
    if (task.text.isEmpty())
        return {};
    if (const Task *parent = find(task.parent))
        task.project = parent->project;
    if (!findProject(task.project))
        task.project = QString::fromLatin1(Inbox);
    if (task.date.isEmpty())
        task.time.clear();
    if (!task.repeat.isEmpty() && task.date.isEmpty())
        task.date = today();
    if (!task.repeat.isEmpty())
        task.lang = u"en"_s;
    task.added = double(QDateTime::currentMSecsSinceEpoch());
    for (const Task &other : std::as_const(m_tasks))
        if (other.project == task.project && other.parent == task.parent)
            task.order = qMax(task.order, other.order + 1);
    m_tasks << task;
    queueAdd(task);
    touch();
    return task.id;
}

QString Tasks::addText(const QString &text, const QVariantMap &defaults)
{
    QVariantMap fields = defaults;
    fields.insert(read(text));
    return add(fields);
}

void Tasks::edit(const QString &id, const QVariantMap &fields)
{
    Task *task = find(id);
    if (!task)
        return;
    const Task before = *task;
    ::write(*task, fields);
    task->id = before.id;
    task->rid = before.rid;
    task->text = task->text.simplified().left(500);
    task->notes.truncate(16000); // Todoist takes 16383
    if (task->text.isEmpty())
        task->text = before.text;
    if (task->date.isEmpty()) {
        task->time.clear();
        task->repeat.clear();
    }
    if (*task == before)
        return;

    if (task->project != before.project || task->parent != before.parent) {
        const Task *parent = find(task->parent);
        if (parent && parent->project != task->project)
            task->parent.clear(); // a subtask that leaves the list stands alone
        const auto below = children(id);
        for (Task *child : below)
            child->project = task->project;
        if (task->parent.isEmpty())
            queue(u"item_move"_s, id, {{u"project_id"_s, task->project}});
        else
            queue(u"item_move"_s, id, {{u"parent_id"_s, task->parent}});
    }
    QJsonObject args;
    if (task->text != before.text)
        args.insert(u"content"_s, task->text);
    if (task->notes != before.notes)
        args.insert(u"description"_s, task->notes);
    if (task->priority != before.priority)
        args.insert(u"priority"_s, task->priority);
    if (task->labels != before.labels)
        args.insert(u"labels"_s, QJsonArray::fromStringList(task->labels));
    if (task->date != before.date || task->time != before.time || task->repeat != before.repeat) {
        if (const When::Rule rule = When::rule(task->repeat)) { // the hour is part of its text
            task->repeat = When::english(rule);
            task->lang = u"en"_s;
        }
        args.insert(u"due"_s, due(*task));
    }
    if (!args.isEmpty())
        queue(u"item_update"_s, id, args);
    touch();
}

void Tasks::setDone(const QString &id, bool done)
{
    Task *task = find(id);
    if (!task || task->done == done)
        return;
    const auto below = children(id);
    if (done && !task->repeat.isEmpty()) {
        const When::Rule rule = When::rule(task->repeat);
        const QDate now = QDate::currentDate(), from = QDate::fromString(task->date, Qt::ISODate);
        const QDate next = When::next(rule, rule.afterDone ? now : from, rule.afterDone ? now : qMax(from, now));
        // the task goes on, on another day. A rule that only Todoist understands comes back with its answer.
        if (next.isValid() || linked()) {
            if (next.isValid())
                task->date = next.toString(Qt::ISODate);
            else
                task->done = true;
            for (Task *child : below)
                child->done = false;
            queue(u"item_close"_s, id);
            touch();
            return;
        }
    }
    task->done = done;
    task->doneOn = done ? today() : QString();
    task->doneWith.clear();
    queue(done ? u"item_close"_s : u"item_uncomplete"_s, id);
    for (Task *child : below) {
        if (done && !child->done) {
            child->done = true;
            child->doneOn = task->doneOn;
            child->doneWith = id;
        } else if (!done && child->doneWith == id) {
            child->done = false;
            child->doneOn.clear();
            child->doneWith.clear();
            queue(u"item_uncomplete"_s, child->id);
        }
    }
    touch();
}

void Tasks::remove(const QString &id)
{
    Task *task = find(id);
    if (!task || task->gone)
        return;
    task->gone = true;
    const auto below = children(id);
    for (Task *child : below)
        child->gone = true;
    queue(u"item_delete"_s, id, {}, Hold);
    touch();
}

void Tasks::restore(const QString &id)
{
    Task *task = find(id);
    if (!task || !task->gone)
        return;
    QList<Task *> back = children(id);
    back.prepend(task);
    for (Task *one : std::as_const(back))
        one->gone = false;
    for (int i = m_queue.size() - 1; i >= 0; --i) {
        const QJsonObject command = m_queue.at(i).toObject();
        if (command.value("type"_L1) == "item_delete"_L1 && command.value("args"_L1).toObject().value("id"_L1) == id)
            m_queue.removeAt(i);
    }
    touch();
}

void Tasks::revert(const QVariant &before)
{
    Task old = before.value<Task>();
    if (const QJsonObject json = before.toJsonObject(); !json.isEmpty())
        ::write(old, json.toVariantMap());
    if (Task *now = find(old.id)) {
        if (now->done && !old.done && !old.repeat.isEmpty()) { // Todoist moved it on, take it back there
            now->done = false;
            queue(u"item_update"_s, old.id, {{u"due"_s, due(old)}});
            touch();
        } else if (now->done != old.done)
            setDone(old.id, old.done);
        edit(old.id, {{u"text"_s, old.text}, {u"notes"_s, old.notes}, {u"project"_s, old.project}, {u"parent"_s, old.parent}, {u"labels"_s, old.labels},
                      {u"date"_s, old.date}, {u"time"_s, old.time}, {u"repeat"_s, old.repeat}, {u"priority"_s, old.priority}});
    }
}

void Tasks::clearDone(const QStringList &ids)
{
    // what Todoist wasn't told yet stays until it is
    if (m_tasks.removeIf([&](const Task &task) { return task.done && ids.contains(task.id) && !pending(task.id); }))
        touch();
}

QString Tasks::addProject(const QString &name, const QString &color)
{
    if (name.simplified().isEmpty())
        return {};
    Project project{newId(), {}, name.simplified().left(120), color, 0};
    for (const Project &other : std::as_const(m_projects))
        project.order = qMax(project.order, other.order + 1);
    m_projects << project;
    queue(u"project_add"_s, project.id, {{u"name"_s, project.name}, {u"color"_s, project.color}});
    touch();
    return project.id;
}

void Tasks::editProject(const QString &id, const QString &name, const QString &color)
{
    Project *project = findProject(id);
    if (!project || id == QLatin1String(Inbox) || name.simplified().isEmpty() || (project->name == name.simplified() && project->color == color))
        return;
    project->name = name.simplified().left(120);
    project->color = color;
    queue(u"project_update"_s, id, {{u"name"_s, project->name}, {u"color"_s, color}});
    touch();
}

void Tasks::removeProject(const QString &id)
{
    if (id == QLatin1String(Inbox) || !m_projects.removeIf([&](const Project &project) { return project.id == id && project.rid.isEmpty(); })) {
        Project *project = findProject(id);
        if (!project || id == QLatin1String(Inbox))
            return;
        queue(u"project_delete"_s, id, {{u"rid"_s, project->rid}});
        m_projects.removeIf([&](const Project &one) { return one.id == id; });
    }
    QSet<QString> ids{id};
    m_tasks.removeIf([&](const Task &task) { return task.project == id && (ids << task.id, true); });
    for (int i = m_queue.size() - 1; i >= 0; --i) { // Todoist deletes them with the list
        const QJsonObject command = m_queue.at(i).toObject();
        if (command.value("type"_L1) != "project_delete"_L1 && ids.contains(command.value("args"_L1).toObject().value("id"_L1).toString()) && !command.contains("sent"_L1))
            m_queue.removeAt(i);
    }
    touch();
}

// ---- Todoist

void Tasks::queue(const QString &type, const QString &id, QJsonObject args, int hold)
{
    if (!linked())
        return;
    args.insert(u"id"_s, id);
    if (type == "item_update"_L1 && !m_queue.isEmpty()) { // typing goes in one command, unless it may have arrived
        QJsonObject last = m_queue.last().toObject();
        QJsonObject old = last.value("args"_L1).toObject();
        if (last.value("type"_L1) == type && old.value("id"_L1) == id && !last.contains("sent"_L1)) {
            for (auto it = args.constBegin(); it != args.constEnd(); ++it)
                old.insert(it.key(), it.value());
            last.insert(u"args"_s, old);
            m_queue.replace(m_queue.size() - 1, last);
            Q_EMIT queued();
            return;
        }
    }
    QJsonObject command{{u"type"_s, type}, {u"uuid"_s, newId()}, {u"args"_s, args}};
    if (hold)
        command.insert(u"after"_s, QDateTime::currentSecsSinceEpoch() + hold);
    m_queue << command;
    Q_EMIT queued();
}

void Tasks::queueAdd(const Task &task)
{
    QJsonObject args{{u"content"_s, task.text}, {u"project_id"_s, task.project}, {u"priority"_s, task.priority}, {u"child_order"_s, task.order}};
    if (!task.notes.isEmpty())
        args.insert(u"description"_s, task.notes);
    if (!task.parent.isEmpty())
        args.insert(u"parent_id"_s, task.parent);
    if (!task.labels.isEmpty())
        args.insert(u"labels"_s, QJsonArray::fromStringList(task.labels));
    if (!task.date.isEmpty())
        args.insert(u"due"_s, due(task));
    queue(u"item_add"_s, task.id, args);
}

bool Tasks::pending(const QString &id) const
{
    return std::any_of(m_queue.begin(), m_queue.end(), [&](const QJsonValue &command) { return command.toObject().value("args"_L1).toObject().value("id"_L1) == id; });
}

QJsonValue Tasks::due(const Task &task) const
{
    if (task.date.isEmpty())
        return QJsonValue::Null;
    QJsonObject out{{u"date"_s, task.time.isEmpty() ? task.date : task.date + u'T' + task.time + u":00"_s}};
    if (!task.repeat.isEmpty()) {
        const bool ours = bool(When::rule(task.repeat));
        out.insert(u"string"_s, ours && !task.time.isEmpty() ? task.repeat + u" at "_s + task.time : task.repeat);
        out.insert(u"lang"_s, task.lang.isEmpty() ? u"en"_s : task.lang);
        out.insert(u"is_recurring"_s, true);
    }
    return out;
}

void Tasks::link(const QString &user)
{
    if (user != m_known) { // what it calls the tasks means nothing to another account
        for (Task &task : m_tasks)
            task.rid.clear();
        for (Project &project : m_projects)
            project.rid.clear();
    }
    m_user = m_known = user;
    m_sync = u"*"_s;
    m_queue = {};
    m_tasks.removeIf([](const Task &task) { return task.gone; });
    for (const Project &project : std::as_const(m_projects))
        if (project.rid.isEmpty() && project.id != QLatin1String(Inbox))
            queue(u"project_add"_s, project.id, {{u"name"_s, project.name}, {u"color"_s, project.color}});
    offer();
    touch();
}

void Tasks::offer()
{
    if (!linked())
        return;
    QSet<QString> told;
    for (const auto &command : std::as_const(m_queue))
        if (command.toObject().value("type"_L1) == "item_add"_L1)
            told << command.toObject().value("args"_L1).toObject().value("id"_L1).toString();
    for (bool more = true; more;) { // the parents before their subtasks
        more = false;
        for (const Task &task : std::as_const(m_tasks)) {
            if (!task.rid.isEmpty() || task.done || told.contains(task.id))
                continue;
            const Task *parent = find(task.parent);
            if (parent && parent->rid.isEmpty() && !parent->done && !told.contains(parent->id))
                continue;
            told << task.id;
            more = true;
            queueAdd(task);
        }
    }
}

void Tasks::unlink()
{
    m_user.clear();
    m_sync = u"*"_s;
    m_queue = {};
    QSet<QString> away;
    m_tasks.removeIf([](const Task &task) { return !task.rid.isEmpty() || task.gone; });
    m_projects.removeIf([&](const Project &project) { return project.id != QLatin1String(Inbox) && !project.rid.isEmpty() && (away << project.id, true); });
    for (Project &project : m_projects)
        project.rid.clear();
    for (Task &task : m_tasks) {
        if (away.contains(task.project))
            task.project = QString::fromLatin1(Inbox);
        if (!find(task.parent))
            task.parent.clear();
    }
    touch();
}

QJsonArray Tasks::batch()
{
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QJsonArray out;
    qsizetype size = 0;
    for (int i = 0; i < m_queue.size() && out.size() < 100; ++i) {
        QJsonObject command = m_queue.at(i).toObject();
        if (command.value("after"_L1).toInteger() > now)
            continue;
        const QString type = command.value("type"_L1).toString();
        QJsonObject args = command.value("args"_L1).toObject();
        const QString id = args.value("id"_L1).toString();
        // an id that Todoist doesn't know yet is the temporary one of the command that adds it
        for (const auto key : {"id"_L1, "parent_id"_L1, "project_id"_L1}) {
            if (!args.contains(key))
                continue;
            const QString local = args.value(key).toString();
            const bool list = key == "project_id"_L1 || (key == "id"_L1 && type.startsWith("project"_L1));
            const Task *task = list ? nullptr : find(local);
            const Project *project = list ? findProject(local) : nullptr;
            const QString remote = task ? task->rid : project ? project->rid : args.value("rid"_L1).toString();
            args.insert(key, remote.isEmpty() ? local : remote);
        }
        args.remove("rid"_L1);
        if (args.value("project_id"_L1) == QLatin1String(Inbox))
            args.remove("project_id"_L1); // where they go by default
        QJsonObject send{{u"type"_s, type}, {u"uuid"_s, command.value("uuid"_L1)}};
        if (type == "item_add"_L1 || type == "project_add"_L1) {
            args.remove("id"_L1);
            send.insert(u"temp_id"_s, id);
        }
        send.insert(u"args"_s, args);
        size += QJsonDocument(send).toJson(QJsonDocument::Compact).size();
        if (size > 300'000 && !out.isEmpty()) // Todoist takes 1 MiB, and the form makes it up to three times longer
            break;
        out << send;
        command.insert(u"sent"_s, true);
        m_queue.replace(i, command);
    }
    if (!out.isEmpty())
        m_saving.start();
    return out;
}

QString Tasks::apply(const QJsonObject &response, const QStringList &sent)
{
    QString refused;
    const QJsonObject status = response.value("sync_status"_L1).toObject(), ids = response.value("temp_id_mapping"_L1).toObject();
    for (int i = m_queue.size() - 1; i >= 0; --i) {
        const QJsonObject command = m_queue.at(i).toObject();
        const QString uuid = command.value("uuid"_L1).toString();
        if (!sent.contains(uuid) || !status.contains(uuid))
            continue;
        const QJsonObject error = status.value(uuid).toObject();
        const int code = error.value("http_code"_L1).toInt();
        if (!error.isEmpty() && (code >= 500 || code == 429))
            continue; // the same command again, later
        if (!error.isEmpty())
            refused = error.value("error"_L1).toString(u"?"_s);
        m_queue.removeAt(i);
        const QString id = command.value("args"_L1).toObject().value("id"_L1).toString(), rid = ids.value(id).toString();
        if (rid.isEmpty())
            continue;
        if (Task *task = find(id))
            task->rid = rid;
        else if (Project *project = findProject(id))
            project->rid = rid;
    }

    const bool full = response.value("full_sync"_L1).toBool();
    const auto lists = response.value("projects"_L1).toArray(), items = response.value("items"_L1).toArray();
    QSet<QString> seen, lost; // lost: the lists that are no longer there
    const auto local = [this](const QString &rid) {
        const auto it = std::find_if(m_projects.cbegin(), m_projects.cend(), [&](const Project &project) { return !rid.isEmpty() && project.rid == rid; });
        return it == m_projects.cend() ? QString() : it->id;
    };
    QSet<QString> leaving; // deleted here, Todoist doesn't know yet
    for (const auto &command : std::as_const(m_queue))
        if (command.toObject().value("type"_L1) == "project_delete"_L1)
            leaving << command.toObject().value("args"_L1).toObject().value("rid"_L1).toString();
    for (const auto &value : lists) {
        const QJsonObject list = value.toObject();
        const QString rid = list.value("id"_L1).toString();
        QString id = local(rid);
        if (rid.isEmpty() || leaving.contains(rid))
            continue;
        seen << rid;
        if (list.value("is_deleted"_L1).toBool() || list.value("is_archived"_L1).toBool()) {
            if (!id.isEmpty() && id != QLatin1String(Inbox))
                lost << id;
            continue;
        }
        if (list.value("inbox_project"_L1).toBool()) {
            findProject(QString::fromLatin1(Inbox))->rid = rid;
            continue;
        }
        if (id.isEmpty()) {
            id = rid;
            m_projects << Project{id, rid, {}, {}, 0};
        } else if (pending(id)) {
            continue;
        }
        Project *project = findProject(id);
        project->name = list.value("name"_L1).toString();
        project->color = list.value("color"_L1).toString();
        project->order = list.value("child_order"_L1).toInt();
    }
    if (full)
        for (const Project &project : std::as_const(m_projects))
            if (!project.rid.isEmpty() && !seen.contains(project.rid) && project.id != QLatin1String(Inbox))
                lost << project.id;

    QHash<QString, QString> known; // Todoist's id -> ours
    for (const Task &task : std::as_const(m_tasks))
        if (!task.rid.isEmpty())
            known.insert(task.rid, task.id);
    for (const auto &value : items) // all of them first, a subtask may come before its parent
        if (const QString rid = value.toObject().value("id"_L1).toString(); !rid.isEmpty() && !known.contains(rid))
            known.insert(rid, rid);
    seen.clear();
    QSet<QString> gone;
    for (const auto &value : items) {
        const QJsonObject item = value.toObject();
        const QString rid = item.value("id"_L1).toString(), id = known.value(rid);
        if (rid.isEmpty() || leaving.contains(item.value("project_id"_L1).toString()))
            continue;
        seen << rid;
        if (item.value("is_deleted"_L1).toBool()) {
            gone << id;
            continue;
        }
        if (pending(id))
            continue; // what was done here is newer
        Task *task = find(id);
        const bool done = item.value("checked"_L1).toBool();
        if (!task) {
            if (done)
                continue;
            task = &m_tasks.emplaceBack();
            task->id = id;
            task->rid = rid;
        }
        task->gone = false;
        task->text = item.value("content"_L1).toString();
        task->notes = item.value("description"_L1).toString();
        task->project = local(item.value("project_id"_L1).toString());
        if (task->project.isEmpty())
            task->project = QString::fromLatin1(Inbox);
        task->parent = known.value(item.value("parent_id"_L1).toString());
        task->labels = item.value("labels"_L1).toVariant().toStringList();
        task->priority = qBound(1, item.value("priority"_L1).toInt(1), 4);
        task->order = item.value("child_order"_L1).toInt();
        task->added = double(QDateTime::fromString(item.value("added_at"_L1).toString(), Qt::ISODate).toMSecsSinceEpoch());
        if (task->done != done || !done) {
            task->done = done;
            task->doneOn = done ? today() : QString();
            if (!done)
                task->doneWith.clear();
        }
        const QJsonObject due = item.value("due"_L1).toObject();
        const QString date = due.value("date"_L1).toString();
        task->date = date.left(10);
        task->time.clear();
        if (date.size() > 10) {
            QDateTime when = QDateTime::fromString(date.left(19) + (date.endsWith(u'Z') ? u"Z"_s : QString()), Qt::ISODate);
            if (date.endsWith(u'Z'))
                when = when.toLocalTime();
            task->date = when.date().toString(Qt::ISODate);
            task->time = when.time().toString(u"HH:mm"_s);
        }
        task->repeat = due.value("is_recurring"_L1).toBool() ? due.value("string"_L1).toString() : QString();
        task->lang = due.value("lang"_L1).toString();
    }
    if (full)
        for (const Task &task : std::as_const(m_tasks))
            if (!task.rid.isEmpty() && !task.done && !seen.contains(task.rid) && !pending(task.id))
                gone << task.id;
    for (Task &task : m_tasks)
        if (lost.contains(task.project) || (task.gone && linked() && !pending(task.id) && (task.parent.isEmpty() || !find(task.parent) || !pending(task.parent))))
            gone << task.id;
    if (!gone.isEmpty() || !lost.isEmpty()) {
        const QStringList roots(gone.cbegin(), gone.cend());
        for (const QString &id : roots)
            for (const Task *child : children(id))
                gone << child->id;
        m_tasks.removeIf([&](const Task &task) { return gone.contains(task.id); });
        m_projects.removeIf([&](const Project &project) { return lost.contains(project.id); });
        for (int i = m_queue.size() - 1; i >= 0; --i) {
            const QString id = m_queue.at(i).toObject().value("args"_L1).toObject().value("id"_L1).toString();
            if (gone.contains(id) || lost.contains(id))
                m_queue.removeAt(i);
        }
    }
    // after a refusal this computer and Todoist may differ: ask for everything
    m_sync = refused.isEmpty() ? response.value("sync_token"_L1).toString(u"*"_s) : u"*"_s;
    touch();
    return refused;
}
