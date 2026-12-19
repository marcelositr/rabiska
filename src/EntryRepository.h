// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Entry.h"

#include <QSqlDatabase>
#include <QVariantList>
#include <QList>
#include <functional>

class QSqlQuery;

class EntryRepository final {
public:
    using TodayProvider = std::function<QDate()>;

    explicit EntryRepository(const QString &databasePath, TodayProvider todayProvider = {});
    ~EntryRepository();

    bool isOpen() const;
    QString errorString() const;
    bool entryById(const QString &id, Entry *entry) const;
    bool add(const Entry &entry);
    bool update(const Entry &entry, const QString &action = QStringLiteral("edited"));
    bool setStatus(const QString &id, EntryStatus status);
    bool toggleCompletion(const QString &id);
    bool schedule(const QString &id, const QString &date, const QString &month);
    bool undo();
    QDate today() const;
    QVariantList entriesForToday(bool includeDiscarded = false) const;
    QVariantList entriesForDate(const QDate &date, bool includeDiscarded = false) const;
    QVariantList entriesForMonth(const QDate &month, bool includeDiscarded = false) const;
    QVariantList migrationGhostsForMonth(const QDate &month) const;
    QVariantList futureEntries() const;
    QVariantList futureEntries(const QDate &currentDate) const;
    QVariantList searchEntries(const QString &term) const;
    QVariantList entriesForCollection(const QString &collection) const;
    QVariantList indexItems() const;
    QList<Entry> allEntries() const;
    int historyCount() const;
    bool exportMarkdown(const QString &path) const;
    bool importMarkdown(const QString &path);

private:
    bool initialize();
    bool beginImmediate();
    bool commitImmediate();
    void rollbackImmediate();
    bool readEntryById(const QString &id, Entry *entry) const;
    bool updateLocked(const Entry &before, Entry updated, const QString &action);
    bool recordHistory(const QString &entryId, const QString &action,
                       const QString &before, const QString &after);
    QString snapshot(const Entry &entry) const;
    Entry readEntry(const QSqlQuery &query) const;

    QSqlDatabase m_database;
    TodayProvider m_todayProvider;
    bool m_initialized = false;
    QString m_connectionName;
    QString m_error;
    QString m_lastHistoryId;
    QList<QString> m_undoStack;
};
