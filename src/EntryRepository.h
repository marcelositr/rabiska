#pragma once

#include "Entry.h"

#include <QSqlDatabase>
#include <QVariantList>

class EntryRepository final {
public:
    explicit EntryRepository(const QString &databasePath);
    ~EntryRepository();

    bool isOpen() const;
    QString errorString() const;
    bool add(const Entry &entry);
    bool update(const Entry &entry, const QString &action = QStringLiteral("edited"));
    bool setStatus(const QString &id, EntryStatus status);
    bool schedule(const QString &id, const QString &date, const QString &month);
    bool undo();
    QVariantList entriesForDate(const QDate &date) const;
    QList<Entry> allEntries() const;

private:
    bool initialize();
    bool recordHistory(const QString &entryId, const QString &action,
                       const QString &before, const QString &after);
    QString snapshot(const Entry &entry) const;
    Entry readEntry(const class QSqlQuery &query) const;

    QSqlDatabase m_database;
    QString m_connectionName;
    QString m_error;
};
