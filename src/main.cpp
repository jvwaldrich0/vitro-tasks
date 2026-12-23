// SPDX-License-Identifier: GPL-3.0-or-later
#include "mirror.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusMessage>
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
    Q_PROPERTY(qreal pace READ pace CONSTANT) // of the animations, as set for the desktop: 0 is none
    Q_PROPERTY(QString person READ person WRITE setPerson NOTIFY personChanged) // the first name, for the greeting

public:
    using QObject::QObject;
    qreal pace() const { return qBound(0.0, QSettings(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/kdeglobals"_s, QSettings::IniFormat).value(u"KDE/AnimationDurationFactor"_s, 1.0).toDouble(), 4.0); }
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
    void personChanged();
};

// There is one window. The service and a second start ask it to show itself.
class Window : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.jvwaldrich0.VitroTasks.Window")

public:
    using QObject::QObject;

public Q_SLOTS:
    Q_SCRIPTABLE void Show(const QString &id) { Q_EMIT asked(id); }

Q_SIGNALS:
    void asked(const QString &id);
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv); // the file dialog of KDE is only for programs with widgets
    app.setOrganizationName(u"vitro-tasks"_s);
    app.setApplicationName(u"vitro-tasks"_s);
    app.setApplicationVersion(QStringLiteral(APP_VERSION));
    app.setDesktopFileName(QStringLiteral(APP_ID));
    app.setApplicationDisplayName(u"Vitro Tasks"_s);
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral(APP_ID), QIcon(u":/icon.svg"_s)));

    QTranslator translator;
    if (translator.load(QLocale(), u"vitro-tasks"_s, u"_"_s, u":/i18n"_s))
        app.installTranslator(&translator);

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    parser.process(app);

    const QString name = QStringLiteral(APP_ID) + u".Window"_s;
    Window door;
    auto bus = QDBusConnection::sessionBus();
    bus.registerObject(u"/Window"_s, &door, QDBusConnection::ExportScriptableContents);
    if (bus.isConnected() && !bus.registerService(name)) {
        bus.call(QDBusMessage::createMethodCall(name, u"/Window"_s, name, u"Show"_s) << QString());
        return 0;
    }
    Mirror store;
    Link todoist;
    App control;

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
    QObject::connect(&door, &Window::asked, &app, open);
    open({});
    store.refresh(); // with the window there, to tell when the service isn't
    todoist.refresh();
    return app.exec();
}

#include "main.moc"
