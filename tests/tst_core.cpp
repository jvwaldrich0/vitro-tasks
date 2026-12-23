// SPDX-License-Identifier: GPL-3.0-or-later
#include "mcp.h"
#include "reminders.h"
#include "tasks.h"
#include "view.h"
#include "when.h"

#include <QDir>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

// A small Todoist: it keeps what the commands say and answers like the real one.
struct Fake {
    QJsonObject items, projects{{u"P0"_s, QJsonObject{{u"id"_s, u"P0"_s}, {u"name"_s, u"Inbox"_s}, {u"inbox_project"_s, true}}}};
    QStringList log;
    int next = 1;
    QJsonObject answer(const QJsonArray &commands, bool full)
    {
        QJsonObject status, ids;
        for (const auto &value : commands) {
            const QJsonObject command = value.toObject();
            QJsonObject args = command["args"_L1].toObject();
            for (const auto key : {"id"_L1, "parent_id"_L1, "project_id"_L1})
                if (const QString id = args.value(key).toString(); ids.contains(id))
                    args[key] = ids[id];
            const QString type = command["type"_L1].toString();
            QString id = args["id"_L1].toString();
            log << type;
            QJsonValue ok = u"ok"_s;
            const bool list = type.startsWith("project"_L1);
            QJsonObject &where = list ? projects : items;
            if (type.endsWith("_add"_L1)) {
                id = (list ? u"P"_s : u"T"_s) + QString::number(next++);
                ids[command["temp_id"_L1].toString()] = id;
                args["id"_L1] = id;
                if (!list && !args.contains("project_id"_L1))
                    args["project_id"_L1] = u"P0"_s;
                where[id] = args;
            } else if (!where.contains(id)) {
                ok = QJsonObject{{u"error"_s, u"not found"_s}, {u"http_code"_s, 404}};
            } else if (type.endsWith("_delete"_L1)) {
                where.remove(id);
            } else {
                QJsonObject one = where[id].toObject();
                if (type == "item_close"_L1)
                    one["checked"_L1] = true;
                else if (type == "item_uncomplete"_L1)
                    one["checked"_L1] = false;
                else
                    for (auto it = args.begin(); it != args.end(); ++it)
                        one[it.key()] = it.value();
                where[id] = one;
                if (type == "item_move"_L1) // the subtasks go along
                    for (auto it = items.begin(); it != items.end(); ++it)
                        if (QJsonObject sub = it.value().toObject(); sub["parent_id"_L1] == id) {
                            sub["project_id"_L1] = one["project_id"_L1];
                            it.value() = sub;
                        }
            }
            status[command["uuid"_L1].toString()] = ok;
        }
        QJsonArray out, lists;
        for (const auto &item : std::as_const(items))
            if (!full || !item.toObject()["checked"_L1].toBool())
                out << item;
        for (const auto &list : std::as_const(projects))
            lists << list;
        return {{u"sync_token"_s, u"s"_s}, {u"full_sync"_s, full}, {u"items"_s, out}, {u"projects"_s, lists}, {u"sync_status"_s, status}, {u"temp_id_mapping"_s, ids}};
    }
    QString talk(Tasks &store)
    {
        const QJsonArray commands = store.batch();
        QStringList sent;
        for (const auto &command : commands)
            sent << command.toObject()["uuid"_L1].toString();
        return store.apply(answer(commands, store.syncToken() == u"*"_s), sent);
    }
};

class TestCore : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;
    int m_files = 0;
    QString file() { return m_dir.filePath(QString::number(++m_files) + u"/tasks.json"_s); }
    static QString day(int n) { return QDate::currentDate().addDays(n).toString(Qt::ISODate); }
    static Task at(const Tasks &store, const QString &id) { return store.task(id).value<Task>(); }

