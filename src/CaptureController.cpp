#include "CaptureController.h"
#include "EntryParser.h"

#include <QStandardPaths>
#include <QDir>
#include <QUrl>
#include <QHash>

CaptureController::CaptureController(QObject *parent)
    : QObject(parent)
    , m_repository([] {
        const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(directory);
        return directory + QStringLiteral("/rabiska.sqlite");
    }())
{
    if (!m_repository.isOpen())
        m_error = m_repository.errorString();
}

QVariantList CaptureController::entries() const
{
    if (m_view == QStringLiteral("monthly")) {
        QVariantList result = m_repository.entriesForMonth(m_month, m_showDiscarded);
        result.append(m_repository.migrationGhostsForMonth(m_month));
        return result;
    }
    if (m_view == QStringLiteral("future"))
        return m_repository.futureEntries(QDate::currentDate());
    if (m_view == QStringLiteral("search"))
        return m_repository.searchEntries(m_searchTerm);
    if (m_view == QStringLiteral("collection"))
        return m_repository.entriesForCollection(m_collection);
    if (m_view == QStringLiteral("index"))
        return {};
    return m_repository.entriesForDate(QDate::currentDate(), m_showDiscarded);
}

QVariantList CaptureController::indexItems() const
{
    return m_repository.indexItems();
}

QString CaptureController::error() const { return m_error; }
QString CaptureController::view() const { return m_view; }
QString CaptureController::monthLabel() const { return m_month.toString(QStringLiteral("MMMM yyyy")); }

QVariantList CaptureController::monthCalendar() const
{
    QHash<QString, int> counts;
    const QVariantList monthEntries = m_repository.entriesForMonth(m_month);
    for (const QVariant &value : monthEntries) {
        const QVariantMap entry = value.toMap();
        if (!entry.value(QStringLiteral("scheduled_month")).toString().isEmpty())
            continue;
        const QString date = entry.value(QStringLiteral("active_date")).toString();
        if (!date.isEmpty() && date.size() >= 10)
            ++counts[date.left(10)];
    }

    QVariantList cells;
    const QDate first(m_month.year(), m_month.month(), 1);
    const int offset = first.dayOfWeek() - 1;
    const int daysInMonth = m_month.daysInMonth();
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
            {QStringLiteral("today"), date == QDate::currentDate()}
        });
    }
    return cells;
}
QString CaptureController::searchTerm() const { return m_searchTerm; }
bool CaptureController::showingDiscarded() const { return m_showDiscarded; }

void CaptureController::navigate(const QString &destination)
{
    static const QStringList validViews = {
        QStringLiteral("daily"), QStringLiteral("monthly"), QStringLiteral("future"),
        QStringLiteral("index"), QStringLiteral("search")
    };
    if (!validViews.contains(destination))
        return;
    m_view = destination;
    m_showDiscarded = false;
    emit entriesChanged();
}

void CaptureController::previousMonth()
{
    m_month = m_month.addMonths(-1);
    m_view = QStringLiteral("monthly");
    emit entriesChanged();
}

void CaptureController::nextMonth()
{
    m_month = m_month.addMonths(1);
    m_view = QStringLiteral("monthly");
    emit entriesChanged();
}

void CaptureController::openMonth(const QString &month)
{
    const QDate parsed = QDate::fromString(month + QStringLiteral("-01"), Qt::ISODate);
    if (!parsed.isValid())
        return;
    m_month = parsed;
    m_view = QStringLiteral("monthly");
    m_showDiscarded = false;
    emit entriesChanged();
}

void CaptureController::openEntry(const QString &id)
{
    for (const Entry &entry : m_repository.allEntries()) {
        if (entry.id != id)
            continue;
        const QDate activeDate = QDate::fromString(entry.activeDate().left(10), Qt::ISODate);
        if (!activeDate.isValid())
            return;
        m_month = QDate(activeDate.year(), activeDate.month(), 1);
        m_view = QStringLiteral("monthly");
        m_showDiscarded = false;
        emit entriesChanged();
        return;
    }
}

