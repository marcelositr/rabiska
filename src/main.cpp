#include "CaptureController.h"
#include "CollectionFavorites.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <cstdio>

#include <QObject>
#include <QString>

namespace {
bool smokeWarningSeen = false;

void smokeMessageHandler(QtMsgType type, const QMessageLogContext &, const QString &message)
{
    if (type == QtWarningMsg)
        smokeWarningSeen = true;
    const QByteArray bytes = message.toLocal8Bit();
    std::fprintf(stderr, "%s\\n", bytes.constData());
}
}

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
    const bool smokeMode = qEnvironmentVariableIsSet("RABISKA_CI_SMOKE");
    if (smokeMode)
        qInstallMessageHandler(smokeMessageHandler);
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

    if (smokeMode) {
        controller.capture(QStringLiteral("~ CI smoke #ci-index"));
        controller.navigate(QStringLiteral("index"));
        collectionFavorites.toggleFavorite(QStringLiteral("ci-index"));
        QTimer::singleShot(150, [&collectionFavorites] {
            collectionFavorites.toggleFavorite(QStringLiteral("ci-index"));
        });
        QTimer::singleShot(400, [&app] {
            app.exit(smokeWarningSeen ? 2 : 0);
        });
    }

    return app.exec();
}

#include "main.moc"
