// SPDX-License-Identifier: GPL-3.0-or-later
#include "CaptureController.h"
#include "EntryParser.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QStandardPaths>
#include <QTimeZone>
#include <QUrl>
#include <QHash>
#include <utility>

namespace {
QString localizedDate(const QDate &date)
{
    const QLocale locale(QLocale::Portuguese, QLocale::Brazil);
    return locale.toString(date, QStringLiteral("dddd, d 'de' MMMM 'de' yyyy"));
}

QString localizedMonth(const QDate &date)
{
    const QLocale locale(QLocale::Portuguese, QLocale::Brazil);
    return locale.toString(date, QStringLiteral("MMMM yyyy"));
}
}

CaptureController::CaptureController(QObject *parent, const QString &databasePath,
                                     EntryRepository::TodayProvider todayProvider)
    : QObject(parent)
    , m_repository(databasePath.isEmpty() ? [] {
        const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(directory);
        return directory + QStringLiteral("/rabiska.sqlite");
    }() : databasePath, std::move(todayProvider))
{
    m_lastKnownToday = m_repository.today();
    m_month = QDate(m_lastKnownToday.year(), m_lastKnownToday.month(), 1);
    m_todayLabel = localizedDate(m_lastKnownToday);

    m_searchDebounceTimer.setSingleShot(true);
    m_searchDebounceTimer.setInterval(160);
    connect(&m_searchDebounceTimer, &QTimer::timeout, this, [this] {
        if (m_view == QStringLiteral("search"))
            refreshEntriesCache();
    });

    m_feedbackTimer.setSingleShot(true);
    m_feedbackTimer.setInterval(6000);
    connect(&m_feedbackTimer, &QTimer::timeout, this, [this] {
        setFeedback(QString());
    });

    m_midnightTimer.setSingleShot(true);
    connect(&m_midnightTimer, &QTimer::timeout, this, [this] {
        refreshToday();
        scheduleMidnightRefresh();
    });

    if (!m_repository.isOpen()) {
        m_error = m_repository.errorString();
    } else {
        refreshEntriesCache();
    }
    scheduleMidnightRefresh();
}

QVariantList CaptureController::entries() const
{
    return m_entriesCache;
}

QVariantList CaptureController::indexItems() const
{
    return m_indexItemsCache;
}

QString CaptureController::error() const { return m_error; }
QString CaptureController::feedback() const { return m_feedback; }
QString CaptureController::view() const { return m_view; }
QString CaptureController::monthLabel() const { return localizedMonth(m_month); }
QString CaptureController::todayLabel() const { return m_todayLabel; }
QVariantList CaptureController::monthCalendar() const { return m_monthCalendarCache; }
QString CaptureController::searchTerm() const { return m_searchTerm; }
bool CaptureController::showingDiscarded() const { return m_showDiscarded; }

QVariantList CaptureController::buildEntries() const
{
    if (m_view == QStringLiteral("monthly")) {
        QVariantList result = m_repository.entriesForMonth(m_month, m_showDiscarded);
        result.append(m_repository.migrationGhostsForMonth(m_month));
        return result;
    }
    if (m_view == QStringLiteral("future"))
        return m_repository.futureEntries();
    if (m_view == QStringLiteral("search"))
        return m_repository.searchEntries(m_searchTerm);
    if (m_view == QStringLiteral("collection"))
        return m_repository.entriesForCollection(m_collection);
    if (m_view == QStringLiteral("index"))
        return {};
    return m_repository.entriesForToday(m_showDiscarded);
}

QVariantList CaptureController::buildMonthCalendar() const
{
    QHash<QString, int> counts;
    for (const QVariant &value : m_monthEntriesCache) {
        const QString date = value.toMap().value(QStringLiteral("calendar_date")).toString();
        if (!date.isEmpty() && date.size() >= 10)
            ++counts[date.left(10)];
    }

    QVariantList cells;
    const QDate first(m_month.year(), m_month.month(), 1);
    const int offset = first.dayOfWeek() - 1;
    const int daysInMonth = m_month.daysInMonth();
    const QDate today = m_repository.today();
    for (int cell = 0; cell < 42; ++cell) {
        const int day = cell - offset + 1;
        if (day < 1 || day > daysInMonth) {
            cells.append(QVariantMap{{QStringLiteral("day"), QString()},
                                     {QStringLiteral("count"), 0}});
            continue;
        }
        const QDate date(m_month.year(), m_month.month(), day);
        const QString isoDate = date.toString(Qt::ISODate);
        cells.append(QVariantMap{
            {QStringLiteral("day"), QString::number(day)},
            {QStringLiteral("date"), isoDate},
            {QStringLiteral("count"), counts.value(isoDate)},
            {QStringLiteral("today"), date == today}
        });
    }
    return cells;
}

