#include "CaptureController.h"
#include "CollectionFavorites.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QSettings>
#include <QTimer>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QDir>
#include <QFileInfo>
#include <QMetaObject>
#include <QStandardPaths>
#include <QUrl>
#include <QStringList>
#include <cstdio>
#include <memory>
#include <atomic>

#include <QObject>
#include <QString>

namespace {
std::atomic_bool smokeFailureSeen{false};

void smokeMessageHandler(QtMsgType type, const QMessageLogContext &, const QString &message)
{
    if (type == QtWarningMsg || type == QtCriticalMsg || type == QtFatalMsg)
        smokeFailureSeen.store(true);

    const char *label = type == QtWarningMsg ? "WARNING"
        : type == QtCriticalMsg ? "CRITICAL"
        : type == QtFatalMsg ? "FATAL" : "QT";
    const QByteArray bytes = message.toLocal8Bit();
    std::fprintf(stderr, "Qt %s: %s\n", label, bytes.constData());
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
    const bool smokeMode = qEnvironmentVariable("RABISKA_CI_SMOKE") == QStringLiteral("1");
    if (smokeMode)
        qInstallMessageHandler(smokeMessageHandler);
    std::unique_ptr<QTemporaryDir> smokeDirectory;

    if (smokeMode) {
        smokeDirectory = std::make_unique<QTemporaryDir>();
        if (!smokeDirectory->isValid()) {
            std::fprintf(stderr, "SMOKE FAILURE: não foi possível criar o diretório temporário.\n");
            return 80;
        }

        const QString root = smokeDirectory->path();
        const QStringList directories{
            QStringLiteral("home"), QStringLiteral("data"),
            QStringLiteral("config"), QStringLiteral("cache"),
            QStringLiteral("database")
        };
        for (const QString &directory : directories) {
            if (!QDir().mkpath(root + QLatin1Char('/') + directory)) {
                std::fprintf(stderr, "SMOKE FAILURE: não foi possível criar diretório temporário.\n");
                return 80;
            }
        }
        qputenv("HOME", (root + QStringLiteral("/home")).toUtf8());
        qputenv("XDG_DATA_HOME", (root + QStringLiteral("/data")).toUtf8());
        qputenv("XDG_CONFIG_HOME", (root + QStringLiteral("/config")).toUtf8());
        qputenv("XDG_CACHE_HOME", (root + QStringLiteral("/cache")).toUtf8());
    }

    QGuiApplication app(argc, argv);
    QGuiApplication::setOrganizationName(QStringLiteral("Rabiska"));
    QGuiApplication::setApplicationName(QStringLiteral("Rabiska"));

    if (smokeMode) {
        const QString settingsPath = QSettings().fileName();
        if (!settingsPath.startsWith(smokeDirectory->path() + QLatin1Char('/'))) {
            std::fprintf(stderr, "SMOKE FAILURE: QSettings não está isolado no diretório temporário.\n");
            return 81;
        }
    }

    ThemeSettings themeSettings;
    CollectionFavorites collectionFavorites;
    const QString databasePath = smokeMode
        ? smokeDirectory->filePath(QStringLiteral("database/rabiska.sqlite"))
        : QString();
    CaptureController controller(nullptr, databasePath);
    if (smokeMode && !controller.error().isEmpty()) {
        std::fprintf(stderr, "SMOKE FAILURE: banco temporário não abriu: %s\n",
                     controller.error().toLocal8Bit().constData());
        return 82;
    }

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

    QTimer smokePoller;
    QElapsedTimer smokeElapsed;
    if (smokeMode) {
        smokePoller.setInterval(20);
        smokeElapsed.start();
        int state = 0;
        QObject *rootObject = nullptr;
        QObject *captureField = nullptr;
        QObject *indexList = nullptr;
        QObject *scheduleDialog = nullptr;
        QObject *todayButton = nullptr;
        QObject *indexButton = nullptr;

        auto failSmoke = [&app, &smokePoller](const QString &reason) {
            std::fprintf(stderr, "SMOKE FAILURE: %s\n", reason.toLocal8Bit().constData());
            smokePoller.stop();
            app.exit(2);
        };

        QObject::connect(&smokePoller, &QTimer::timeout, &app, [&] {
            if (smokeFailureSeen.load()) {
                failSmoke(QStringLiteral("Qt emitiu QtWarningMsg ou QtCriticalMsg."));
                return;
            }
            if (smokeElapsed.elapsed() > 5000) {
                const int indexCount = indexList ? indexList->property("count").toInt() : -1;
                const bool indexVisible = indexList && indexList->property("visible").toBool();
                const QVariantList modelRows = rootObject
                    ? rootObject->property("indexRows").toList() : QVariantList{};
                QObject *contentItem = indexList
                    ? indexList->property("contentItem").value<QObject *>() : nullptr;
                const int renderedSections = contentItem
                    ? contentItem->findChildren<QObject *>(
                          QStringLiteral("indexSectionDelegate"), Qt::FindChildrenRecursively).size()
                    : -1;
                failSmoke(QStringLiteral(
                    "timeout no smoke, etapa %1: view=%2, indexVisible=%3, modelRows=%4, "
                    "listCount=%5, renderedSections=%6.")
                    .arg(state)
                    .arg(controller.view())
                    .arg(indexVisible)
                    .arg(modelRows.size())
                    .arg(indexCount)
                    .arg(renderedSections));
                return;
            }

            if (!rootObject && !engine.rootObjects().isEmpty()) {
                rootObject = engine.rootObjects().first();
                captureField = rootObject->findChild<QObject *>(QStringLiteral("captureField"));
                indexList = rootObject->findChild<QObject *>(QStringLiteral("indexList"));
                scheduleDialog = rootObject->findChild<QObject *>(QStringLiteral("scheduleDialog"));
                todayButton = rootObject->findChild<QObject *>(QStringLiteral("sidebar-daily"));
                indexButton = rootObject->findChild<QObject *>(QStringLiteral("sidebar-index"));
            }

            switch (state) {
            case 0:
                if (!rootObject || !rootObject->property("visible").toBool())
                    return;
                if (!captureField || !captureField->property("visible").toBool()) {
                    failSmoke(QStringLiteral("janela abriu, mas o campo de captura não foi encontrado/mostrado."));
                    return;
                }
                if (!todayButton || !indexButton || !indexList || !scheduleDialog) {
                    failSmoke(QStringLiteral("elementos de navegação, índice ou diálogo não foram criados."));
                    return;
                }
                if (!QMetaObject::invokeMethod(todayButton, "clicked", Qt::DirectConnection)) {
                    failSmoke(QStringLiteral("não foi possível acionar a navegação Hoje."));
                    return;
                }
                if (!controller.capture(QStringLiteral("~ CI smoke #ci-index"))) {
                    failSmoke(QStringLiteral("captura de teste falhou: ") + controller.error());
                    return;
                }
                if (controller.entries().isEmpty() || !QFileInfo::exists(databasePath)) {
                    failSmoke(QStringLiteral("captura não apareceu no repositório temporário."));
                    return;
                }
                state = 1;
                return;

            case 1:
                if (controller.view() != QStringLiteral("daily"))
                    return;
                if (!QMetaObject::invokeMethod(indexButton, "clicked", Qt::DirectConnection)) {
                    failSmoke(QStringLiteral("não foi possível acionar a navegação Índice."));
                    return;
                }
                state = 2;
                return;

            case 2: {
                QObject *contentItem = indexList->property("contentItem").value<QObject *>();
                const auto sections = contentItem
                    ? contentItem->findChildren<QObject *>(
                          QStringLiteral("indexSectionDelegate"), Qt::FindChildrenRecursively)
                    : QList<QObject *>{};
                if (controller.view() != QStringLiteral("index")
                    || !indexList->property("visible").toBool()
                    || indexList->property("count").toInt() < 4
                    || sections.size() < 2)
                    return;
                if (!QMetaObject::invokeMethod(todayButton, "clicked", Qt::DirectConnection)) {
                    failSmoke(QStringLiteral("não foi possível retornar à navegação Hoje."));
                    return;
                }
                state = 3;
                return;
            }

            case 3:
                if (controller.view() != QStringLiteral("daily"))
                    return;
                if (!QMetaObject::invokeMethod(scheduleDialog, "open", Qt::DirectConnection)) {
                    failSmoke(QStringLiteral("não foi possível abrir o diálogo de agendamento."));
                    return;
                }
                state = 4;
                return;

            case 4:
                if (!scheduleDialog->property("visible").toBool())
                    return;
                if (!QMetaObject::invokeMethod(scheduleDialog, "close", Qt::DirectConnection)) {
                    failSmoke(QStringLiteral("não foi possível fechar o diálogo de agendamento."));
                    return;
                }
                state = 5;
                return;

            case 5:
                if (scheduleDialog->property("visible").toBool())
                    return;
                if (smokeFailureSeen) {
                    failSmoke(QStringLiteral("Qt emitiu warning/critical durante a navegação."));
                    return;
                }
                std::fprintf(stderr,
                    "SMOKE PASSOU: janela, captura, Hoje, Índice com seções renderizadas e diálogo.\n");
                smokePoller.stop();
                app.exit(0);
                return;
            }
        });
        smokePoller.start();
    }

    return app.exec();
}

#include "main.moc"
