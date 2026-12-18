#include "CaptureController.h"
#include "EntryParser.h"

#include <QStandardPaths>
#include <QDir>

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
    return m_repository.entriesForDate(QDate::currentDate());
}

QString CaptureController::error() const { return m_error; }

bool CaptureController::capture(const QString &line)
{
    if (line.trimmed().isEmpty())
        return true;
    const ParsedEntry parsed = EntryParser::parse(line);
    const bool ok = m_repository.add(parsed.entry);
    if (!ok) {
        m_error = m_repository.errorString();
        emit errorChanged();
        return false;
    }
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
            if (ok) emit entriesChanged();
            return ok;
        }
    }
    return false;
}

bool CaptureController::complete(const QString &id)
{
    const bool ok = m_repository.setStatus(id, EntryStatus::Done);
    if (ok) emit entriesChanged();
    return ok;
}

bool CaptureController::discard(const QString &id)
{
    const bool ok = m_repository.setStatus(id, EntryStatus::Discarded);
    if (ok) emit entriesChanged();
    return ok;
}

bool CaptureController::schedule(const QString &id, const QString &destination)
{
    const bool month = destination.size() == 7;
    const bool ok = m_repository.schedule(id, month ? QString() : destination, month ? destination : QString());
    if (ok) emit entriesChanged();
    return ok;
}

bool CaptureController::undo()
{
    const bool ok = m_repository.undo();
    if (ok) emit entriesChanged();
    return ok;
}

void CaptureController::refresh() { emit entriesChanged(); }
