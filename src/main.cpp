#include "CaptureController.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTimer>
#include <QUrl>
#include <QtGlobal>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QGuiApplication::setOrganizationName(QStringLiteral("Rabiska"));
    QGuiApplication::setApplicationName(QStringLiteral("Rabiska"));

    CaptureController controller;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("captureController"), &controller);
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        [] { QCoreApplication::exit(1); },
        Qt::QueuedConnection);

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    engine.loadFromModule("Rabiska", "Main");
#else
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Rabiska/qml/Main.qml")));
#endif

    if (qEnvironmentVariableIsSet("RABISKA_CI_SMOKE"))
        QTimer::singleShot(300, &app, &QCoreApplication::quit);

    return app.exec();
}
