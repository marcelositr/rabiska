// SPDX-License-Identifier: GPL-3.0-or-later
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
#include <QQuickWindow>
#include <QQuickItem>
#include <QList>
#include <QImage>
#include <QColor>
#include <QKeyEvent>
#include <QEvent>
#include <QDate>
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
    QGuiApplication::setDesktopFileName(QStringLiteral("io.github.marcelositr.Rabiska"));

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
        QObject *captureRow = nullptr;
        QObject *searchField = nullptr;
        QObject *emptyStateLabel = nullptr;
        QObject *scheduleField = nullptr;
        QObject *rowEditor = nullptr;
        QObject *indexList = nullptr;
        QObject *entryList = nullptr;
        QObject *scheduleDialog = nullptr;
        QObject *todayButton = nullptr;
        QObject *indexButton = nullptr;
        QString smokeEntryId;
        QString storedSchedule;
        qint64 searchQueryStartedAt = 0;

        auto sendKey = [](QObject *target, int key, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
            if (!target)
                return false;
            QKeyEvent press(QEvent::KeyPress, key, modifiers);
            if (!QCoreApplication::sendEvent(target, &press))
                return false;
            QKeyEvent release(QEvent::KeyRelease, key, modifiers);
            QCoreApplication::sendEvent(target, &release);
            return true;
        };

        auto sendFocusedUndo = [&sendKey](QObject *target) {
            return target && target->property("activeFocus").toBool()
                && sendKey(target, Qt::Key_Z, Qt::ControlModifier);
        };

        auto failSmoke = [&app, &smokePoller](const QString &reason) {
            std::fprintf(stderr, "SMOKE FAILURE: %s\n", reason.toLocal8Bit().constData());
            smokePoller.stop();
            app.exit(2);
        };

        auto indexDelegateAt = [&indexList](int index) -> QQuickItem * {
            if (!indexList)
                return nullptr;
            QQuickItem *delegate = nullptr;
            if (!QMetaObject::invokeMethod(indexList, "itemAtIndex", Qt::DirectConnection,
                                           Q_RETURN_ARG(QQuickItem *, delegate),
                                           Q_ARG(int, index))) {
                return nullptr;
            }
            return delegate;
        };

        auto directVisualChild = [](QQuickItem *parent, const QString &objectName) -> QQuickItem * {
            if (!parent)
                return nullptr;
            for (QQuickItem *child : parent->childItems()) {
                if (child && child->objectName() == objectName)
                    return child;
            }
            return nullptr;
        };

        auto inspectIndexColumns = [&indexList, &indexDelegateAt, &directVisualChild]() -> QString {
            if (!indexList)
                return QStringLiteral("WAIT: lista do Índice ainda não está disponível.");
            const int itemCount = indexList->property("count").toInt();
            if (itemCount < 5)
                return QStringLiteral("WAIT: linhas do Índice ainda não estão prontas.");

            bool firstRow = true;
            bool foundOneDigit = false;
            bool foundTwoDigits = false;
            qreal expectedCountX = 0;
            qreal expectedSlotX = 0;
            int dataRows = 0;
            for (int i = 0; i < itemCount; ++i) {
                QQuickItem *delegate = indexDelegateAt(i);
                if (!delegate)
                    return QStringLiteral("WAIT: delegate %1 ainda não foi criado.").arg(i);
                const QVariantMap modelData = delegate->property("modelData").toMap();
                if (modelData.value(QStringLiteral("type")).toString() == QStringLiteral("section"))
                    continue;
                ++dataRows;

                QQuickItem *rowLayout =
                    directVisualChild(delegate, QStringLiteral("indexEntryRowLayout"));
                QQuickItem *countItem =
                    directVisualChild(rowLayout, QStringLiteral("indexCountLabel"));
                QQuickItem *slotItem =
                    directVisualChild(rowLayout, QStringLiteral("indexFavoriteSlot"));
                if (!rowLayout || !countItem || !slotItem)
                    return QStringLiteral("WAIT: elementos da linha %1 ainda não foram criados.").arg(i);
                if (rowLayout->width() <= 0 || countItem->width() <= 0 || slotItem->width() <= 0)
                    return QStringLiteral("WAIT: layout da linha %1 ainda não recebeu dimensões.").arg(i);

                QQuickItem *favoriteButton =
                    directVisualChild(slotItem, QStringLiteral("indexFavoriteButton"));
                if (!favoriteButton)
                    return QStringLiteral("WAIT: botão/coluna de favorito ainda não está pronto.");
                const bool isCollection =
                    modelData.value(QStringLiteral("type")).toString() == QStringLiteral("collection");
                if (favoriteButton->property("visible").toBool() != isCollection)
                    return QStringLiteral("o espaço de favorito não corresponde ao tipo da linha.");

                bool countOk = false;
                const int count = countItem->property("text").toString().toInt(&countOk);
                if (!countOk)
                    return QStringLiteral("WAIT: contagem ainda não está disponível.");
                if (qAbs(countItem->width() - 48.0) > 0.5
                    || qAbs(slotItem->width() - 28.0) > 0.5) {
                    return QStringLiteral("as colunas de quantidade/favorito não têm largura fixa.");
                }
                if (countItem->property("horizontalAlignment").toInt() != Qt::AlignRight)
                    return QStringLiteral("a quantidade do Índice não está alinhada à direita.");
                if (qAbs(slotItem->x() + slotItem->width() - rowLayout->width()) > 0.5)
                    return QStringLiteral("a coluna de favorito não está no extremo direito.");
                if (firstRow) {
                    expectedCountX = countItem->x();
                    expectedSlotX = slotItem->x();
                    firstRow = false;
                } else if (qAbs(countItem->x() - expectedCountX) > 0.5
                           || qAbs(slotItem->x() - expectedSlotX) > 0.5) {
                    return QStringLiteral("quantidades/estrelas mudam de coluna entre linhas do Índice.");
                }

                foundOneDigit = foundOneDigit || count == 1;
                foundTwoDigits = foundTwoDigits || (count >= 10 && count <= 99);
            }
            if (dataRows < 3 || !foundOneDigit || !foundTwoDigits)
                return QStringLiteral("WAIT: falta linha ou contagem de um/dois dígitos para comparar.");
            return QStringLiteral("OK");
        };

        auto findIndexEntry = [&indexList, &indexDelegateAt](const QString &name) -> QQuickItem * {
            if (!indexList)
                return nullptr;
            const int itemCount = indexList->property("count").toInt();
            for (int i = 0; i < itemCount; ++i) {
                QQuickItem *row = indexDelegateAt(i);
                if (!row)
                    continue;
                const QVariantMap data = row->property("modelData").toMap();
                if (data.value(QStringLiteral("type")).toString() == QStringLiteral("collection")
                    && data.value(QStringLiteral("name")).toString() == name) {
                    return row;
                }
            }
            return nullptr;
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
                const int renderedSections = rootObject
                    ? rootObject->property("renderedIndexSectionCount").toInt() : -1;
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
                const QString indexLayoutState = inspectIndexColumns();
                failSmoke(QStringLiteral(
                    "timeout no smoke, etapa %1: view=%2, indexVisible=%3, modelRows=%4, "
                    "indexCount=%5, renderedSections=%6, %7, %8, layout=%9.")
                    .arg(state)
                    .arg(controller.view())
                    .arg(indexVisible)
                    .arg(modelRows.size())
                    .arg(indexCount)
                    .arg(renderedSections)
                    .arg(editorState)
                    .arg(entryListState)
                    .arg(indexLayoutState));
                return;
            }

            if (!rootObject && !engine.rootObjects().isEmpty()) {
                rootObject = engine.rootObjects().first();
                captureField = rootObject->findChild<QObject *>(QStringLiteral("captureField"));
                captureRow = rootObject->findChild<QObject *>(QStringLiteral("captureRow"));
                searchField = rootObject->findChild<QObject *>(QStringLiteral("searchField"));
                emptyStateLabel = rootObject->findChild<QObject *>(QStringLiteral("emptyStateLabel"));
                scheduleField = rootObject->findChild<QObject *>(QStringLiteral("scheduleField"));
                rowEditor = rootObject->findChild<QObject *>(QStringLiteral("rowEditor"));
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
                const int renderedSections =
                    rootObject->property("renderedIndexSectionCount").toInt();
                if (controller.view() != QStringLiteral("index")
                    || !indexList->property("visible").toBool()
                    || indexList->property("count").toInt() < 5
                    || renderedSections < 2)
                    return;

                const QString layoutResult = inspectIndexColumns();
                if (layoutResult.startsWith(QStringLiteral("WAIT:")))
                    return;
                if (layoutResult != QStringLiteral("OK")) {
                    failSmoke(layoutResult);
                    return;
                }

                auto *renderedWindow = qobject_cast<QQuickWindow *>(rootObject);
                if (!renderedWindow) {
                    failSmoke(QStringLiteral("a janela do Índice não é um QQuickWindow."));
                    return;
                }
                themeSettings.setMode(QStringLiteral("light"));
                QCoreApplication::processEvents();
                const QImage lightIndexFrame = renderedWindow->grabWindow();
                if (lightIndexFrame.isNull()
                    || lightIndexFrame.pixelColor(5, 5) != QColor(QStringLiteral("#FAF6EE"))) {
                    failSmoke(QStringLiteral("o Índice não renderizou corretamente no tema claro."));
                    return;
                }
                if (inspectIndexColumns() != QStringLiteral("OK"))
                    return;

                themeSettings.setMode(QStringLiteral("dark"));
                QCoreApplication::processEvents();
                const QImage darkIndexFrame = renderedWindow->grabWindow();
                if (darkIndexFrame.isNull()
                    || darkIndexFrame.pixelColor(5, 5) != QColor(QStringLiteral("#1E1B17"))) {
                    failSmoke(QStringLiteral("o Índice não renderizou corretamente no tema escuro."));
                    return;
                }
                const QString darkLayoutResult = inspectIndexColumns();
                if (darkLayoutResult.startsWith(QStringLiteral("WAIT:")))
                    return;
                if (darkLayoutResult != QStringLiteral("OK")) {
                    failSmoke(darkLayoutResult);
                    return;
                }

                themeSettings.setMode(QStringLiteral("light"));
                QCoreApplication::processEvents();

                QQuickItem *manyRow = findIndexEntry(QStringLiteral("ci-many"));
                QQuickItem *rowLayout =
                    directVisualChild(manyRow, QStringLiteral("indexEntryRowLayout"));
                QQuickItem *nameButton =
                    directVisualChild(rowLayout, QStringLiteral("indexNameButton"));
                if (!manyRow || !rowLayout || !nameButton
                    || !QMetaObject::invokeMethod(nameButton, "clicked", Qt::DirectConnection)) {
                    failSmoke(QStringLiteral("não foi possível acionar o nome da coleção no Índice."));
                    return;
                }
                if (controller.view() != QStringLiteral("collection")
                    || controller.entries().size() != 11) {
                    failSmoke(QStringLiteral("clicar no nome não abriu a coleção correspondente."));
                    return;
                }
                controller.navigate(QStringLiteral("index"));
                state = 20;
                return;
            }

            case 20: {
                if (controller.view() != QStringLiteral("index")
                    || !indexList->property("visible").toBool())
                    return;
                QQuickItem *manyRow = findIndexEntry(QStringLiteral("ci-many"));
                QQuickItem *rowLayout =
                    directVisualChild(manyRow, QStringLiteral("indexEntryRowLayout"));
                QQuickItem *slotItem =
                    directVisualChild(rowLayout, QStringLiteral("indexFavoriteSlot"));
                QQuickItem *favoriteButton =
                    directVisualChild(slotItem, QStringLiteral("indexFavoriteButton"));
                if (!manyRow || !rowLayout || !slotItem || !favoriteButton
                    || !favoriteButton->property("visible").toBool())
                    return;
                if (!QMetaObject::invokeMethod(favoriteButton, "clicked", Qt::DirectConnection)) {
                    failSmoke(QStringLiteral("não foi possível acionar a estrela da coleção no Índice."));
                    return;
                }
                if (controller.view() != QStringLiteral("index")
                    || !collectionFavorites.isFavorite(QStringLiteral("ci-many"))) {
                    failSmoke(QStringLiteral("clicar na estrela navegou ou não alternou o favorito."));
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
                rowEditor = rootObject->property("activeEntryEditor").value<QObject *>();
                if (!rowEditor)
                    return;
                auto *editorItem = qobject_cast<QQuickItem *>(rowEditor);
                if (!editorItem) {
                    failSmoke(QStringLiteral("o editor da linha não é um QQuickItem."));
                    return;
                }
                editorItem->forceActiveFocus();
                if (!editorItem->hasActiveFocus())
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

            case 10:
                controller.openEntry(smokeEntryId);
                if (controller.view() != QStringLiteral("monthly") || controller.entries().size() != 1)
                    return;
                if (!controller.entries().first().toMap()
                        .value(QStringLiteral("scheduled_date")).toString().isEmpty()) {
                    failSmoke(QStringLiteral("Ctrl+Z com foco na Busca não desfez o agendamento."));
                    return;
                }
                if (controller.entries().first().toMap()
                        .value(QStringLiteral("text")).toString() != QStringLiteral("CI smoke")) {
                    failSmoke(QStringLiteral("Ctrl+Z na Busca alterou o texto do registro."));
                    return;
                }
                controller.navigate(QStringLiteral("daily"));
                if (controller.entries().size() != 1
                    || !controller.complete(smokeEntryId)) {
                    failSmoke(QStringLiteral("não foi possível preparar a conclusão para Ctrl+Z na captura."));
                    return;
                }
                if (controller.entries().first().toMap().value(QStringLiteral("status")).toInt() != 1) {
                    failSmoke(QStringLiteral("a conclusão não foi aplicada antes do Ctrl+Z na captura."));
                    return;
                }
                if (!sendKey(rootObject, Qt::Key_L, Qt::ControlModifier)) {
                    failSmoke(QStringLiteral("não foi possível enviar Ctrl+L."));
                    return;
                }
                state = 11;
                return;

            case 11:
                if (!captureField->property("activeFocus").toBool())
                    return;
                if (!sendFocusedUndo(captureField)) {
                    failSmoke(QStringLiteral("Ctrl+Z não foi enviado ao campo de captura focado."));
                    return;
                }
                state = 14;
                return;

            case 12:
                if (!rowEditor || !rowEditor->property("activeFocus").toBool())
                    return;
                if (!sendFocusedUndo(rowEditor)) {
                    failSmoke(QStringLiteral("Ctrl+Z não foi enviado ao editor de linha focado."));
                    return;
                }
                state = 13;
                return;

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

            case 14:
                controller.navigate(QStringLiteral("daily"));
                if (controller.entries().size() != 1
                    || controller.entries().first().toMap().value(QStringLiteral("status")).toInt() != 0) {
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
        });
        smokePoller.start();
    }

    return app.exec();
}

#include "main.moc"
