#include "EntryRepository.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QStandardPaths>
#include <QDir>
#include <QUuid>

namespace {
QString statusName(EntryStatus status)
{
    switch (status) {
    case EntryStatus::Done: return QStringLiteral("done");
    case EntryStatus::Discarded: return QStringLiteral("discarded");
    default: return QStringLiteral("open");
    }
}

QJsonObject entryObject(const Entry &e)
{
    return {
        {QStringLiteral("id"), e.id},
        {QStringLiteral("text"), e.text},
        {QStringLiteral("kind"), static_cast<int>(e.kind)},
        {QStringLiteral("status"), static_cast<int>(e.status)},
        {QStringLiteral("priority"), e.priority},
        {QStringLiteral("inspiration"), e.inspiration},
        {QStringLiteral("created_at"), e.createdAt},
        {QStringLiteral("created_local_date"), e.createdLocalDate.toString(Qt::ISODate)},
        {QStringLiteral("updated_at"), e.updatedAt},
        {QStringLiteral("scheduled_date"), e.scheduledDate},
        {QStringLiteral("scheduled_month"), e.scheduledMonth},
        {QStringLiteral("collection"), e.collection},
        {QStringLiteral("sort_order"), e.sortOrder}
    };
}
}

EntryRepository::EntryRepository(const QString &databasePath)
{
    m_connectionName = QStringLiteral("rabiska-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    m_database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_database.setDatabaseName(databasePath);
    if (!m_database.open()) {
        m_error = m_database.lastError().text();
        return;
    }
    initialize();
}

EntryRepository::~EntryRepository()
{
    const QString name = m_connectionName;
    m_database.close();
    m_database = QSqlDatabase();
    QSqlDatabase::removeDatabase(name);
}

bool EntryRepository::isOpen() const { return m_database.isOpen(); }
QString EntryRepository::errorString() const { return m_error; }

bool EntryRepository::initialize()
{
    QSqlQuery query(m_database);
    const QStringList statements = {
        QStringLiteral("PRAGMA foreign_keys = ON"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS entries (id TEXT PRIMARY KEY, text TEXT NOT NULL, kind INTEGER NOT NULL DEFAULT 0 CHECK(kind BETWEEN 0 AND 3), status INTEGER NOT NULL DEFAULT 0 CHECK(status BETWEEN 0 AND 2), priority INTEGER NOT NULL DEFAULT 0, inspiration INTEGER NOT NULL DEFAULT 0, created_at INTEGER NOT NULL, created_local_date TEXT NOT NULL, updated_at INTEGER NOT NULL, scheduled_date TEXT, scheduled_month TEXT, collection TEXT, sort_order INTEGER NOT NULL UNIQUE, CHECK(scheduled_date IS NULL OR scheduled_month IS NULL))"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS entry_history (id TEXT PRIMARY KEY, entry_id TEXT NOT NULL REFERENCES entries(id), action TEXT NOT NULL, before_json TEXT, after_json TEXT, occurred_at INTEGER NOT NULL)")
    };
    for (const QString &sql : statements) {
        if (!query.exec(sql)) {
            m_error = query.lastError().text();
            return false;
        }
    }
    return true;
}

QString EntryRepository::snapshot(const Entry &entry) const
{
    return QString::fromUtf8(QJsonDocument(entryObject(entry)).toJson(QJsonDocument::Compact));
}

bool EntryRepository::recordHistory(const QString &entryId, const QString &action,
                                    const QString &before, const QString &after)
{
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("INSERT INTO entry_history(id, entry_id, action, before_json, after_json, occurred_at) VALUES(?, ?, ?, ?, ?, ?)"));
    query.addBindValue(QUuid::createUuid().toString(QUuid::WithoutBraces));
    query.addBindValue(entryId);
    query.addBindValue(action);
    query.addBindValue(before.isNull() ? QVariant() : QVariant(before));
    query.addBindValue(after.isNull() ? QVariant() : QVariant(after));
    query.addBindValue(QDateTime::currentMSecsSinceEpoch());
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}

