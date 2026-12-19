#include "CaptureController.h"
#include "CollectionFavorites.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QSettings>
#include <QTimer>
#include <QUrl>

#include <QObject>
#include <QString>

class ThemeSettings final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY modeChanged)

public:
    explicit ThemeSettings(QObject *parent = nullptr)
        : QObject(parent)
    {
        const QString saved = m_settings.value(QStringLiteral("appearance/mode"),
                                               QStringLiteral("light")).toString();
        m_mode = saved == QStringLiteral("dark") ? saved : QStringLiteral("light");
    }

    QString mode() const { return m_mode; }

    void setMode(const QString &mode)
    {
        const QString normalized = mode == QStringLiteral("dark")
            ? QStringLiteral("dark") : QStringLiteral("light");
        if (m_mode == normalized)
            return;
        m_mode = normalized;
        m_settings.setValue(QStringLiteral("appearance/mode"), m_mode);
        emit modeChanged();
    }

signals:
    void modeChanged();

private:
    QSettings m_settings;
    QString m_mode;
};

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QGuiApplication::setOrganizationName(QStringLiteral("Rabiska"));
    QGuiApplication::setApplicationName(QStringLiteral("Rabiska"));

    ThemeSettings themeSettings;
    CollectionFavorites collectionFavorites;
    CaptureController controller;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("captureController"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("themeSettings"), &themeSettings);
    engine.rootContext()->setContextProperty(QStringLiteral("collectionFavorites"), &collectionFavorites);
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        [] { QCoreApplication::exit(1); },
        Qt::QueuedConnection);

    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));

    if (qEnvironmentVariableIsSet("RABISKA_CI_SMOKE"))
        QTimer::singleShot(300, &app, &QCoreApplication::quit);

    return app.exec();
}

#include "main.moc"
