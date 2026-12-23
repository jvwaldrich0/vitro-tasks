// SPDX-License-Identifier: GPL-3.0-or-later
// The service that keeps the tasks: it is there from login on, with or without the window.
#include "mcp.h"
#include "reminders.h"
#include "service.h"
#include "todoist.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QLocale>
#include <QLockFile>
#include <QStandardPaths>
#include <QTranslator>

using namespace Qt::StringLiterals;

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    app.setOrganizationName(u"vitro-tasks"_s);
    app.setApplicationName(u"vitro-tasks"_s);
    app.setApplicationVersion(QStringLiteral(APP_VERSION));
    QTranslator translator;
    if (translator.load(QLocale(), u"vitro-tasks"_s, u"_"_s, u":/i18n"_s))
        app.installTranslator(&translator);

    QCommandLineParser parser;
    parser.setApplicationDescription(u"Keeps the tasks of Vitro Tasks"_s);
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption mcp(u"mcp"_s, u"Let an assistant read the tasks, over the Model Context Protocol"_s);
    parser.addOption(mcp);
    parser.process(app);
    if (parser.isSet(mcp))
        return Mcp::serve();

    const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/vitro-tasks/"_s;
    QDir().mkpath(folder);
    QLockFile lock(folder + u"lock"_s); // two of them would write the same file
    lock.setStaleLockTime(0); // only the end of the one that has it lets it go
    if (!lock.tryLock(3000)) {
        qWarning("The service is already running");
        return 1;
    }
    Tasks store(folder + u"tasks.json"_s);
    Todoist todoist(&store, QUrl(qEnvironmentVariable("VITRO_TASKS_SERVER")), qEnvironmentVariable("VITRO_TASKS_TOKEN")); // for the tests
    Service service(&store, &todoist);
    if (!service.claim()) {
        qWarning("There is no session bus, or another program has the name " APP_ID);
        return 1;
    }
    Reminders reminders(&store);
    QObject::connect(&reminders, &Reminders::opened, &service, &Service::Show);

    store.backup();
    QTimer daily;
    QObject::connect(&daily, &QTimer::timeout, &store, &Tasks::backup);
    daily.start(600'000); // it only copies when the day has none
    todoist.start();
    // everything that was answered is on the disk already, so there is nothing to do when it is told to end
    return app.exec();
}