void CaptureController::openCollection(const QString &collection)
{
    if (collection.trimmed().isEmpty())
        return;
    m_collection = collection;
    m_view = QStringLiteral("collection");
    m_showDiscarded = false;
    emit entriesChanged();
}

void CaptureController::setSearchTerm(const QString &term)
{
    m_searchTerm = term;
    m_view = QStringLiteral("search");
    emit entriesChanged();
}

void CaptureController::toggleDiscarded()
{
    m_showDiscarded = !m_showDiscarded;
    emit entriesChanged();
}

void CaptureController::setError(const QString &message)
{
    if (m_error == message)
        return;
    m_error = message;
    emit errorChanged();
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
    const ParsedEntry parsed = EntryParser::parse(line);
    const bool ok = m_repository.add(parsed.entry);
    if (!ok) {
        setError(m_repository.errorString().isEmpty() ? QStringLiteral("A operação falhou.") : m_repository.errorString());
        return false;
    }
    setError(QString());
    emit entriesChanged();
    return true;
}

bool CaptureController::edit(const QString &id, const QString &text)
{
    for (const Entry &entry : m_repository.allEntries()) {
        if (entry.id == id) {
            Entry changed = entry;
            changed.text = text;
            const bool ok = m_repository.update(changed);
            if (ok) { setError(QString()); emit entriesChanged(); }
            else setError(m_repository.errorString().isEmpty() ? QStringLiteral("Não foi possível editar o registro.") : m_repository.errorString());
            return ok;
        }
    }
    return false;
}

bool CaptureController::complete(const QString &id)
{
    for (const Entry &entry : m_repository.allEntries()) {
        if (entry.id == id) {
            const EntryStatus status = entry.status == EntryStatus::Done ? EntryStatus::Open : EntryStatus::Done;
            const bool ok = m_repository.setStatus(id, status);
            if (ok) { setError(QString()); emit entriesChanged(); }
            else setError(m_repository.errorString().isEmpty() ? QStringLiteral("Não foi possível concluir o registro.") : m_repository.errorString());
            return ok;
        }
    }
    return false;
}

bool CaptureController::discard(const QString &id)
{
    const bool ok = m_repository.setStatus(id, EntryStatus::Discarded);
    if (ok) { setError(QString()); emit entriesChanged(); }
    else setError(m_repository.errorString().isEmpty() ? QStringLiteral("Não foi possível descartar o registro.") : m_repository.errorString());
    return ok;
}

bool CaptureController::schedule(const QString &id, const QString &destination)
{
    const bool month = destination.size() == 7;
    const bool ok = m_repository.schedule(id, month ? QString() : destination, month ? destination : QString());
    if (ok) { setError(QString()); emit entriesChanged(); }
    else setError(m_repository.errorString().isEmpty() ? QStringLiteral("A operação falhou.") : m_repository.errorString());
    return ok;
}

bool CaptureController::undo()
{
    const bool ok = m_repository.undo();
    if (ok) { setError(QString()); emit entriesChanged(); }
    else setError(m_repository.errorString().isEmpty() ? QStringLiteral("A operação falhou.") : m_repository.errorString());
    return ok;
}

bool CaptureController::exportMarkdown(const QString &url)
{
    const bool ok = m_repository.exportMarkdown(localPath(url));
    if (ok) setError(QString());
    else setError(m_repository.errorString().isEmpty() ? QStringLiteral("Não foi possível exportar os registros.") : m_repository.errorString());
    return ok;
}

bool CaptureController::importMarkdown(const QString &url)
{
    const bool ok = m_repository.importMarkdown(localPath(url));
    if (ok) { setError(QString()); emit entriesChanged(); }
    else setError(m_repository.errorString().isEmpty() ? QStringLiteral("A operação falhou.") : m_repository.errorString());
    return ok;
}

void CaptureController::refresh() { emit entriesChanged(); }