void CaptureController::refreshMonthEntriesCache()
{
    if (!m_monthEntriesCacheDirty)
        return;

    m_monthEntriesCache = m_repository.entriesForMonth(m_month, m_showDiscarded);
    m_monthGhostsCache = m_repository.migrationGhostsForMonth(m_month);
    m_monthEntriesCacheDirty = false;
}

void CaptureController::refreshEntriesCache()
{
    QVariantList updated;
    if (m_view == QStringLiteral("monthly")) {
        refreshMonthEntriesCache();
        updated = m_monthEntriesCache;
        updated.append(m_monthGhostsCache);
    } else {
        updated = buildEntries();
    }

    if (!m_entriesCacheValid || updated != m_entriesCache) {
        m_entriesCache = updated;
        m_entriesCacheValid = true;
        emit entriesChanged();
    }
}

void CaptureController::refreshIndexItemsCache()
{
    if (m_view != QStringLiteral("index") || !m_indexItemsCacheDirty)
        return;

    const QVariantList updated = m_repository.indexItems();
    if (updated != m_indexItemsCache) {
        m_indexItemsCache = updated;
        emit indexItemsChanged();
    }
    m_indexItemsCacheDirty = false;
}

void CaptureController::refreshMonthCalendarCache()
{
    if (m_view != QStringLiteral("monthly") || !m_monthCalendarCacheDirty)
        return;

    refreshMonthEntriesCache();
    const QVariantList updated = buildMonthCalendar();
    if (updated != m_monthCalendarCache) {
        m_monthCalendarCache = updated;
        emit monthCalendarChanged();
    }
    m_monthCalendarCacheDirty = false;
}

void CaptureController::refreshDataCaches()
{
    m_indexItemsCacheDirty = true;
    m_monthEntriesCacheDirty = true;
    m_monthCalendarCacheDirty = true;
    refreshEntriesCache();
    refreshIndexItemsCache();
    refreshMonthCalendarCache();
}

void CaptureController::navigate(const QString &destination)
{
    static const QStringList validViews = {
        QStringLiteral("daily"), QStringLiteral("monthly"), QStringLiteral("future"),
        QStringLiteral("index"), QStringLiteral("search")
    };
    if (!validViews.contains(destination))
        return;

    const bool viewChangedValue = m_view != destination;
    const bool discardedChanged = m_showDiscarded;
    if (!viewChangedValue && !discardedChanged)
        return;

    m_searchDebounceTimer.stop();
    m_view = destination;
    m_showDiscarded = false;
    setError(QString());
    setFeedback(QString());
    if (viewChangedValue)
        emit viewChanged();
    if (discardedChanged)
        emit showingDiscardedChanged();

    refreshEntriesCache();
    refreshIndexItemsCache();
    refreshMonthCalendarCache();
}

void CaptureController::previousMonth()
{
    const QDate previous = m_month.addMonths(-1);
    if (previous == m_month)
        return;
    m_month = previous;
    m_monthEntriesCacheDirty = true;
    m_monthCalendarCacheDirty = true;
    if (m_view != QStringLiteral("monthly")) {
        m_view = QStringLiteral("monthly");
        emit viewChanged();
    }
    setError(QString());
    setFeedback(QString());
    emit monthLabelChanged();
    refreshEntriesCache();
    refreshMonthCalendarCache();
}

void CaptureController::nextMonth()
{
    const QDate next = m_month.addMonths(1);
    if (next == m_month)
        return;
    m_month = next;
    m_monthEntriesCacheDirty = true;
    m_monthCalendarCacheDirty = true;
    if (m_view != QStringLiteral("monthly")) {
        m_view = QStringLiteral("monthly");
        emit viewChanged();
    }
    setError(QString());
    setFeedback(QString());
    emit monthLabelChanged();
    refreshEntriesCache();
    refreshMonthCalendarCache();
}

void CaptureController::openMonth(const QString &month)
{
    const QDate parsed = QDate::fromString(month + QStringLiteral("-01"), Qt::ISODate);
    if (!parsed.isValid())
        return;

    const QDate selected(parsed.year(), parsed.month(), 1);
    const bool dateChanged = m_month != selected;
    const bool viewChangedValue = m_view != QStringLiteral("monthly");
    const bool discardedChanged = m_showDiscarded;
    if (!dateChanged && !viewChangedValue && !discardedChanged)
        return;

    m_month = selected;
    if (dateChanged) {
        m_monthEntriesCacheDirty = true;
        m_monthCalendarCacheDirty = true;
    }
    m_view = QStringLiteral("monthly");
    m_showDiscarded = false;
    m_searchDebounceTimer.stop();
    setError(QString());
    setFeedback(QString());
    if (dateChanged)
        emit monthLabelChanged();
    if (viewChangedValue)
        emit viewChanged();
    if (discardedChanged)
        emit showingDiscardedChanged();
    refreshEntriesCache();
    refreshMonthCalendarCache();
}