bool EntryRepository::add(const Entry &entry)
{
    if (!m_database.transaction()) {
        m_error = m_database.lastError().text();
        return false;
    }
    QSqlQuery orderQuery(m_database);
    if (!orderQuery.exec(QStringLiteral("SELECT COALESCE(MAX(sort_order), 0) + 1 FROM entries")) || !orderQuery.next()) {
        m_error = orderQuery.lastError().text();
        m_database.rollback();
        return false;
    }
    Entry stored = entry;
    stored.sortOrder = orderQuery.value(0).toLongLong();
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("INSERT INTO entries(id,text,kind,status,priority,inspiration,created_at,created_local_date,updated_at,scheduled_date,scheduled_month,collection,sort_order) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?)"));
    query.addBindValue(stored.id);
    query.addBindValue(stored.text);
    query.addBindValue(static_cast<int>(stored.kind));
    query.addBindValue(static_cast<int>(stored.status));
    query.addBindValue(stored.priority);
    query.addBindValue(stored.inspiration);
    query.addBindValue(stored.createdAt);
    query.addBindValue(stored.createdLocalDate.toString(Qt::ISODate));
    query.addBindValue(stored.updatedAt);
    query.addBindValue(stored.scheduledDate.isEmpty() ? QVariant() : QVariant(stored.scheduledDate));
    query.addBindValue(stored.scheduledMonth.isEmpty() ? QVariant() : QVariant(stored.scheduledMonth));
    query.addBindValue(stored.collection.isEmpty() ? QVariant() : QVariant(stored.collection));
    query.addBindValue(stored.sortOrder);
    if (!query.exec() || !recordHistory(stored.id, QStringLiteral("created"), QString(), snapshot(stored))) {
        m_error = query.lastError().text();
        m_database.rollback();
        return false;
    }
    return m_database.commit();
}

bool EntryRepository::update(const Entry &entry, const QString &action)
{
    const auto existing = allEntries();
    auto it = std::find_if(existing.cbegin(), existing.cend(), [&](const Entry &e) { return e.id == entry.id; });
    if (it == existing.cend())
        return false;
    Entry updated = entry;
    updated.updatedAt = QDateTime::currentMSecsSinceEpoch();
    if (!m_database.transaction())
        return false;
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE entries SET text=?,kind=?,status=?,priority=?,inspiration=?,updated_at=?,scheduled_date=?,scheduled_month=?,collection=? WHERE id=?"));
    query.addBindValue(updated.text);
    query.addBindValue(static_cast<int>(updated.kind));
    query.addBindValue(static_cast<int>(updated.status));
    query.addBindValue(updated.priority);
    query.addBindValue(updated.inspiration);
    query.addBindValue(updated.updatedAt);
    query.addBindValue(updated.scheduledDate.isEmpty() ? QVariant() : QVariant(updated.scheduledDate));
    query.addBindValue(updated.scheduledMonth.isEmpty() ? QVariant() : QVariant(updated.scheduledMonth));
    query.addBindValue(updated.collection.isEmpty() ? QVariant() : QVariant(updated.collection));
    query.addBindValue(updated.id);
    if (!query.exec() || !recordHistory(updated.id, action, snapshot(*it), snapshot(updated))) {
        m_error = query.lastError().text();
        m_database.rollback();
        return false;
    }
    return m_database.commit();
}

bool EntryRepository::setStatus(const QString &id, EntryStatus status)
{
    for (const Entry &entry : allEntries()) {
        if (entry.id == id) {
            Entry changed = entry;
            changed.status = status;
            return update(changed, status == EntryStatus::Done ? QStringLiteral("completed")
                : status == EntryStatus::Discarded ? QStringLiteral("discarded") : QStringLiteral("undone"));
        }
    }
    return false;
}

bool EntryRepository::schedule(const QString &id, const QString &date, const QString &month)
{
    for (const Entry &entry : allEntries()) {
        if (entry.id == id) {
            Entry changed = entry;
            changed.scheduledDate = date;
            changed.scheduledMonth = month;
            return update(changed, QStringLiteral("migrated"));
        }
    }
    return false;
}

