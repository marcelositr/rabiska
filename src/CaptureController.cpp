#include "CaptureController.h"
#include "EntryParser.h"

#include <QStandardPaths>
#include <QDir>
#include <QUrl>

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
    return m_repository.entriesForDate(QDate::currentDate(), m_showDiscarded);
}

QString CaptureController::error() const { return m_error; }

bool CaptureController::showingDiscarded() const { return m_showDiscarded; }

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