void CaptureController::openEntry(const QString &id)
{
    Entry entry;
    if (!m_repository.entryById(id, &entry))
        return;

    const QDate activeDate = QDate::fromString(entry.activeDate().left(10), Qt::ISODate);
    if (!activeDate.isValid())
        return;

    const QDate selected(activeDate.year(), activeDate.month(), 1);
    const bool dateChanged = m_month != selected;
    const bool viewChangedValue = m_view != QStringLiteral("monthly");
    const bool discardedChanged = m_showDiscarded;
    m_month = selected;
    if (dateChanged) {
        m_monthEntriesCacheDirty = true;
        m_monthCalendarCacheDirty = true;
    }
    m_view = QStringLiteral("monthly");
    m_showDiscarded = false;
    m_searchDebounceTimer.stop();
    setError(QString());
    if (dateChanged)
        emit monthLabelChanged();
    if (viewChangedValue)
        emit viewChanged();
    if (discardedChanged)
        emit showingDiscardedChanged();
    refreshEntriesCache();
    refreshMonthCalendarCache();
}

void CaptureController::openCollection(const QString &collection)
{
    if (collection.trimmed().isEmpty())
        return;
    const bool viewChangedValue = m_view != QStringLiteral("collection");
    const bool discardedChanged = m_showDiscarded;
    m_collection = collection;
    m_view = QStringLiteral("collection");
    m_showDiscarded = false;
    m_searchDebounceTimer.stop();
    setError(QString());
    setFeedback(QString());
    if (viewChangedValue)
        emit viewChanged();
    if (discardedChanged)
        emit showingDiscardedChanged();
    refreshEntriesCache();
}

void CaptureController::setSearchTerm(const QString &term)
{
    if (m_searchTerm == term)
        return;
    m_searchTerm = term;
    setError(QString());
    emit searchTermChanged();

    if (m_view != QStringLiteral("search")) {
        const bool discardedChanged = m_showDiscarded;
        m_view = QStringLiteral("search");
        m_showDiscarded = false;
        setError(QString());
        setFeedback(QString());
        emit viewChanged();
        if (discardedChanged)
            emit showingDiscardedChanged();
    }

    m_searchDebounceTimer.start();
}

void CaptureController::toggleDiscarded()
{
    if (m_view != QStringLiteral("daily"))
        return;
    m_showDiscarded = !m_showDiscarded;
    emit showingDiscardedChanged();
    refreshEntriesCache();
}

void CaptureController::setError(const QString &message)
{
    if (m_error == message)
        return;
    m_error = message;
    emit errorChanged();
}

void CaptureController::setFeedback(const QString &message)
{
    if (m_feedback == message)
        return;
    m_feedback = message;
    emit feedbackChanged();
    m_feedbackTimer.stop();
    if (!m_feedback.isEmpty())
        m_feedbackTimer.start();
}

QString CaptureController::localPath(const QString &url) const
{
    const QUrl parsed(url);
    return parsed.isLocalFile() ? parsed.toLocalFile() : url;
}

bool CaptureController::capture(const QString &line)
{
    if (line.trimmed().isEmpty())
        return true;

    const QDate today = m_repository.today();
    ParsedEntry parsed = EntryParser::parse(line, today);
    const QString destination = !parsed.entry.scheduledDate.isEmpty()
        ? parsed.entry.scheduledDate
        : parsed.entry.scheduledMonth;
    const bool ok = m_repository.add(parsed.entry);
    if (!ok) {
        setError(m_repository.errorString().isEmpty()
            ? QStringLiteral("A operação falhou.") : m_repository.errorString());
        return false;
    }

    setError(QString());
    if (!destination.isEmpty()) {
        setFeedback(QStringLiteral("Salvo em %1.").arg(destination));
    } else if (m_view != QStringLiteral("daily")) {
        setFeedback(QStringLiteral("Salvo em Hoje."));
    } else {
        setFeedback(QString());
    }
    refreshDataCaches();
    return true;
}

bool CaptureController::edit(const QString &id, const QString &text)
{
    Entry before;
    if (!m_repository.entryById(id, &before))
        return false;
    Entry changed = before;
    changed.text = text;
    const bool ok = m_repository.update(changed);
    if (ok) {
        setError(QString());
        refreshDataCaches();
    } else {
        setError(m_repository.errorString().isEmpty()
            ? QStringLiteral("Não foi possível editar o registro.") : m_repository.errorString());
    }
    return ok;
}

bool CaptureController::complete(const QString &id)
{
    const bool ok = m_repository.toggleCompletion(id);
    if (ok) {
        setError(QString());
        refreshDataCaches();
    } else {
        setError(m_repository.errorString().isEmpty()
            ? QStringLiteral("Não foi possível concluir o registro.")
            : m_repository.errorString());
    }
    return ok;
}