Entry EntryRepository::readEntry(const QSqlQuery &query) const
{
    Entry e;
    e.id = query.value(0).toString();
    e.text = query.value(1).toString();
    e.kind = static_cast<EntryKind>(query.value(2).toInt());
    e.status = static_cast<EntryStatus>(query.value(3).toInt());
    e.priority = query.value(4).toBool();
    e.inspiration = query.value(5).toBool();
    e.createdAt = query.value(6).toLongLong();
    e.createdLocalDate = QDate::fromString(query.value(7).toString(), Qt::ISODate);
    e.updatedAt = query.value(8).toLongLong();
    e.scheduledDate = query.value(9).toString();
    e.scheduledMonth = query.value(10).toString();
    e.collection = query.value(11).toString();
    e.sortOrder = query.value(12).toLongLong();
    return e;
}

QList<Entry> EntryRepository::allEntries() const
{
    QList<Entry> result;
    QSqlQuery query(m_database);
    if (!query.exec(QStringLiteral("SELECT id,text,kind,status,priority,inspiration,created_at,created_local_date,updated_at,scheduled_date,scheduled_month,collection,sort_order FROM entries ORDER BY sort_order")))
        return result;
    while (query.next())
        result.append(readEntry(query));
    return result;
}

QVariantList EntryRepository::entriesForDate(const QDate &date) const
{
    QVariantList result;
    const QString day = date.toString(Qt::ISODate);
    const QString month = date.toString(QStringLiteral("yyyy-MM"));
    for (const Entry &e : allEntries()) {
        const QString active = e.activeDate();
        if ((active == day || active.left(7) == month) && e.status != EntryStatus::Discarded) {
            result.append(QVariantMap{
                {QStringLiteral("id"), e.id},
                {QStringLiteral("text"), e.text},
                {QStringLiteral("kind"), static_cast<int>(e.kind)},
                {QStringLiteral("status"), static_cast<int>(e.status)},
                {QStringLiteral("priority"), e.priority},
                {QStringLiteral("inspiration"), e.inspiration},
                {QStringLiteral("collection"), e.collection},
                {QStringLiteral("scheduled_date"), e.scheduledDate},
                {QStringLiteral("scheduled_month"), e.scheduledMonth}
            });
        }
    }
    return result;
}

bool EntryRepository::undo()
{
    QSqlQuery query(m_database);
    if (!query.exec(QStringLiteral("SELECT id,entry_id,before_json FROM entry_history WHERE before_json IS NOT NULL ORDER BY occurred_at DESC LIMIT 1")) || !query.next())
        return false;
    const QString historyId = query.value(0).toString();
    const QString entryId = query.value(1).toString();
    const QJsonObject before = QJsonDocument::fromJson(query.value(2).toString().toUtf8()).object();
    Entry e;
    e.id = before.value(QStringLiteral("id")).toString();
    e.text = before.value(QStringLiteral("text")).toString();
    e.kind = static_cast<EntryKind>(before.value(QStringLiteral("kind")).toInt());
    e.status = static_cast<EntryStatus>(before.value(QStringLiteral("status")).toInt());
    e.priority = before.value(QStringLiteral("priority")).toBool();
    e.inspiration = before.value(QStringLiteral("inspiration")).toBool();
    e.createdAt = before.value(QStringLiteral("created_at")).toVariant().toLongLong();
    e.createdLocalDate = QDate::fromString(before.value(QStringLiteral("created_local_date")).toString(), Qt::ISODate);
    e.updatedAt = QDateTime::currentMSecsSinceEpoch();
    e.scheduledDate = before.value(QStringLiteral("scheduled_date")).toString();
    e.scheduledMonth = before.value(QStringLiteral("scheduled_month")).toString();
    e.collection = before.value(QStringLiteral("collection")).toString();
    e.sortOrder = before.value(QStringLiteral("sort_order")).toVariant().toLongLong();
    Q_UNUSED(historyId)
    Q_UNUSED(entryId)
    return update(e, QStringLiteral("undone"));
}
