// SPDX-License-Identifier: GPL-3.0-or-later
#include "reminders.h"
#include "service.h"
#include "todoist.h"

#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QTranslator>
#include <pwd.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

// What the window asks of the program.
class App : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool background READ background WRITE setBackground NOTIFY backgroundChanged) // goes on without the window, also from login
    Q_PROPERTY(QString person READ person WRITE setPerson NOTIFY personChanged) // the first name, for the greeting

public:
    using QObject::QObject;
    static QString autostart() { return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/autostart/"_s + QStringLiteral(APP_ID) + u".desktop"_s; }
    bool background() const { return QSettings().value(u"background"_s, true).toBool(); }
    void setBackground(bool on)
    {
        QSettings().setValue(u"background"_s, on);
        if (on)
            writeAutostart();
        else
            QFile::remove(autostart());
        Q_EMIT backgroundChanged();
    }
    static void writeAutostart()
    {
        QDir().mkpath(QFileInfo(autostart()).absolutePath());
        QFile file(autostart());
        if (file.open(QIODevice::WriteOnly))
            file.write(u"[Desktop Entry]\nType=Application\nName=Vitro Tasks\nExec=\"%1\" --background\nIcon=%2\nX-KDE-autostart-phase=2\n"_s.arg(QCoreApplication::applicationFilePath(), QStringLiteral(APP_ID)).toUtf8());
    }
    QString person() const
    {
        if (const QVariant said = QSettings().value(u"person"_s); said.isValid())
            return said.toString();
        const passwd *me = getpwuid(getuid());
        return me ? QString::fromLocal8Bit(me->pw_gecos).section(u',', 0, 0).section(u' ', 0, 0) : QString();
    }
    void setPerson(const QString &name)
    {
        QSettings().setValue(u"person"_s, name.simplified());
        Q_EMIT personChanged();
    }

Q_SIGNALS:
    void backgroundChanged();
    void personChanged();
};

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setOrganizationName(u"vitro-tasks"_s);
    app.setApplicationName(u"vitro-tasks"_s);
    app.setApplicationVersion(QStringLiteral(APP_VERSION));
    app.setDesktopFileName(QStringLiteral(APP_ID));
    app.setApplicationDisplayName(u"Vitro Tasks"_s);
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral(APP_ID), QIcon(u":/icon.svg"_s)));
    app.setQuitOnLastWindowClosed(false);

    QTranslator translator;
    if (translator.load(QLocale(), u"vitro-tasks"_s, u"_"_s, u":/i18n"_s))
        app.installTranslator(&translator);

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption quiet(u"background"_s, QCoreApplication::translate("main", "Start without the window"));
    parser.addOption(quiet);
    parser.process(app);

    Tasks store(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/vitro-tasks/tasks.json"_s);
    Service service(&store);
    if (!service.claim() && QDBusConnection::sessionBus().isConnected()) { // the one that is running shows itself
        if (!parser.isSet(quiet)) {
            auto call = QDBusMessage::createMethodCall(QStringLiteral(APP_ID), u"/Tasks"_s, QStringLiteral(APP_ID), u"Show"_s);
            QDBusConnection::sessionBus().call(call << QString());
        }
        return 0;
    }
    Todoist todoist(&store, QUrl(qEnvironmentVariable("VITRO_TASKS_SERVER")), qEnvironmentVariable("VITRO_TASKS_TOKEN")); // for the tests
    Reminders reminders(&store);
    App control;
    if (control.background() && !QFile::exists(App::autostart()))
        App::writeAutostart();

    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    const auto open = [&](const QString &id) {
        if (engine.rootObjects().isEmpty()) {
            engine.setInitialProperties({{u"store"_s, QVariant::fromValue(&store)}, {u"todoist"_s, QVariant::fromValue(&todoist)}, {u"control"_s, QVariant::fromValue(&control)}});
            engine.loadFromModule("VitroTasks", "Main");
        }
        if (!engine.rootObjects().isEmpty())
            QMetaObject::invokeMethod(engine.rootObjects().constFirst(), "come", Q_ARG(QVariant, id));
    };
    QObject::connect(&service, &Service::shown, &app, open);
    QObject::connect(&reminders, &Reminders::opened, &app, open);
    todoist.start();
    if (!parser.isSet(quiet))
        open({});
    return app.exec();
}

#include "main.moc"