private Q_SLOTS:
    void reads_data()
    {
        QTest::addColumn<QString>("said");
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("date");
        QTest::addColumn<QString>("time");
        QTest::addColumn<QString>("repeat");
        // it is Wednesday, the 23rd of December of 2026, 10:00
        const auto row = [](const char *said, const char *text, const char *date, const char *time = "", const char *repeat = "") {
            QTest::newRow(said) << QString::fromUtf8(said) << QString::fromUtf8(text) << QString::fromUtf8(date) << QString::fromUtf8(time) << QString::fromUtf8(repeat);
        };
        row("Dentista amanhã às 14h", "Dentista", "2026-12-24", "14:00");
        row("Comprar pão", "Comprar pão", "");
        row("Comprar pão hoje", "Comprar pão", "2026-12-23");
        row("Ligar para Ana às 9", "Ligar para Ana", "2026-12-24", "09:00");
        row("Ligar às 15h30", "Ligar", "2026-12-23", "15:30");
        row("fazer as 3 provas", "fazer as 3 provas", "");
        row("Estudar 3 horas", "Estudar 3 horas", "");
        row("Reunião na segunda às 10:15", "Reunião", "2026-12-28", "10:15");
        row("Entregar até sexta", "Entregar", "2026-12-25");
        row("Pagar boleto dia 5", "Pagar boleto", "2027-01-05");
        row("Festa 31/12", "Festa", "2026-12-31");
        row("Viagem 15 de março", "Viagem", "2027-03-15");
        row("Viagem 15 de março de 2028", "Viagem", "2028-03-15");
        row("Revisar em 3 dias", "Revisar", "2026-12-26");
        row("Tirar o bolo em 30 min", "Tirar o bolo", "2026-12-23", "10:30");
        row("Planejar semana que vem", "Planejar", "2026-12-28");
        row("Remédio todo dia às 8h", "Remédio", "2026-12-24", "08:00", "every day");
        row("Remédio todo dia às 20h", "Remédio", "2026-12-23", "20:00", "every day");
        row("Academia toda segunda e quarta", "Academia", "2026-12-23", "", "every monday, wednesday");
        row("Aluguel todo dia 10", "Aluguel", "2027-01-10", "", "every 10th");
        row("Regar a cada 3 dias", "Regar", "2026-12-23", "", "every 3 days");
        row("Ponto dias úteis", "Ponto", "2026-12-23", "", "every weekday");
        row("Backup todo mês", "Backup", "2026-12-23", "", "every month");
        row("Meu café ao meio-dia", "Meu café", "2026-12-23", "12:00");
        row("Buy milk tomorrow at 5pm", "Buy milk", "2026-12-24", "17:00");
        row("Call Bob next friday", "Call Bob", "2026-12-25");
        row("Gym every monday and thursday 7am", "Gym", "2026-12-24", "07:00", "every monday, thursday");
        row("Report on jan 5", "Report", "2027-01-05");
        row("Médico mañana a las 16", "Médico", "2026-12-24", "16:00");
        row("Correr por la mañana", "Correr por la mañana", "");
        row("Basura cada martes", "Basura", "2026-12-29", "", "every tuesday");
        row("Domingo", "Domingo", "");
        row("Versão 2.10 do app", "Versão 2.10 do app", "");
        row("Bug 31/02", "Bug", "");
        row("Chegou o relatório de 2025", "Chegou o relatório de 2025", "");
    }
    void reads()
    {
        QFETCH(QString, said);
        const auto read = When::read(said, {}, QDateTime(QDate(2026, 12, 23), QTime(10, 0)), false);
        QTEST(read.text, "text");
        QTEST(read.date, "date");
        QTEST(read.time, "time");
        QTEST(read.repeat, "repeat");
    }
    void readsTheRest()
    {
        const auto read = When::read(u"Pintar a sala #casa nova @fim-de-semana p1"_s, {u"Casa"_s, u"Casa Nova"_s}, QDateTime::currentDateTime(), false);
        QCOMPARE(read.text, u"Pintar a sala"_s);
        QCOMPARE(read.project, u"Casa Nova"_s);
        QCOMPARE(read.labels, QStringList{u"fim-de-semana"_s});
        QCOMPARE(read.priority, 4);
        QCOMPARE(When::read(u"mail ana@casa.com about C# p10"_s, {}, QDateTime::currentDateTime(), false).text, u"mail ana@casa.com about C# p10"_s);
        QCOMPARE(When::read(u"Pay 12/25"_s, {}, QDateTime(QDate(2026, 12, 23), QTime(10, 0)), true).date, u"2026-12-25"_s);
    }
    void repeats()
    {
        const QDate wed(2026, 12, 23);
        const auto next = [](const char *rule, QDate from, QDate after) { return When::next(When::rule(QString::fromUtf8(rule)), from, after); };
        QCOMPARE(next("every day", wed, wed), wed.addDays(1));
        QCOMPARE(next("every 3 days", wed, wed.addDays(4)), wed.addDays(6));
        QCOMPARE(next("every monday, wednesday", wed, wed), QDate(2026, 12, 28));
        QCOMPARE(next("every weekday", wed, QDate(2026, 12, 25)), QDate(2026, 12, 28));
        QCOMPARE(next("every month", QDate(2027, 1, 31), QDate(2027, 1, 31)), QDate(2027, 2, 28));
        QCOMPARE(next("every month", QDate(2027, 1, 31), QDate(2027, 2, 28)), QDate(2027, 3, 31));
        QCOMPARE(next("every 31st", wed, QDate(2027, 2, 1)), QDate(2027, 2, 28));
        QCOMPARE(next("every year", wed, wed.addDays(400)), QDate(2028, 12, 23));
        QCOMPARE(next("every month", QDate(2016, 1, 5), wed), QDate(2027, 1, 5));
        QCOMPARE(When::english(When::rule(u"toda terça e quinta"_s)), u"every tuesday, thursday"_s);
        QVERIFY(When::rule(u"every! 2 weeks"_s).afterDone);
        for (const auto &rule : {u"every day"_s, u"every 2 weeks"_s, u"every weekday"_s, u"every 21st"_s, u"every! month"_s, u"every monday, sunday"_s})
            QCOMPARE(When::english(When::rule(rule)), rule);
    }
    void keeps()
    {
        const QString path = file();
        QString id;
        {
            Tasks store(path);
            id = store.add({{u"text"_s, u" Pão  francês "_s}, {u"date"_s, day(0)}, {u"time"_s, u"08:00"_s}, {u"labels"_s, QStringList{u"casa"_s}}, {u"priority"_s, 3}});
            QVERIFY(store.add({{u"text"_s, u"  "_s}}).isEmpty());
        }
        Tasks store(path);
        const Task task = at(store, id);
        QCOMPARE(task.text, u"Pão francês"_s);
        QCOMPARE(task.time, u"08:00"_s);
        QCOMPARE(task.labels, QStringList{u"casa"_s});
        QCOMPARE(task.priority, 3);
        QCOMPARE(QFile::permissions(path) & (QFile::ReadGroup | QFile::ReadOther), QFile::Permissions());
        QCOMPARE(store.waiting(), 0); // without Todoist nothing waits
    }
    void neverWritesOverWhatItCantRead()
    {
        const QString path = file();
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile bad(path);
        QVERIFY(bad.open(QIODevice::WriteOnly) && bad.write("{oops") > 0);
        bad.close();
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"can't be read"_s));
        { Tasks store(path); store.add({{u"text"_s, u"new"_s}}); }
        const auto aside = QDir(QFileInfo(path).absolutePath()).entryList({u"*.broken-*"_s});
        QCOMPARE(aside.size(), 1);
    }
    void finishes()
    {
        Tasks store(file());
        const QString a = store.add({{u"text"_s, u"a"_s}, {u"date"_s, day(0)}}), sub = store.add({{u"text"_s, u"b"_s}, {u"parent"_s, a}}), other = store.add({{u"text"_s, u"c"_s}, {u"parent"_s, a}});
        store.setDone(other, true);
        store.setDone(a, true);
        QVERIFY(at(store, sub).done);
        store.setDone(a, false);
        QVERIFY(!at(store, sub).done);
        QVERIFY(at(store, other).done); // it was done before
        const QString daily = store.add({{u"text"_s, u"d"_s}, {u"date"_s, day(-3)}, {u"repeat"_s, u"every day"_s}});
        const QVariant before = store.task(daily);
        store.setDone(daily, true);
        QVERIFY(!at(store, daily).done);
        QCOMPARE(at(store, daily).date, day(1));
        store.revert(before);
        QCOMPARE(at(store, daily).date, day(-3));
        store.remove(a);
        QVERIFY(!store.task(sub).isValid());
        store.restore(a);
        QVERIFY(store.task(sub).isValid());
    }
    void lists()
    {
        Tasks store(file());
        const QString home = store.addProject(u"Casa"_s, u"green"_s);
        store.add({{u"text"_s, u"someday"_s}});
        store.add({{u"text"_s, u"late"_s}, {u"date"_s, day(-2)}});
        store.add({{u"text"_s, u"noon"_s}, {u"date"_s, day(0)}, {u"time"_s, u"12:00"_s}});
        const QString plain = store.add({{u"text"_s, u"plain"_s}, {u"date"_s, day(0)}, {u"project"_s, home}});
        store.add({{u"text"_s, u"next"_s}, {u"date"_s, day(1)}});
        store.add({{u"text"_s, u"far"_s}, {u"date"_s, day(9)}});
        const auto texts = [](const View &view) {
            QStringList out;
            for (int i = 0; i < view.rowCount(); ++i)
                out << view.data(view.index(i), Qt::UserRole).value<Task>().text;
            return out;
        };
        View today, all, list, search;
        for (auto [view, kind, key] : {std::tuple{&today, u"today"_s, QString()}, {&all, u"all"_s, QString()}, {&list, u"list"_s, home}, {&search, u"search"_s, u"NOÓN"_s}}) {
            view->setProperty("kind", kind);
            view->setProperty("key", key);
            view->setStore(&store);
        }
        QCOMPARE(texts(today), (QStringList{u"late"_s, u"noon"_s, u"plain"_s}));
        QCOMPARE(texts(all), (QStringList{u"late"_s, u"noon"_s, u"plain"_s, u"next"_s, u"far"_s, u"someday"_s}));
        QCOMPARE(texts(list), QStringList{u"plain"_s});
        QCOMPARE(texts(search), QStringList{u"noon"_s});
        store.setDone(plain, true);
        QCOMPARE(texts(today).last(), u"plain"_s);
        QCOMPARE(list.doneIds(), QStringList{plain});
        QCOMPARE(store.counts()[u"today"_s].toInt(), 2);
        store.removeProject(home);
        QCOMPARE(list.count(), 0);
    }
    void sends()
    {
        Fake fake;
        Tasks store(file());
        const QString home = store.addProject(u"Casa"_s, u"green"_s);
        const QString a = store.add({{u"text"_s, u"a"_s}, {u"project"_s, home}, {u"date"_s, day(0)}, {u"time"_s, u"09:00"_s}, {u"repeat"_s, u"every monday"_s}});
        const QString sub = store.add({{u"text"_s, u"sub"_s}, {u"parent"_s, a}});
        store.link(u"me"_s); // what was here goes there
        store.apply(fake.answer({}, true), {});
        QCOMPARE(fake.talk(store), QString());
        QCOMPARE(store.waiting(), 0);
        const Task sent = at(store, a);
        QVERIFY(!sent.rid.isEmpty());
        const QJsonObject item = fake.items[sent.rid].toObject();
        QCOMPARE(fake.projects[item["project_id"_L1].toString()].toObject()["name"_L1].toString(), u"Casa"_s);
        QCOMPARE(item["due"_L1].toObject()["string"_L1].toString(), u"every monday at 09:00"_s);
        QCOMPARE(item["due"_L1].toObject()["date"_L1].toString(), day(0) + u"T09:00:00"_s);
        QCOMPARE(fake.items[at(store, sub).rid].toObject()["parent_id"_L1].toString(), sent.rid);

        // offline: many edits, one command, and the server doesn't win over them
        store.edit(a, {{u"notes"_s, u"x"_s}});
        store.edit(a, {{u"notes"_s, u"xy"_s}});
        QCOMPARE(store.waiting(), 1);
        store.apply(fake.answer({}, false), {});
        QCOMPARE(at(store, a).notes, u"xy"_s);
        QCOMPARE(at(store, a).time, u"09:00"_s);
        fake.talk(store);
        QCOMPARE(fake.items[sent.rid].toObject()["description"_L1].toString(), u"xy"_s);
        store.edit(a, {{u"project"_s, u"inbox"_s}});
        fake.talk(store);
        QCOMPARE(fake.items[sent.rid].toObject()["project_id"_L1].toString(), u"P0"_s);
        QCOMPARE(at(store, sub).project, u"inbox"_s);
    }
    void survivesALostAnswer()
    {
        Fake fake;
        Tasks store(file());
        store.link(u"me"_s);
        store.apply(fake.answer({}, true), {});
        const QString a = store.add({{u"text"_s, u"a"_s}});
        const QJsonArray first = store.batch(); // the answer never came
        store.edit(a, {{u"text"_s, u"b"_s}});
        const QJsonArray second = store.batch();
        QCOMPARE(second.first(), first.first()); // the same uuid and the same content
        QCOMPARE(second.size(), 2);
        // Todoist is down: all of it stays
        QJsonObject down;
        QStringList sent;
        for (const auto &command : second) {
            sent << command.toObject()["uuid"_L1].toString();
            down[sent.last()] = QJsonObject{{u"error"_s, u"down"_s}, {u"http_code"_s, 503}};
        }
        QCOMPARE(store.apply({{u"sync_token"_s, u"s"_s}, {u"sync_status"_s, down}}, sent), QString());
        QCOMPARE(store.waiting(), 2);
        fake.talk(store);
        QCOMPARE(fake.items.size(), 1);
        QCOMPARE(fake.items[at(store, a).rid].toObject()["content"_L1].toString(), u"b"_s);
    }
    void receives()
    {
        Fake fake;
        fake.projects[u"P9"_s] = QJsonObject{{u"id"_s, u"P9"_s}, {u"name"_s, u"Trabalho"_s}, {u"color"_s, u"blue"_s}};
        fake.items[u"A2"_s] = QJsonObject{{u"id"_s, u"A2"_s}, {u"content"_s, u"sub"_s}, {u"project_id"_s, u"P9"_s}, {u"parent_id"_s, u"B1"_s}};
        fake.items[u"B1"_s] = QJsonObject{{u"id"_s, u"B1"_s}, {u"content"_s, u"task"_s}, {u"project_id"_s, u"P9"_s}, {u"priority"_s, 4}, {u"due"_s, QJsonObject{{u"date"_s, u"2027-01-05T12:00:00Z"_s}, {u"timezone"_s, u"Europe/Paris"_s}, {u"string"_s, u"ogni lunedì"_s}, {u"lang"_s, u"it"_s}, {u"is_recurring"_s, true}}}};
        Tasks store(file());
        const QString mine = store.add({{u"text"_s, u"mine"_s}});
        store.link(u"me"_s);
        store.apply(fake.answer({}, true), {});
        QVERIFY(store.task(mine).isValid()); // it isn't there yet, but it is on its way
        QCOMPARE(at(store, u"A2"_s).parent, u"B1"_s);
        QCOMPARE(store.projectName(at(store, u"B1"_s).project), u"Trabalho"_s);
        QCOMPARE(QDateTime(QDate::fromString(at(store, u"B1"_s).date, Qt::ISODate), QTime::fromString(at(store, u"B1"_s).time, u"HH:mm"_s)), QDateTime(QDate(2027, 1, 5), QTime(12, 0), QTimeZone::UTC).toLocalTime());
        fake.talk(store);
        // a rule in a language that isn't read here: Todoist says when the next one is
        store.setDone(u"B1"_s, true);
        QVERIFY(at(store, u"B1"_s).done);
        store.batch();
        QJsonObject moved = fake.items[u"B1"_s].toObject();
        moved["due"_L1] = QJsonObject{{u"date"_s, u"2027-01-12"_s}, {u"string"_s, u"ogni lunedì"_s}, {u"lang"_s, u"it"_s}, {u"is_recurring"_s, true}};
        fake.items[u"B1"_s] = moved;
        const QString uuid = store.batch().first().toObject()["uuid"_L1].toString();
        QJsonObject answer = fake.answer({}, false);
        answer["sync_status"_L1] = QJsonObject{{uuid, u"ok"_s}};
        store.apply(answer, {uuid});
        QVERIFY(!at(store, u"B1"_s).done);
        QCOMPARE(at(store, u"B1"_s).date, u"2027-01-12"_s);
        store.edit(u"B1"_s, {{u"date"_s, u"2027-01-13"_s}}); // moved by hand, it keeps its own rule
        const QJsonObject due = store.batch().first().toObject()["args"_L1].toObject()["due"_L1].toObject();
        QCOMPARE(due["string"_L1].toString(), u"ogni lunedì"_s);
        QCOMPARE(due["lang"_L1].toString(), u"it"_s);
        fake.talk(store);
        // done elsewhere, then the list goes away
        moved = fake.items[u"B1"_s].toObject();
        moved["checked"_L1] = true;
        fake.items[u"B1"_s] = moved;
        fake.talk(store);
        QVERIFY(at(store, u"B1"_s).done);
        QJsonObject list = fake.projects[u"P9"_s].toObject();
        list["is_deleted"_L1] = true;
        fake.projects[u"P9"_s] = list;
        fake.talk(store);
        QVERIFY(!store.task(u"A2"_s).isValid());
        QCOMPARE(store.projects().size(), 1);
        store.unlink();
        QCOMPARE(store.all().size(), 0);
    }
    void deletesAfterTheUndo()
    {
        Fake fake;
        Tasks store(file());
        store.link(u"me"_s);
        store.apply(fake.answer({}, true), {});
        const QString a = store.add({{u"text"_s, u"a"_s}}), b = store.add({{u"text"_s, u"b"_s}});
        fake.talk(store);
        store.remove(a);
        fake.talk(store); // it still waits, and Todoist doesn't bring it back
        QVERIFY(!store.task(a).isValid());
        QCOMPARE(fake.items.size(), 2);
        store.restore(a);
        QCOMPARE(store.waiting(), 0);
        QVERIFY(store.task(a).isValid());
        // gone in Todoist: a change here is refused, and then both agree
        store.edit(b, {{u"text"_s, u"bb"_s}});
        fake.items.remove(at(store, b).rid);
        QCOMPARE(fake.talk(store), u"not found"_s);
        QCOMPARE(store.syncToken(), u"*"_s);
        fake.talk(store);
        QVERIFY(!store.task(b).isValid());
        QVERIFY(store.task(a).isValid());
    }
    void reminds()
    {
        const QDateTime now(QDate(2026, 12, 23), QTime(9, 0));
        Task a, b, c;
        a.date = b.date = c.date = u"2026-12-23"_s;
        a.time = u"09:00"_s;
        b.time = u"09:01"_s;
        QCOMPARE(Reminders::between({a, b, c}, now.addSecs(-15), now).size(), 1);
        QCOMPARE(Reminders::between({a, b, c}, now, now.addSecs(15)).size(), 0);
    }
    void exportsAndImports()
    {
        Tasks from(file());
        const QString work = from.addProject(u"Work"_s, u"blue"_s);
        const QString a = from.add({{u"text"_s, u"a"_s}, {u"project"_s, work}, {u"date"_s, u"2026-12-24"_s}, {u"time"_s, u"09:00"_s}, {u"labels"_s, QStringList{u"x"_s}}});
        const QString b = from.add({{u"text"_s, u"b"_s}, {u"parent"_s, a}});
        const QString c = from.add({{u"text"_s, u"c"_s}});
        from.remove(c); // deleted ones don't go
        const QJsonObject out = from.exported();
        QCOMPARE(out["tasks"_L1].toArray().size(), 2);

        // into a list with the same name, next to what is there, and only once
        Tasks to({});
        const QString mine = to.addProject(u"work"_s, u"red"_s);
        to.add({{u"text"_s, u"mine"_s}});
        QCOMPARE(to.import(out, false), (QJsonObject{{u"tasks"_s, 2}, {u"lists"_s, 0}}));
        QCOMPARE(to.import(out, false), (QJsonObject{{u"tasks"_s, 0}, {u"lists"_s, 0}}));
        QCOMPARE(to.all().size(), 3);
        Task wanted = at(from, a);
        wanted.project = mine;
        QCOMPARE(at(to, a), wanted);
        QCOMPARE(at(to, b).parent, a);
        QCOMPARE(at(to, b).project, mine);
        // deleted here on purpose, a file brings it back
        to.remove(b);
        to.clearDone({});
        QVERIFY(!to.import({{u"app"_s, u"other"_s}, {u"tasks"_s, QJsonArray()}}, true)["problem"_L1].toString().isEmpty());
        QCOMPARE(to.projects().size(), 2);
    }
    void importsWhatIsWrong()
    {
        const auto task = [](const QJsonObject &more) { QJsonObject out{{u"text"_s, u"t"_s}}; for (auto it = more.begin(); it != more.end(); ++it) out[it.key()] = it.value(); return out; };
        Tasks store({});
        store.import({{u"app"_s, u"vitro-tasks"_s}, {u"version"_s, 1}, {u"tasks"_s, QJsonArray{
            task({{u"id"_s, u"1"_s}, {u"parent"_s, u"2"_s}}), task({{u"id"_s, u"2"_s}, {u"parent"_s, u"1"_s}}), // a circle
            task({{u"id"_s, u"3"_s}, {u"parent"_s, u"nobody"_s}, {u"project"_s, u"nowhere"_s}, {u"date"_s, u"soon"_s}, {u"time"_s, u"99:99"_s}, {u"priority"_s, 40}}),
            task({{u"id"_s, u"4"_s}, {u"text"_s, u" "_s}}), 7}}}, false);
        QCOMPARE(store.all().size(), 3);
        QVERIFY(at(store, u"1"_s).parent.isEmpty() != at(store, u"2"_s).parent.isEmpty());
        const Task three = at(store, u"3"_s);
        QCOMPARE(three.parent + three.date + three.time, QString());
        QCOMPARE(three.project, u"inbox"_s);
        QCOMPARE(three.priority, 4);
    }
    void importsIntoTodoist()
    {
        Fake fake;
        Tasks store(file());
        store.link(u"me"_s);
        store.apply(fake.answer({}, true), {});
        const QString a = store.add({{u"text"_s, u"a"_s}});
        fake.talk(store);
        const QJsonObject out = store.exported();
        QVERIFY(store.import(out, true).contains("problem"_L1));
        // from another computer with the same account: the same task under another id
        QJsonObject other = out;
        QJsonArray tasks = out["tasks"_L1].toArray();
        QJsonObject same = tasks[0].toObject(), fresh = same;
        same[u"id"_s] = u"elsewhere"_s;
        fresh[u"id"_s] = u"new"_s;
        fresh[u"rid"_s] = u"T99"_s;
        fresh[u"text"_s] = u"b"_s;
        fresh[u"parent"_s] = u"elsewhere"_s;
        other[u"tasks"_s] = QJsonArray{same, fresh};
        QCOMPARE(store.import(other, false)["tasks"_L1].toInt(), 1);
        QCOMPARE(at(store, u"new"_s).parent, a);
        fake.talk(store);
        QCOMPARE(fake.items.size(), 2);
        // what another account calls them means nothing
        store.unlink();
        Tasks back({});
        back.import(out, true);
        QVERIFY(!at(back, a).rid.isEmpty());
        back.link(u"somebody"_s);
        QVERIFY(at(back, a).rid.isEmpty());
        QCOMPARE(back.waiting(), 1);
    }
    void answersTheAssistant()
    {
        Tasks store({});
        const QString today = QDate::currentDate().toString(Qt::ISODate), late = QDate::currentDate().addDays(-1).toString(Qt::ISODate);
        const QString a = store.add({{u"text"_s, u"a"_s}, {u"date"_s, today}, {u"time"_s, u"10:00"_s}}), b = store.add({{u"text"_s, u"b"_s}, {u"date"_s, late}, {u"notes"_s, u"Blue one"_s}});
        store.add({{u"text"_s, u"below"_s}, {u"parent"_s, a}});
        store.add({{u"text"_s, u"some day"_s}});
        const auto ask = [&](const QString &tool, const QJsonObject &args) {
            const QJsonObject out = Mcp::answer({{u"id"_s, 1}, {u"method"_s, u"tools/call"_s}, {u"params"_s, QJsonObject{{u"name"_s, tool}, {u"arguments"_s, args}}}}, store, [] { return true; });
            return QJsonDocument::fromJson(out["result"_L1]["content"_L1][0]["text"_L1].toString().toUtf8()).object();
        };
        const QJsonObject now = ask(u"list_tasks"_s, {{u"when"_s, u"today"_s}});
        QCOMPARE(now["total"_L1].toInt(), 2);
        QCOMPARE(now["tasks"_L1][0]["id"_L1].toString(), b);
        QVERIFY(now["tasks"_L1][0]["overdue"_L1].toBool());
        QCOMPARE(now["tasks"_L1][1]["subtasks"_L1].toString(), u"0 of 1 done"_s);
        QCOMPARE(ask(u"list_tasks"_s, {})["total"_L1].toInt(), 3);
        QCOMPARE(ask(u"list_tasks"_s, {{u"search"_s, u"blue"_s}})["total"_L1].toInt(), 1);
        QCOMPARE(ask(u"get_task"_s, {{u"id"_s, a}})["subtasks"_L1].toArray().size(), 1);
        QVERIFY(ask(u"get_task"_s, {{u"id"_s, u"none"_s}}).isEmpty());
        QVERIFY(Mcp::answer({{u"method"_s, u"notifications/initialized"_s}}, store, [] { return true; }).isEmpty());
        QVERIFY(Mcp::answer({{u"id"_s, 1}, {u"method"_s, u"tools/call"_s}, {u"params"_s, QJsonObject{{u"name"_s, u"remove"_s}}}}, store, [] { return true; }).contains("error"_L1));
    }
};

QTEST_GUILESS_MAIN(TestCore)
#include "tst_core.moc"