bool CaptureController::discard(const QString &id)
{
    const bool ok = m_repository.setStatus(id, EntryStatus::Discarded);
    if (ok) {
        setError(QString());
        refreshDataCaches();
    } else {
        setError(m_repository.errorString().isEmpty()
            ? QStringLiteral("Não foi possível descartar o registro.") : m_repository.errorString());
    }
    return ok;
}

bool CaptureController::schedule(const QString &id, const QString &destination)
{
    const QString value = destination.trimmed();
    const bool validMonth = value.size() == 7
        && QDate::fromString(value + QStringLiteral("-01"), Qt::ISODate).toString(
               Qt::ISODate).startsWith(value);
    const QDate parsedDate = QDate::fromString(value, Qt::ISODate);
    const bool validDate = value.size() == 10 && parsedDate.isValid()
        && parsedDate.toString(Qt::ISODate) == value;
    if (!validMonth && !validDate) {
        setError(QStringLiteral("Destino inválido. Use AAAA-MM ou AAAA-MM-DD."));
        return false;
    }

    const bool month = validMonth;
    const bool ok = m_repository.schedule(id, month ? QString() : value,
                                          month ? value : QString());
    if (ok) {
        setError(QString());
        setFeedback(QStringLiteral("Agendamento atualizado."));
        refreshDataCaches();
    } else {
        setError(m_repository.errorString().isEmpty()
            ? QStringLiteral("Não foi possível atualizar o agendamento.")
            : m_repository.errorString());
    }
    return ok;
}

bool CaptureController::removeSchedule(const QString &id)
{
    const bool ok = m_repository.schedule(id, QString(), QString());
    if (ok) {
        setError(QString());
        setFeedback(QStringLiteral("Agendamento removido."));
        refreshDataCaches();
    } else {
        setError(m_repository.errorString().isEmpty()
            ? QStringLiteral("Não foi possível remover o agendamento.")
            : m_repository.errorString());
    }
    return ok;
}

bool CaptureController::undo()
{
    const bool ok = m_repository.undo();
    if (ok) {
        setError(QString());
        setFeedback(QStringLiteral("Última alteração desfeita."));
        refreshDataCaches();
    } else {
        setError(m_repository.errorString().isEmpty()
            ? QStringLiteral("A operação falhou.") : m_repository.errorString());
    }
    return ok;
}

bool CaptureController::exportMarkdown(const QString &url)
{
    const QString path = localPath(url);
    const bool ok = m_repository.exportMarkdown(path);
    if (ok) {
        setError(QString());
        setFeedback(QStringLiteral("Exportação concluída: %1").arg(path));
    } else {
        setError(m_repository.errorString().isEmpty()
            ? QStringLiteral("Não foi possível exportar os registros.") : m_repository.errorString());
    }
    return ok;
}

bool CaptureController::importMarkdown(const QString &url)
{
    const QString path = localPath(url);
    const bool ok = m_repository.importMarkdown(path);
    if (ok) {
        setError(QString());
        setFeedback(QStringLiteral("Importação concluída: %1").arg(path));
        refreshDataCaches();
    } else {
        setError(m_repository.errorString().isEmpty()
            ? QStringLiteral("Não foi possível importar os registros.") : m_repository.errorString());
    }
    return ok;
}

void CaptureController::refresh()
{
    const QDate current = m_repository.today();
    if (current != m_lastKnownToday) {
        m_lastKnownToday = current;
        m_todayLabel = localizedDate(current);
        emit todayLabelChanged();
    }

    m_entriesCacheValid = false;
    refreshDataCaches();
}

void CaptureController::dismissError()
{
    setError(QString());
}

void CaptureController::refreshToday()
{
    const QDate current = m_repository.today();
    if (current == m_lastKnownToday)
        return;

    m_lastKnownToday = current;
    m_todayLabel = localizedDate(current);
    emit todayLabelChanged();

    if (m_view == QStringLiteral("daily") || m_view == QStringLiteral("future"))
        refreshEntriesCache();
    if (m_view == QStringLiteral("monthly")) {
        m_monthCalendarCacheDirty = true;
        refreshMonthCalendarCache();
    }
}

void CaptureController::scheduleMidnightRefresh()
{
    const QDateTime now = QDateTime::currentDateTime();
    const QDateTime midnightTomorrow(now.date().addDays(1), QTime(0, 0),
                                      QTimeZone::systemTimeZone());
    const qint64 milliseconds = qMax<qint64>(250, now.msecsTo(midnightTomorrow) + 100);
    m_midnightTimer.start(static_cast<int>(qMin<qint64>(milliseconds, 24 * 60 * 60 * 1000)));
}
