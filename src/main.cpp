// SPDX-License-Identifier: GPL-3.0-or-later
#include "CaptureController.h"
#include "CollectionFavorites.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#ifdef Q_OS_ANDROID
#include <QQuickStyle>
#endif
#include <QQmlContext>
#include <QSettings>
#include <QTimer>
#include <QEventLoop>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QDir>
#include <QFileInfo>
#include <QMetaObject>
#include <QStandardPaths>
#include <QQuickWindow>
#include <QQuickItem>
#include <QPointF>
#include <QPointer>
#include <QImage>
#include <QColor>
#include <QKeyEvent>
#include <QEvent>
#include <QDate>
#include <QUrl>
#include <QStringList>
#include <cstdio>
#include <functional>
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

class RecordUndoEventFilter final : public QObject
{
public:
    explicit RecordUndoEventFilter(CaptureController *controller)
        : m_controller(controller)
    {
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        Q_UNUSED(watched);
        if (event->type() != QEvent::KeyPress || !m_controller)
            return false;

        const auto *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->key() != Qt::Key_Z
            || keyEvent->modifiers() != Qt::ControlModifier
            || keyEvent->isAutoRepeat()
            || QGuiApplication::modalWindow()) {
            return false;
        }

        m_controller->undo();
        return true;
    }

private:
    CaptureController *m_controller = nullptr;
};

class ThemeSettings final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY modeChanged)
    Q_PROPERTY(QString captureDraft READ captureDraft WRITE setCaptureDraft NOTIFY captureDraftChanged)

public:
    explicit ThemeSettings(QObject *parent = nullptr)
        : QObject(parent)
    {
        const QString saved = m_settings.value(QStringLiteral("appearance/mode"),
                                               QStringLiteral("light")).toString();
        m_mode = saved == QStringLiteral("dark") ? saved : QStringLiteral("light");
        m_captureDraft = m_settings.value(QStringLiteral("capture/draft")).toString();
    }

    QString mode() const { return m_mode; }
    QString captureDraft() const { return m_captureDraft; }

    void setCaptureDraft(const QString &draft)
    {
        if (m_captureDraft == draft)
            return;
        m_captureDraft = draft;
        m_settings.setValue(QStringLiteral("capture/draft"), m_captureDraft);
        emit captureDraftChanged();
    }

    Q_INVOKABLE void persistCaptureDraft(const QString &draft)
    {
        setCaptureDraft(draft);
        m_settings.sync();
    }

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
    void captureDraftChanged();

private:
    QSettings m_settings;
    QString m_mode;
    QString m_captureDraft;
};

int main(int argc, char *argv[])
{
#ifdef Q_OS_ANDROID
    qputenv("QT_QUICK_CONTROLS_MATERIAL_VARIANT", "Normal");
    QQuickStyle::setStyle(QStringLiteral("Material"));
#endif
    const bool smokeMode = qEnvironmentVariable("RABISKA_CI_SMOKE") == QStringLiteral("1");
    const bool visualCaptureMode = qEnvironmentVariable("RABISKA_CI_VISUALS") == QStringLiteral("1");
    const bool isolatedMode = smokeMode || visualCaptureMode;
    if (smokeMode || visualCaptureMode)
        qInstallMessageHandler(smokeMessageHandler);
    std::unique_ptr<QTemporaryDir> smokeDirectory;

    if (isolatedMode) {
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
    QGuiApplication::setDesktopFileName(QStringLiteral("io.github.marcelositr.Rabiska"));

    if (isolatedMode) {
        const QString settingsPath = QSettings().fileName();
        if (!settingsPath.startsWith(smokeDirectory->path() + QLatin1Char('/'))) {
            std::fprintf(stderr, "SMOKE FAILURE: QSettings não está isolado no diretório temporário.\n");
            return 81;
        }
    }

    ThemeSettings themeSettings;
    CollectionFavorites collectionFavorites;
    const QString databasePath = isolatedMode
        ? smokeDirectory->filePath(QStringLiteral("database/rabiska.sqlite"))
        : QString();
    CaptureController controller(nullptr, databasePath);
    RecordUndoEventFilter recordUndoFilter(&controller);
    app.installEventFilter(&recordUndoFilter);
    if (smokeMode && !controller.error().isEmpty()) {
        std::fprintf(stderr, "SMOKE FAILURE: banco temporário não abriu: %s\n",
                     controller.error().toLocal8Bit().constData());
        return 82;
    }

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("captureController"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("themeSettings"), &themeSettings);
    engine.rootContext()->setContextProperty(QStringLiteral("collectionFavorites"), &collectionFavorites);
    engine.rootContext()->setContextProperty(QStringLiteral("visualTestMode"), visualCaptureMode);
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        [] { QCoreApplication::exit(1); },
        Qt::QueuedConnection);

    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));

    if (visualCaptureMode) {
        QTimer::singleShot(500, &app, [&] {
            if (engine.rootObjects().isEmpty()) {
                std::fprintf(stderr, "VISUAL CAPTURE FAILURE: janela QML não foi criada.\n");
                app.exit(83);
                return;
            }

            QObject *rootObject = engine.rootObjects().first();
            auto *renderedWindow = qobject_cast<QQuickWindow *>(rootObject);
            if (!renderedWindow) {
                std::fprintf(stderr, "VISUAL CAPTURE FAILURE: raiz QML não é uma janela.\n");
                app.exit(84);
                return;
            }

            rootObject->setProperty("width", 360);
            rootObject->setProperty("height", 760);
            QCoreApplication::processEvents();

            const QString outputPath = qEnvironmentVariable(
                "RABISKA_VISUAL_OUTPUT",
                QDir::currentPath() + QStringLiteral("/rabiska-visuals"));
            if (!QDir().mkpath(outputPath)) {
                std::fprintf(stderr, "VISUAL CAPTURE FAILURE: não foi possível criar a pasta de saída.\n");
                app.exit(85);
                return;
            }

            auto settleFrame = [] {
                QEventLoop loop;
                QTimer::singleShot(240, &loop, &QEventLoop::quit);
                loop.exec();
                QCoreApplication::processEvents();
            };

            auto saveFrame = [&](const QString &fileName) {
                QImage frame = renderedWindow->grabWindow();
                if (frame.isNull()) {
                    std::fprintf(stderr, "VISUAL CAPTURE FAILURE: grabWindow retornou imagem vazia.\n");
                    return false;
                }
                if (frame.size() != QSize(720, 1520)) {
                    std::fprintf(stderr,
                        "VISUAL CAPTURE FAILURE: 360x760 lógicos com escala 2 deveria gerar 720x1520, recebeu %dx%d.\n",
                        frame.width(), frame.height());
                    return false;
                }

                const QSize sourceSize = frame.size();

                const QString filePath = QDir(outputPath).filePath(fileName);
                if (!frame.save(filePath)) {
                    std::fprintf(stderr, "VISUAL CAPTURE FAILURE: não foi possível salvar %s.\n",
                                 filePath.toLocal8Bit().constData());
                    return false;
                }

                std::fprintf(stdout, "VISUAL SNAPSHOT: %s %dx%d (source %dx%d)\n",
                             filePath.toLocal8Bit().constData(),
                             frame.width(), frame.height(), sourceSize.width(), sourceSize.height());
                return true;
            };

            bool ok = true;
            const QString longEntryText = QStringLiteral(
                "Texto longo para validar o editor compacto e a segunda linha sem quebrar palavras");
            const QString monthEntryText = QStringLiteral("Entrada agendada neste mês");
            const QString futureEntryText = QStringLiteral("Entrada reservada para o próximo mês");

            if (!controller.capture(QStringLiteral("+ * ! ") + longEntryText
                                    + QStringLiteral(" #compacto"))
                || !controller.capture(QStringLiteral("+ ") + monthEntryText
                                       + QStringLiteral(" #mes"))
                || !controller.capture(QStringLiteral("+ ") + futureEntryText
                                       + QStringLiteral(" #futuro"))) {
                std::fprintf(stderr, "VISUAL CAPTURE FAILURE: não foi possível criar entradas de demonstração.\n");
                app.exit(87);
                return;
            }

            auto findEntryId = [&controller](const QString &text) {
                for (const QVariant &entry : controller.entries()) {
                    const QVariantMap row = entry.toMap();
                    if (row.value(QStringLiteral("text")).toString() == text)
                        return row.value(QStringLiteral("id")).toString();
                }
                return QString();
            };

            const QString overdueEntryId = findEntryId(longEntryText);
            const QString monthEntryId = findEntryId(monthEntryText);
            const QString futureEntryId = findEntryId(futureEntryText);
            const QDate yesterday = QDate::currentDate().addDays(-1);
            const QDate today = QDate::currentDate();
            const QDate nextMonth = today.addMonths(1);
            const QString overdueDate = yesterday.toString(Qt::ISODate);
            const QString todayDate = today.toString(Qt::ISODate);
            const QString futureMonth = nextMonth.toString(QStringLiteral("yyyy-MM"));

            if (overdueEntryId.isEmpty() || monthEntryId.isEmpty() || futureEntryId.isEmpty()
                || !controller.schedule(overdueEntryId, overdueDate)
                || !controller.schedule(monthEntryId, todayDate)
                || !controller.schedule(futureEntryId, futureMonth)) {
                std::fprintf(stderr, "VISUAL CAPTURE FAILURE: não foi possível preparar Vencida, Mês e Futuro.\n");
                app.exit(87);
                return;
            }

            controller.navigate(QStringLiteral("daily"));
            settleFrame();

            bool foundDenseEntry = false;
            for (const QVariant &entry : controller.entries()) {
                const QVariantMap row = entry.toMap();
                if (row.value(QStringLiteral("id")).toString() != overdueEntryId)
                    continue;
                foundDenseEntry = row.value(QStringLiteral("priority")).toBool()
                    && row.value(QStringLiteral("inspiration")).toBool()
                    && row.value(QStringLiteral("overdue")).toBool()
                    && row.value(QStringLiteral("collection")).toString() == QStringLiteral("compacto")
                    && row.value(QStringLiteral("scheduled_date")).toString() == overdueDate;
                break;
            }
            if (!foundDenseEntry) {
                std::fprintf(stderr, "VISUAL CAPTURE FAILURE: registro denso não contém prioridade, inspiração, Vencida, coleção e destino.\n");
                app.exit(88);
                return;
            }

            QQuickItem *entryListItem = rootObject->findChild<QQuickItem *>(QStringLiteral("entryList"));
            if (!entryListItem || !rootObject->property("compactEntryLayout").toBool()) {
                std::fprintf(stderr, "VISUAL CAPTURE FAILURE: viewport de 360dp não ativou o layout compacto da lista.\n");
                app.exit(88);
                return;
            }

            auto itemFitsListWidth = [](QQuickItem *item, QQuickItem *container) {
                if (!item || !container)
                    return false;
                const QPointF position = item->mapToItem(container, QPointF(0, 0));
                return position.x() >= -0.5
                    && position.x() + item->width() <= container->width() + 0.5;
            };
            auto itemFitsBounds = [](QQuickItem *item, QQuickItem *container) {
                if (!item || !container)
                    return false;
                const QPointF position = item->mapToItem(container, QPointF(0, 0));
                return position.x() >= -0.5 && position.y() >= -0.5
                    && position.x() + item->width() <= container->width() + 0.5
                    && position.y() + item->height() <= container->height() + 0.5;
            };

            std::function<QQuickItem *(QQuickItem *, const QString &, const QString &)> findVisualItem;
            findVisualItem = [&findVisualItem](QQuickItem *parent,
                                               const QString &objectName,
                                               const QString &text) -> QQuickItem * {
                if (!parent)
                    return nullptr;
                if (parent->objectName() == objectName
                    && (text.isEmpty() || parent->property("text").toString() == text))
                    return parent;
                for (QQuickItem *child : parent->childItems()) {
                    if (QQuickItem *match = findVisualItem(child, objectName, text))
                        return match;
                }
                return nullptr;
            };

            QQuickItem *denseEditor = findVisualItem(
                entryListItem, QStringLiteral("rowEditor"), longEntryText);
            if (!denseEditor) {
                QObject *activeEditorObject = rootObject->property("activeEntryEditor").value<QObject *>();
                QQuickItem *activeEditor = qobject_cast<QQuickItem *>(activeEditorObject);
                if (activeEditor && activeEditor->property("text").toString() == longEntryText)
                    denseEditor = activeEditor;
            }

            QQuickItem *denseDelegate = denseEditor;
            while (denseDelegate && denseDelegate->objectName() != QStringLiteral("entryRow"))
                denseDelegate = denseDelegate->parentItem();
            if (!denseEditor || !denseDelegate || denseEditor->width() < 144.0
                || !itemFitsListWidth(denseEditor, entryListItem)) {
                std::fprintf(stderr,
                    "VISUAL CAPTURE FAILURE: editor compacto precisa ter 144dp e caber na lista; editor=%s largura=%.1fdp.\\n",
                    denseEditor ? "encontrado" : "ausente",
                    denseEditor ? denseEditor->width() : 0.0);
                app.exit(88);
                return;
            }

            QQuickItem *denseMetadata = findVisualItem(
                denseDelegate, QStringLiteral("compactMetadataRow"), QString());
            QQuickItem *denseMarker = findVisualItem(
                denseDelegate, QStringLiteral("markerAction"), QString());
            QQuickItem *denseSchedule = findVisualItem(
                denseDelegate, QStringLiteral("scheduleAction"), QString());
            QQuickItem *denseDiscard = findVisualItem(
                denseDelegate, QStringLiteral("discardAction"), QString());
            QQuickItem *denseDate = findVisualItem(
                denseDelegate, QStringLiteral("compactMonthDate"), QString());
            QQuickItem *denseSignals = findVisualItem(
                denseDelegate, QStringLiteral("compactStatusSignals"), QString());
            QQuickItem *denseCollection = findVisualItem(
                denseDelegate, QStringLiteral("compactCollection"), QString());
            QQuickItem *denseDestination = findVisualItem(
                denseDelegate, QStringLiteral("compactDestination"), QString());
            if (!denseMetadata || !denseMetadata->isVisible()
                || !denseMarker || !denseSchedule || !denseDiscard
                || denseMarker->width() < 48.0 || denseMarker->height() < 48.0
                || denseSchedule->width() < 48.0 || denseSchedule->height() < 48.0
                || denseDiscard->width() < 48.0 || denseDiscard->height() < 48.0
                || denseMetadata->mapToItem(denseDelegate, QPointF(0, 0)).y()
                    <= denseEditor->mapToItem(denseDelegate, QPointF(0, 0)).y()) {
                std::fprintf(stderr, "VISUAL CAPTURE FAILURE: segunda linha ou alvos de toque de 48dp não foram preservados.\\n");
                app.exit(88);
                return;
            }

            QQuickItem *metadataParts[] = {denseDate, denseSignals, denseCollection, denseDestination};
            double previousMetadataRight = -1.0;
            for (QQuickItem *part : metadataParts) {
                if (!part || !part->isVisible())
                    continue;
                const QPointF position = part->mapToItem(denseMetadata, QPointF(0, 0));
                if (part->width() < 1.0 || position.x() + 0.5 < previousMetadataRight) {
                    std::fprintf(stderr,
                        "VISUAL CAPTURE FAILURE: metadados compactos se sobrepõem ou perderam largura útil (%s, x=%.1f, w=%.1f).\\n",
                        part->objectName().toLocal8Bit().constData(),
                        position.x(), part->width());
                    app.exit(88);
                    return;
                }
                previousMetadataRight = position.x() + part->width();
            }

            const QStringList boundedEntryItems{
                QStringLiteral("markerAction"), QStringLiteral("rowEditor"),
                QStringLiteral("scheduleAction"), QStringLiteral("discardAction"),
                QStringLiteral("compactMetadataRow"), QStringLiteral("compactMonthDate"),
                QStringLiteral("compactStatusSignals"), QStringLiteral("compactCollection"),
                QStringLiteral("compactDestination")
            };
            bool entryGeometryValid = true;
            std::function<void(QQuickItem *)> validateEntryItems = [&](QQuickItem *parent) {
                if (!parent || !entryGeometryValid)
                    return;
                const QString objectName = parent->objectName();
                if (parent->isVisible() && boundedEntryItems.contains(objectName)) {
                    if (!itemFitsListWidth(parent, entryListItem)) {
                        std::fprintf(stderr,
                            "VISUAL CAPTURE FAILURE: item %s ultrapassa a largura útil da lista.\\n",
                            objectName.toLocal8Bit().constData());
                        entryGeometryValid = false;
                        return;
                    }
                    if ((objectName == QStringLiteral("rowEditor") && parent->width() < 144.0)
                        || ((objectName == QStringLiteral("markerAction")
                             || objectName == QStringLiteral("scheduleAction")
                             || objectName == QStringLiteral("discardAction"))
                            && (parent->width() < 48.0 || parent->height() < 48.0))) {
                        std::fprintf(stderr,
                            "VISUAL CAPTURE FAILURE: dimensão mínima não atendida em %s (%.1fx%.1fdp).\\n",
                            objectName.toLocal8Bit().constData(), parent->width(), parent->height());
                        entryGeometryValid = false;
                        return;
                    }
                }
                const auto children = parent->childItems();
                for (QQuickItem *child : children)
                    validateEntryItems(child);
            };
            validateEntryItems(entryListItem);
            if (!entryGeometryValid) {
                app.exit(88);
                return;
            }

            themeSettings.setMode(QStringLiteral("light"));
            settleFrame();
            ok = saveFrame(QStringLiteral("Hoje-Claro.png")) && ok;

            themeSettings.setMode(QStringLiteral("dark"));
            controller.navigate(QStringLiteral("daily"));
            settleFrame();
            ok = saveFrame(QStringLiteral("Hoje-Escuro.png")) && ok;

            controller.navigate(QStringLiteral("search"));
            controller.setSearchTerm(QStringLiteral("Texto longo"));
            settleFrame();
            ok = saveFrame(QStringLiteral("Busca-Escuro.png")) && ok;

            controller.navigate(QStringLiteral("future"));
            settleFrame();
            ok = saveFrame(QStringLiteral("Futuro-Escuro.png")) && ok;

            controller.navigate(QStringLiteral("monthly"));
            settleFrame();
            ok = saveFrame(QStringLiteral("Mes-Escuro.png")) && ok;

            QObject *settingsDialog = rootObject->findChild<QObject *>(QStringLiteral("settingsDialog"));
            QObject *scheduleDialog = rootObject->findChild<QObject *>(QStringLiteral("scheduleDialog"));
            QObject *scheduleField = rootObject->findChild<QObject *>(QStringLiteral("scheduleField"));
            if (!settingsDialog || !scheduleDialog || !scheduleField) {
                std::fprintf(stderr, "VISUAL CAPTURE FAILURE: diálogos ou campo de agendamento não foram criados.\n");
                ok = false;
            } else {
                ok = QMetaObject::invokeMethod(settingsDialog, "open") && ok;
                settleFrame();
                ok = saveFrame(QStringLiteral("Configuracoes-Escuro.png")) && ok;
                QMetaObject::invokeMethod(settingsDialog, "close");
                settleFrame();

                scheduleDialog->setProperty("entryId", overdueEntryId);
                scheduleDialog->setProperty("hasExistingSchedule", true);
                scheduleField->setProperty("text", overdueDate);
                ok = QMetaObject::invokeMethod(scheduleDialog, "open") && ok;
                settleFrame();

                const double dialogX = scheduleDialog->property("x").toDouble();
                const double dialogY = scheduleDialog->property("y").toDouble();
                const double dialogWidth = scheduleDialog->property("width").toDouble();
                const double dialogHeight = scheduleDialog->property("height").toDouble();
                if (!scheduleDialog->property("visible").toBool()
                    || dialogX < -0.5 || dialogY < -0.5
                    || dialogX + dialogWidth > renderedWindow->width() + 0.5
                    || dialogY + dialogHeight > renderedWindow->height() + 0.5) {
                    std::fprintf(stderr,
                        "VISUAL CAPTURE FAILURE: diálogo fora da janela: x=%.1f y=%.1f w=%.1f h=%.1f, janela=%dx%d.\n",
                        dialogX, dialogY, dialogWidth, dialogHeight,
                        renderedWindow->width(), renderedWindow->height());
                    app.exit(89);
                    return;
                }

                QQuickItem *windowContent = renderedWindow->contentItem();
                const QStringList scheduleChildren{
                    QStringLiteral("scheduleField"),
                    QStringLiteral("scheduleCompactRemove"),
                    QStringLiteral("scheduleCompactCancel"),
                    QStringLiteral("scheduleCompactConfirm")
                };
                for (const QString &objectName : scheduleChildren) {
                    QQuickItem *item = rootObject->findChild<QQuickItem *>(objectName);
                    if (!item || !item->isVisible() || !itemFitsBounds(item, windowContent)) {
                        std::fprintf(stderr,
                            "VISUAL CAPTURE FAILURE: filho %s está ausente ou fora da janela.\n",
                            objectName.toLocal8Bit().constData());
                        app.exit(89);
                        return;
                    }
                    const QPointF position = item->mapToItem(windowContent, QPointF(0, 0));
                    if (position.x() < dialogX - 0.5 || position.y() < dialogY - 0.5
                        || position.x() + item->width() > dialogX + dialogWidth + 0.5
                        || position.y() + item->height() > dialogY + dialogHeight + 0.5) {
                        std::fprintf(stderr,
                            "VISUAL CAPTURE FAILURE: filho %s ultrapassa o cartão de agendamento.\n",
                            objectName.toLocal8Bit().constData());
                        app.exit(89);
                        return;
                    }
                }

                for (const QString &objectName : {
                         QStringLiteral("scheduleCompactRemove-label"),
                         QStringLiteral("scheduleCompactCancel-label"),
                         QStringLiteral("scheduleCompactConfirm-label")}) {
                    QQuickItem *label = rootObject->findChild<QQuickItem *>(objectName);
                    if (!label || label->property("implicitWidth").toDouble() > label->width() + 0.5) {
                        std::fprintf(stderr,
                            "VISUAL CAPTURE FAILURE: label %s está truncada.\n",
                            objectName.toLocal8Bit().constData());
                        app.exit(89);
                        return;
                    }
                }

                ok = saveFrame(QStringLiteral("Agendar-Existente-Escuro.png")) && ok;
                QMetaObject::invokeMethod(scheduleDialog, "reject");
                settleFrame();

                themeSettings.setMode(QStringLiteral("light"));
                scheduleDialog->setProperty("entryId", overdueEntryId);
                scheduleDialog->setProperty("hasExistingSchedule", true);
                scheduleField->setProperty("text", overdueDate);
                ok = QMetaObject::invokeMethod(scheduleDialog, "open") && ok;
                settleFrame();
                ok = saveFrame(QStringLiteral("Agendar-Existente-Claro.png")) && ok;
                QMetaObject::invokeMethod(scheduleDialog, "reject");
                settleFrame();
            }

            if (smokeFailureSeen.load()) {
                std::fprintf(stderr, "VISUAL CAPTURE FAILURE: Qt emitiu warning, critical ou fatal.\n");
                app.exit(90);
                return;
            }
            if (!ok) {
                std::fprintf(stderr, "VISUAL CAPTURE FAILURE: uma ou mais imagens não foram geradas.\n");
                app.exit(86);
                return;
            }
            app.exit(ok ? 0 : 86);
        });
    }

    QTimer smokePoller;
    QElapsedTimer smokeElapsed;
    if (smokeMode) {
        smokePoller.setInterval(20);
        smokeElapsed.start();
        int state = 0;
        QPointer<QObject> rootObject;
        QPointer<QObject> captureField;
        QPointer<QObject> captureRow;
        QPointer<QObject> searchField;
        QPointer<QObject> emptyStateLabel;
        QPointer<QObject> scheduleField;
        QPointer<QObject> indexList;
        QPointer<QObject> entryList;
        QPointer<QObject> scheduleDialog;
        QPointer<QObject> todayButton;
        QPointer<QObject> indexButton;
        QString smokeEntryId;
        QString storedSchedule;
        qint64 searchQueryStartedAt = 0;

        auto sendKey = [](QObject *target, int key, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
            QPointer<QObject> guardedTarget(target);
            if (!guardedTarget)
                return false;
            QKeyEvent press(QEvent::KeyPress, key, modifiers);
            if (!QCoreApplication::sendEvent(guardedTarget.data(), &press))
                return false;
            if (!guardedTarget)
                return false;
            QKeyEvent release(QEvent::KeyRelease, key, modifiers);
            QCoreApplication::sendEvent(guardedTarget.data(), &release);
            return true;
        };

        auto sendFocusedUndo = [&sendKey](QPointer<QObject> target) {
            return target && target->property("activeFocus").toBool()
                && sendKey(target.data(), Qt::Key_Z, Qt::ControlModifier);
        };

        auto findSmokeEntry = [&controller, &smokeEntryId]() -> QVariantMap {
            for (const QVariant &entry : controller.entries()) {
                const QVariantMap record = entry.toMap();
                if (record.value(QStringLiteral("id")).toString() == smokeEntryId)
                    return record;
            }
            return {};
        };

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
            if (smokeElapsed.elapsed() > 10000) {
                const int indexCount = indexList ? indexList->property("count").toInt() : -1;
                const bool indexVisible = indexList && indexList->property("visible").toBool();
                const QVariantList modelRows = rootObject
                    ? rootObject->property("indexRows").toList() : QVariantList{};
                const QPointer<QObject> rowEditor = rootObject
                    ? rootObject->property("activeEntryEditor").value<QObject *>() : nullptr;
                const QString editorState = rowEditor
                    ? QStringLiteral("rowEditor visible=%1 focus=%2 activeFocus=%3")
                          .arg(rowEditor->property("visible").toBool())
                          .arg(rowEditor->property("focus").toBool())
                          .arg(rowEditor->property("activeFocus").toBool())
                    : QStringLiteral("rowEditor=null");
                const QString entryListState = entryList
                    ? QStringLiteral("entryList count=%1 visible=%2 height=%3")
                          .arg(entryList->property("count").toInt())
                          .arg(entryList->property("visible").toBool())
                          .arg(entryList->property("height").toDouble())
                    : QStringLiteral("entryList=null");
                failSmoke(QStringLiteral(
                    "timeout no smoke, etapa %1: view=%2, indexVisible=%3, modelRows=%4, "
                    "indexCount=%5, %6, %7.")
                    .arg(state)
                    .arg(controller.view())
                    .arg(indexVisible)
                    .arg(modelRows.size())
                    .arg(indexCount)
                    .arg(editorState)
                    .arg(entryListState));
                return;
            }

            if (!rootObject && !engine.rootObjects().isEmpty()) {
                rootObject = engine.rootObjects().first();
                captureField = rootObject->findChild<QObject *>(QStringLiteral("captureField"));
                captureRow = rootObject->findChild<QObject *>(QStringLiteral("captureRow"));
                searchField = rootObject->findChild<QObject *>(QStringLiteral("searchField"));
                emptyStateLabel = rootObject->findChild<QObject *>(QStringLiteral("emptyStateLabel"));
                scheduleField = rootObject->findChild<QObject *>(QStringLiteral("scheduleField"));
                indexList = rootObject->findChild<QObject *>(QStringLiteral("indexList"));
                entryList = rootObject->findChild<QObject *>(QStringLiteral("entryList"));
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
                if (!todayButton || !indexButton || !indexList || !scheduleDialog
                    || !searchField || !scheduleField) {
                    failSmoke(QStringLiteral("elementos de navegação, captura, busca ou diálogo não foram criados."));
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
                smokeEntryId = controller.entries().first().toMap()
                    .value(QStringLiteral("id")).toString();
                for (int i = 0; i < 11; ++i) {
                    const QString line =
                        QStringLiteral("~ CI index alignment %1 #ci-many").arg(i + 1);
                    if (!controller.capture(line)) {
                        failSmoke(QStringLiteral("não foi possível preparar contagens de dois dígitos no Índice: ")
                                  + controller.error());
                        return;
                    }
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
                if (controller.view() != QStringLiteral("index")
                    || !indexList->property("visible").toBool()
                    || indexList->property("count").toInt() < 5)
                    return;

                const QVariantList rows = rootObject->property("indexRows").toList();
                bool foundOneDigitCount = false;
                bool foundTwoDigitCount = false;
                bool foundMonthCount = false;
                for (const QVariant &value : rows) {
                    const QVariantMap row = value.toMap();
                    const QString type = row.value(QStringLiteral("type")).toString();
                    const QString name = row.value(QStringLiteral("name")).toString();
                    const int count = row.value(QStringLiteral("count")).toInt();
                    foundOneDigitCount = foundOneDigitCount
                        || (type == QStringLiteral("collection")
                            && name == QStringLiteral("ci-index") && count == 1);
                    foundTwoDigitCount = foundTwoDigitCount
                        || (type == QStringLiteral("collection")
                            && name == QStringLiteral("ci-many") && count == 11);
                    foundMonthCount = foundMonthCount
                        || (type == QStringLiteral("month") && count == 12);
                }
                if (!foundOneDigitCount || !foundTwoDigitCount || !foundMonthCount) {
                    failSmoke(QStringLiteral("o modelo do Índice não fornece as quantidades esperadas nas linhas."));
                    return;
                }

                collectionFavorites.toggleFavorite(QStringLiteral("ci-many"));
                if (controller.view() != QStringLiteral("index")
                    || !collectionFavorites.isFavorite(QStringLiteral("ci-many"))) {
                    failSmoke(QStringLiteral("favoritar a coleção navegou ou não marcou o favorito."));
                    return;
                }

                controller.navigate(QStringLiteral("monthly"));
                state = 3;
                return;
            }

            case 3: {
                if (controller.view() != QStringLiteral("monthly")
                    || controller.monthCalendar().size() != 42)
                    return;
                controller.navigate(QStringLiteral("future"));
                if (controller.view() != QStringLiteral("future")) {
                    failSmoke(QStringLiteral("não foi possível navegar para Futuro."));
                    return;
                }
                controller.openCollection(QStringLiteral("ci-index"));
                if (controller.view() != QStringLiteral("collection")) {
                    failSmoke(QStringLiteral("não foi possível navegar para a coleção."));
                    return;
                }
                controller.navigate(QStringLiteral("daily"));
                if (controller.view() != QStringLiteral("daily")) {
                    failSmoke(QStringLiteral("não foi possível retornar a Hoje."));
                    return;
                }
                auto *renderedWindow = qobject_cast<QQuickWindow *>(rootObject);
                if (!renderedWindow) {
                    failSmoke(QStringLiteral("a janela QML não é um QQuickWindow."));
                    return;
                }

                themeSettings.setMode(QStringLiteral("dark"));
                QCoreApplication::processEvents();
                const QImage darkFrame = renderedWindow->grabWindow();
                if (darkFrame.isNull()
                    || darkFrame.pixelColor(5, 5) != QColor(QStringLiteral("#1E1B17"))) {
                    failSmoke(QStringLiteral("o tema escuro não renderizou o fundo esperado."));
                    return;
                }

                themeSettings.setMode(QStringLiteral("light"));
                QCoreApplication::processEvents();
                const QImage lightFrame = renderedWindow->grabWindow();
                if (lightFrame.isNull()
                    || lightFrame.pixelColor(5, 5) != QColor(QStringLiteral("#FAF6EE"))) {
                    failSmoke(QStringLiteral("o tema claro não renderizou o fundo esperado."));
                    return;
                }

                rootObject->setProperty("width", 760);
                if (rootObject->property("width").toInt() < 760
                    || renderedWindow->width() < 760) {
                    failSmoke(QStringLiteral("a janela não respeitou a largura mínima."));
                    return;
                }
                if (!QMetaObject::invokeMethod(scheduleDialog, "open", Qt::DirectConnection)) {
                    failSmoke(QStringLiteral("não foi possível abrir o diálogo de agendamento."));
                    return;
                }
                scheduleDialog->setProperty("entryId", smokeEntryId);
                scheduleDialog->setProperty("hasExistingSchedule", false);
                scheduleField->setProperty("text", QStringLiteral("2027-99"));
                state = 4;
                return;
            }

            case 4:
                if (!scheduleDialog->property("visible").toBool()
                    || !scheduleField->property("activeFocus").toBool())
                    return;
                if (!sendKey(scheduleField, Qt::Key_Return)) {
                    failSmoke(QStringLiteral("não foi possível enviar Enter ao agendamento."));
                    return;
                }
                state = 5;
                return;

            case 5:
                if (!scheduleDialog->property("visible").toBool())
                    return;
                if (scheduleDialog->property("validationMessage").toString().isEmpty()) {
                    failSmoke(QStringLiteral("destino inválido não mostrou erro dentro do diálogo."));
                    return;
                }
                scheduleField->setProperty("text",
                    QDate::currentDate().addMonths(1).addDays(1).toString(Qt::ISODate));
                if (!sendKey(scheduleField, Qt::Key_Return)) {
                    failSmoke(QStringLiteral("não foi possível confirmar o agendamento com Enter."));
                    return;
                }
                state = 6;
                return;

            case 6:
                if (scheduleDialog->property("visible").toBool())
                    return;
                controller.openEntry(smokeEntryId);
                if (controller.view() != QStringLiteral("monthly") || controller.entries().size() != 1) {
                    failSmoke(QStringLiteral("o agendamento confirmado não apareceu na visão Mês."));
                    return;
                }
                storedSchedule = controller.entries().first().toMap()
                    .value(QStringLiteral("scheduled_date")).toString();
                scheduleDialog->setProperty("entryId", smokeEntryId);
                scheduleDialog->setProperty("hasExistingSchedule", true);
                scheduleField->setProperty("text",
                    QDate::currentDate().addMonths(1).addDays(2).toString(Qt::ISODate));
                if (!QMetaObject::invokeMethod(scheduleDialog, "open", Qt::DirectConnection)) {
                    failSmoke(QStringLiteral("não foi possível reabrir o diálogo de agendamento."));
                    return;
                }
                state = 7;
                return;

            case 7:
                if (!scheduleDialog->property("visible").toBool()
                    || !scheduleField->property("activeFocus").toBool())
                    return;
                if (!sendKey(scheduleField, Qt::Key_Escape)) {
                    failSmoke(QStringLiteral("não foi possível enviar Esc ao diálogo."));
                    return;
                }
                state = 8;
                return;

            case 8:
                if (scheduleDialog->property("visible").toBool())
                    return;
                controller.openEntry(smokeEntryId);
                if (controller.entries().size() != 1
                    || controller.entries().first().toMap()
                        .value(QStringLiteral("scheduled_date")).toString() != storedSchedule) {
                    failSmoke(QStringLiteral("Esc alterou o agendamento apesar de cancelar."));
                    return;
                }
                controller.openCollection(QStringLiteral("ci-index"));
                if (controller.view() != QStringLiteral("collection") || controller.entries().size() != 1
                    || controller.entries().first().toMap().value(QStringLiteral("is_ghost")).toBool()) {
                    failSmoke(QStringLiteral("não foi possível abrir a entrada real pela coleção no smoke."));
                    return;
                }
                if (!controller.edit(smokeEntryId, QStringLiteral("CI smoke editada"))) {
                    failSmoke(QStringLiteral("não foi possível preparar o teste de Ctrl+Z na linha."));
                    return;
                }
                state = 15;
                return;

            case 15: {
                const QPointer<QObject> activeEditor =
                    rootObject->property("activeEntryEditor").value<QObject *>();
                if (!activeEditor)
                    return;
                QPointer<QQuickItem> editorItem(
                    qobject_cast<QQuickItem *>(activeEditor.data()));
                if (!editorItem) {
                    failSmoke(QStringLiteral("o editor da linha não é um QQuickItem."));
                    return;
                }
                editorItem->forceActiveFocus();
                if (!editorItem || !editorItem->hasActiveFocus())
                    return;
                state = 12;
                return;
            }

            case 9:
                if (controller.view() != QStringLiteral("search")
                    || !searchField->property("activeFocus").toBool())
                    return;
                if (!captureRow || captureRow->property("visible").toBool()) {
                    failSmoke(QStringLiteral("a Busca ainda exibe a linha de captura."));
                    return;
                }
                if (!emptyStateLabel
                    || emptyStateLabel->property("text").toString()
                        != QStringLiteral("Digite algo para buscar.")) {
                    failSmoke(QStringLiteral("o estado vazio da Busca não mostra a dica de pesquisa."));
                    return;
                }
                if (!sendKey(rootObject, Qt::Key_L, Qt::ControlModifier)) {
                    failSmoke(QStringLiteral("Ctrl+L não foi enviado a partir da Busca."));
                    return;
                }
                state = 16;
                return;

            case 16:
                if (controller.view() != QStringLiteral("daily")
                    || !captureRow->property("visible").toBool()
                    || !captureField->property("activeFocus").toBool())
                    return;
                if (!sendKey(rootObject, Qt::Key_F, Qt::ControlModifier)) {
                    failSmoke(QStringLiteral("Ctrl+F não reabriu a Busca a partir de Hoje."));
                    return;
                }
                state = 17;
                return;

            case 17:
                if (controller.view() != QStringLiteral("search")
                    || captureRow->property("visible").toBool()
                    || !searchField->property("activeFocus").toBool())
                    return;
                controller.setSearchTerm(QStringLiteral("sem resultado exclusivo do smoke"));
                searchQueryStartedAt = smokeElapsed.elapsed();
                state = 18;
                return;

            case 18:
                if (smokeElapsed.elapsed() - searchQueryStartedAt < 250)
                    return;
                if (!controller.entries().isEmpty()
                    || !emptyStateLabel->property("visible").toBool()
                    || emptyStateLabel->property("text").toString()
                        != QStringLiteral("Nada encontrado.")) {
                    failSmoke(QStringLiteral("a Busca sem resultados não mostrou a mensagem correta."));
                    return;
                }
                if (!sendFocusedUndo(searchField)) {
                    failSmoke(QStringLiteral("Ctrl+Z não foi enviado ao campo Busca focado."));
                    return;
                }
                state = 10;
                return;

            case 10: {
                controller.openEntry(smokeEntryId);
                const QVariantMap monthlyEntry = findSmokeEntry();
                if (controller.view() != QStringLiteral("monthly") || monthlyEntry.isEmpty())
                    return;
                if (!monthlyEntry.value(QStringLiteral("scheduled_date")).toString().isEmpty()) {
                    failSmoke(QStringLiteral("Ctrl+Z com foco na Busca não desfez o agendamento."));
                    return;
                }
                if (monthlyEntry.value(QStringLiteral("text")).toString() != QStringLiteral("CI smoke")) {
                    failSmoke(QStringLiteral("Ctrl+Z na Busca alterou o texto do registro."));
                    return;
                }
                controller.navigate(QStringLiteral("daily"));
                const QVariantMap dailyEntry = findSmokeEntry();
                if (dailyEntry.isEmpty() || !controller.complete(smokeEntryId)) {
                    failSmoke(QStringLiteral("não foi possível preparar a conclusão para Ctrl+Z na captura."));
                    return;
                }
                if (findSmokeEntry().value(QStringLiteral("status")).toInt() != 1) {
                    failSmoke(QStringLiteral("a conclusão não foi aplicada antes do Ctrl+Z na captura."));
                    return;
                }
                if (!sendKey(rootObject, Qt::Key_L, Qt::ControlModifier)) {
                    failSmoke(QStringLiteral("não foi possível enviar Ctrl+L."));
                    return;
                }
                state = 11;
                return;
            }

            case 11:
                if (!captureField->property("activeFocus").toBool())
                    return;
                if (!sendFocusedUndo(captureField)) {
                    failSmoke(QStringLiteral("Ctrl+Z não foi enviado ao campo de captura focado."));
                    return;
                }
                state = 14;
                return;

            case 12: {
                const QPointer<QObject> activeEditor =
                    rootObject->property("activeEntryEditor").value<QObject *>();
                if (!activeEditor || !activeEditor->property("activeFocus").toBool())
                    return;
                if (!sendFocusedUndo(activeEditor)) {
                    failSmoke(QStringLiteral("Ctrl+Z não foi enviado ao editor de linha focado."));
                    return;
                }
                state = 13;
                return;
            }

            case 13:
                if (controller.entries().size() != 1)
                    return;
                if (controller.entries().first().toMap()
                        .value(QStringLiteral("text")).toString() != QStringLiteral("CI smoke"))
                    return;
                if (controller.entries().first().toMap()
                        .value(QStringLiteral("scheduled_date")).toString() != storedSchedule) {
                    failSmoke(QStringLiteral("Ctrl+Z no editor de linha alterou o agendamento."));
                    return;
                }
                controller.navigate(QStringLiteral("daily"));
                if (!sendKey(rootObject, Qt::Key_F, Qt::ControlModifier)) {
                    failSmoke(QStringLiteral("não foi possível enviar Ctrl+F."));
                    return;
                }
                state = 9;
                return;

            case 14: {
                controller.navigate(QStringLiteral("daily"));
                const QVariantMap dailyEntry = findSmokeEntry();
                if (dailyEntry.isEmpty()
                    || dailyEntry.value(QStringLiteral("status")).toInt() != 0) {
                    failSmoke(QStringLiteral("Ctrl+Z com foco na captura não reabriu o registro concluído."));
                    return;
                }
                if (smokeFailureSeen.load()) {
                    failSmoke(QStringLiteral("Qt emitiu warning/critical durante a navegação."));
                    return;
                }
                std::fprintf(stderr,
                    "SMOKE PASSOU: Ctrl+Z desfez edição com foco na linha, agendamento na Busca "
                    "e conclusão na captura; temas, visões, Enter/Esc e atalhos.\n");
                smokePoller.stop();
                app.exit(0);
                return;
            }
            }
        });
        smokePoller.start();
    }

    return app.exec();
}

#include "main.moc"
