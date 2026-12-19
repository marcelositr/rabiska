#include "EntryRepository.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QMap>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QDir>
#include <QUuid>
#include <algorithm>

namespace {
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
        {QStringLiteral("scheduled_date"), e.scheduledDate.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(e.scheduledDate)},
        {QStringLiteral("scheduled_month"), e.scheduledMonth.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(e.scheduledMonth)},
        {QStringLiteral("collection"), e.collection.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(e.collection)},
        {QStringLiteral("sort_order"), e.sortOrder}
    };
}

Entry entryFromObject(const QJsonObject &o)
{
    Entry e;
    e.id = o.value(QStringLiteral("id")).toString();
    e.text = o.value(QStringLiteral("text")).toString();
    e.kind = static_cast<EntryKind>(o.value(QStringLiteral("kind")).toInt());
    e.status = static_cast<EntryStatus>(o.value(QStringLiteral("status")).toInt());
    e.priority = o.value(QStringLiteral("priority")).toBool();
    e.inspiration = o.value(QStringLiteral("inspiration")).toBool();
    e.createdAt = o.value(QStringLiteral("created_at")).toVariant().toLongLong();
    e.createdLocalDate = QDate::fromString(o.value(QStringLiteral("created_local_date")).toString(), Qt::ISODate);
    e.updatedAt = o.value(QStringLiteral("updated_at")).toVariant().toLongLong();
    e.scheduledDate = o.value(QStringLiteral("scheduled_date")).toString();
    e.scheduledMonth = o.value(QStringLiteral("scheduled_month")).toString();
    e.collection = o.value(QStringLiteral("collection")).toString();
    e.sortOrder = o.value(QStringLiteral("sort_order")).toVariant().toLongLong();
    return e;
}

QString compactJson(const QJsonObject &object)
{
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

bool validUuid(const QString &value)
{
    static const QRegularExpression expression(
        QStringLiteral("^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}$"));
    return expression.match(value).hasMatch();
}

bool validEntryObject(const QJsonObject &o)
{
    const QString id = o.value(QStringLiteral("id")).toString();
    const QString date = o.value(QStringLiteral("created_local_date")).toString();
    const QString scheduledDate = o.value(QStringLiteral("scheduled_date")).toString();
    const QString scheduledMonth = o.value(QStringLiteral("scheduled_month")).toString();
    const int kind = o.value(QStringLiteral("kind")).toInt(-1);
    const int status = o.value(QStringLiteral("status")).toInt(-1);
    const QJsonValue scheduledDateValue = o.value(QStringLiteral("scheduled_date"));
    const QJsonValue scheduledMonthValue = o.value(QStringLiteral("scheduled_month"));
    const QJsonValue collectionValue = o.value(QStringLiteral("collection"));
    if (!validUuid(id) || !o.value(QStringLiteral("text")).isString()
        || !o.value(QStringLiteral("priority")).isBool()
        || !o.value(QStringLiteral("inspiration")).isBool()
        || kind < 0 || kind > 3 || status < 0 || status > 2
        || !o.value(QStringLiteral("created_at")).isDouble()
        || !o.value(QStringLiteral("updated_at")).isDouble()
        || !o.value(QStringLiteral("sort_order")).isDouble()
        || o.value(QStringLiteral("sort_order")).toDouble() < 1
        || !QDate::fromString(date, Qt::ISODate).isValid()
        || !(scheduledDateValue.isNull() || scheduledDateValue.isString())
        || !(scheduledMonthValue.isNull() || scheduledMonthValue.isString())
        || !(collectionValue.isNull() || collectionValue.isString())
        || (!scheduledDate.isEmpty() && !QDate::fromString(scheduledDate, Qt::ISODate).isValid())
        || (!scheduledMonth.isEmpty() && (scheduledMonth.size() != 7
            || !QDate::fromString(scheduledMonth + QStringLiteral("-01"), Qt::ISODate).isValid()))
        || (!scheduledDate.isEmpty() && !scheduledMonth.isEmpty()))
        return false;
    return true;
}

bool readBlocks(const QString &section, const QString &marker,
                QList<QJsonObject> *result, QString *error)
{
    const QStringList lines = section.split(QLatin1Char('\n'), Qt::KeepEmptyParts);
    auto lineAt = [&lines](qsizetype index) {
        QString line = lines.at(index);
        if (line.endsWith(QLatin1Char('\r')))
            line.chop(1);
        return line;
    };

    qsizetype index = 0;
    const QString openingFence = QString(3, QLatin1Char(96)) + QStringLiteral("yaml");
    const QString closingFence = QString(3, QLatin1Char(96));
    while (index < lines.size()) {
        const QString line = lineAt(index);
        if (line.trimmed().isEmpty()) {
            ++index;
            continue;
        }
        if (line != marker) {
            *error = QStringLiteral("Conteúdo inesperado na seção; esperado o marcador %1.").arg(marker);
            return false;
        }

        ++index;
        if (index >= lines.size() || lineAt(index) != openingFence) {
            *error = QStringLiteral("O marcador %1 não é seguido por uma fence yaml de abertura.").arg(marker);
            return false;
        }
        ++index;

        QStringList payloadLines;
        while (index < lines.size() && lineAt(index) != closingFence) {
            payloadLines.append(lineAt(index));
            ++index;
        }
        if (index >= lines.size()) {
            *error = QStringLiteral("Bloco %1 sem fence de fechamento.").arg(marker);
            return false;
        }
        if (payloadLines.isEmpty() || payloadLines.join(QLatin1Char('\n')).trimmed().isEmpty()) {
            *error = QStringLiteral("Bloco %1 vazio.").arg(marker);
            return false;
        }

        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(
            payloadLines.join(QLatin1Char('\n')).toUtf8(), &parseError);
        if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
            *error = QStringLiteral("JSON inválido no bloco %1: %2").arg(marker, parseError.errorString());
            return false;
        }
        result->append(document.object());
        ++index;
    }
    return true;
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
    m_initialized = initialize();
}

EntryRepository::~EntryRepository()
{
    const QString name = m_connectionName;
    m_database.close();
    m_database = QSqlDatabase();
    QSqlDatabase::removeDatabase(name);
}

bool EntryRepository::isOpen() const { return m_database.isOpen() && m_initialized; }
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
    return compactJson(entryObject(entry));
}

bool EntryRepository::recordHistory(const QString &entryId, const QString &action,
                                    const QString &before, const QString &after)
{
    m_lastHistoryId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("INSERT INTO entry_history(id, entry_id, action, before_json, after_json, occurred_at) VALUES(?, ?, ?, ?, ?, ?)"));
    query.addBindValue(m_lastHistoryId);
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
    m_error.clear();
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
        if (m_error.isEmpty()) m_error = query.lastError().text();
        m_database.rollback();
        return false;
    }
    if (!m_database.commit()) {
        m_error = m_database.lastError().text();
        m_database.rollback();
        return false;
    }
    return true;
}

bool EntryRepository::update(const Entry &entry, const QString &action)
{
    m_error.clear();
    const auto existing = allEntries();
    const auto it = std::find_if(existing.cbegin(), existing.cend(), [&](const Entry &e) { return e.id == entry.id; });
    if (it == existing.cend())
        return false;
    Entry updated = entry;
    updated.updatedAt = QDateTime::currentMSecsSinceEpoch();
    if (!m_database.transaction()) {
        m_error = m_database.lastError().text();
        return false;
    }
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
        if (m_error.isEmpty()) m_error = query.lastError().text();
        m_database.rollback();
        return false;
    }
    if (!m_database.commit()) {
        m_error = m_database.lastError().text();
        m_database.rollback();
        return false;
    }
    m_undoStack.append(m_lastHistoryId);
    return true;
}

bool EntryRepository::setStatus(const QString &id, EntryStatus status)
{
    m_error.clear();
    for (const Entry &entry : allEntries()) {
        if (entry.id == id) {
            Entry changed = entry;
            changed.status = status;
            return update(changed, status == EntryStatus::Done ? QStringLiteral("completed")
                : status == EntryStatus::Discarded ? QStringLiteral("discarded") : QStringLiteral("reopened"));
        }
    }
    return false;
}

bool EntryRepository::schedule(const QString &id, const QString &date, const QString &month)
{
    m_error.clear();
    if (!date.isEmpty() && (date.size() != 10 || !QDate::fromString(date, Qt::ISODate).isValid())) {
        m_error = QStringLiteral("Data inválida. Use YYYY-MM-DD.");
        return false;
    }
    if (!month.isEmpty() && (month.size() != 7
        || !QDate::fromString(month + QStringLiteral("-01"), Qt::ISODate).isValid())) {
        m_error = QStringLiteral("Mês inválido. Use YYYY-MM.");
        return false;
    }
    if (!date.isEmpty() && !month.isEmpty()) {
        m_error = QStringLiteral("Informe uma data ou um mês, não ambos.");
        return false;
    }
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

int EntryRepository::historyCount() const
{
    QSqlQuery query(m_database);
    if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM entry_history")) || !query.next())
        return -1;
    return query.value(0).toInt();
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

QVariantList EntryRepository::entriesForDate(const QDate &date, bool includeDiscarded) const
{
    QVariantList todayEntries;
    QVariantList overdueEntries;
    QVariantList discardedEntries;
    const QString day = date.toString(Qt::ISODate);
    const QString month = date.toString(QStringLiteral("yyyy-MM"));
    for (const Entry &e : allEntries()) {
        if (e.status == EntryStatus::Discarded) {
            if (includeDiscarded) {
                discardedEntries.append(QVariantMap{
                    {QStringLiteral("id"), e.id},
                    {QStringLiteral("text"), e.text},
                    {QStringLiteral("kind"), static_cast<int>(e.kind)},
                    {QStringLiteral("status"), static_cast<int>(e.status)},
                    {QStringLiteral("priority"), e.priority},
                    {QStringLiteral("inspiration"), e.inspiration},
                    {QStringLiteral("collection"), e.collection},
                    {QStringLiteral("scheduled_date"), e.scheduledDate},
                    {QStringLiteral("scheduled_month"), e.scheduledMonth},
                    {QStringLiteral("created_local_date"), e.createdLocalDate.toString(Qt::ISODate)},
                    {QStringLiteral("overdue"), false}
                });
            }
            continue;
        }
        const bool activeToday = !e.scheduledDate.isEmpty()
            ? e.scheduledDate == day
            : e.scheduledMonth.isEmpty() && e.createdLocalDate.toString(Qt::ISODate) == day;
        const bool overdueTask = e.kind == EntryKind::Task && e.status == EntryStatus::Open
            && ((!e.scheduledDate.isEmpty() && e.scheduledDate < day)
                || (!e.scheduledMonth.isEmpty() && e.scheduledMonth < month));
        if ((activeToday || overdueTask) && e.status != EntryStatus::Discarded) {
            const QVariantMap item{
                {QStringLiteral("id"), e.id},
                {QStringLiteral("text"), e.text},
                {QStringLiteral("kind"), static_cast<int>(e.kind)},
                {QStringLiteral("status"), static_cast<int>(e.status)},
                {QStringLiteral("priority"), e.priority},
                {QStringLiteral("inspiration"), e.inspiration},
                {QStringLiteral("collection"), e.collection},
                {QStringLiteral("scheduled_date"), e.scheduledDate},
                {QStringLiteral("scheduled_month"), e.scheduledMonth},
                {QStringLiteral("created_local_date"), e.createdLocalDate.toString(Qt::ISODate)},
                {QStringLiteral("overdue"), overdueTask}
            };
            if (overdueTask)
                overdueEntries.append(item);
            else
                todayEntries.append(item);
        }
    }
    todayEntries.append(overdueEntries);
    todayEntries.append(discardedEntries);
    return todayEntries;
}


namespace {
QVariantMap entryVariant(const Entry &e, bool overdue = false)
{
    return {
        {QStringLiteral("id"), e.id},
        {QStringLiteral("text"), e.text},
        {QStringLiteral("kind"), static_cast<int>(e.kind)},
        {QStringLiteral("status"), static_cast<int>(e.status)},
        {QStringLiteral("priority"), e.priority},
        {QStringLiteral("inspiration"), e.inspiration},
        {QStringLiteral("collection"), e.collection},
        {QStringLiteral("scheduled_date"), e.scheduledDate},
        {QStringLiteral("scheduled_month"), e.scheduledMonth},
        {QStringLiteral("created_local_date"), e.createdLocalDate.toString(Qt::ISODate)},
        {QStringLiteral("active_date"), e.activeDate()},
        {QStringLiteral("calendar_date"), e.scheduledMonth.isEmpty() ? e.activeDate() : QString()},
        {QStringLiteral("overdue"), overdue}
    };
}
}

QVariantList EntryRepository::entriesForMonth(const QDate &monthDate, bool includeDiscarded) const
{
    QList<Entry> matches;
    const QString month = monthDate.toString(QStringLiteral("yyyy-MM"));
    for (const Entry &entry : allEntries()) {
        if (entry.status == EntryStatus::Discarded && !includeDiscarded)
            continue;
        const QString activeMonth = !entry.scheduledDate.isEmpty()
            ? entry.scheduledDate.left(7)
            : !entry.scheduledMonth.isEmpty()
                ? entry.scheduledMonth
                : entry.createdLocalDate.toString(QStringLiteral("yyyy-MM"));
        if (activeMonth == month)
            matches.append(entry);
    }
    std::stable_sort(matches.begin(), matches.end(), [](const Entry &left, const Entry &right) {
        if (left.activeDate() != right.activeDate())
            return left.activeDate() < right.activeDate();
        return left.sortOrder < right.sortOrder;
    });

    QVariantList result;
    for (const Entry &entry : matches)
        result.append(entryVariant(entry));
    return result;
}

QVariantList EntryRepository::migrationGhostsForMonth(const QDate &monthDate) const
{
    const QString month = monthDate.toString(QStringLiteral("yyyy-MM"));
    const QList<Entry> entries = allEntries();
    QHash<QString, Entry> entriesById;
    for (const Entry &entry : entries)
        entriesById.insert(entry.id, entry);

    QSet<QString> emitted;
    QVariantList result;
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT entry_id,before_json FROM entry_history WHERE action='migrated' ORDER BY occurred_at,id"));
    if (!query.exec())
        return result;

    while (query.next()) {
        const QString entryId = query.value(0).toString();
        const QJsonObject before = QJsonDocument::fromJson(query.value(1).toString().toUtf8()).object();
        const QString oldDate = before.value(QStringLiteral("scheduled_date")).toString();
        const QString oldMonth = before.value(QStringLiteral("scheduled_month")).toString();
        const QString oldLocation = !oldDate.isEmpty() ? oldDate
            : !oldMonth.isEmpty() ? oldMonth
            : before.value(QStringLiteral("created_local_date")).toString();
        const QString oldActiveDate = !oldDate.isEmpty() ? oldDate
            : !oldMonth.isEmpty() ? oldMonth + QStringLiteral("-01") : oldLocation;
        if (oldLocation.left(7) != month || !entriesById.contains(entryId))
            continue;

        const Entry current = entriesById.value(entryId);
        if (current.status == EntryStatus::Discarded || current.activeDate() == oldActiveDate)
            continue;

        const QString key = entryId + QLatin1Char('|') + oldLocation;
        if (emitted.contains(key))
            continue;
        emitted.insert(key);

        QVariantMap ghost = entryVariant(current);
        ghost.insert(QStringLiteral("is_ghost"), true);
        ghost.insert(QStringLiteral("ghost_location"), oldLocation);
        ghost.insert(QStringLiteral("active_date"), oldLocation);
        result.append(ghost);
    }
    return result;
}


QVariantList EntryRepository::futureEntries(const QDate &currentDate) const
{
    QList<Entry> matches;
    const QString currentMonth = currentDate.toString(QStringLiteral("yyyy-MM"));
    for (const Entry &entry : allEntries()) {
        if (entry.status == EntryStatus::Discarded)
            continue;
        const QString destinationMonth = !entry.scheduledDate.isEmpty()
            ? entry.scheduledDate.left(7) : entry.scheduledMonth;
        if (!destinationMonth.isEmpty() && destinationMonth > currentMonth)
            matches.append(entry);
    }

    std::stable_sort(matches.begin(), matches.end(), [](const Entry &left, const Entry &right) {
        if (left.activeDate() != right.activeDate())
            return left.activeDate() < right.activeDate();
        return left.sortOrder < right.sortOrder;
    });

    QVariantList result;
    for (const Entry &entry : matches)
        result.append(entryVariant(entry));
    return result;
}

QVariantList EntryRepository::searchEntries(const QString &term) const
{
    QVariantList result;
    const QString needle = term.trimmed();
    if (needle.isEmpty())
        return result;
    for (const Entry &entry : allEntries()) {
        if (entry.status == EntryStatus::Discarded)
            continue;
        if (entry.text.contains(needle, Qt::CaseInsensitive)
            || entry.collection.contains(needle, Qt::CaseInsensitive))
            result.append(entryVariant(entry));
    }
    return result;
}


QVariantList EntryRepository::entriesForCollection(const QString &collection) const
{
    QVariantList result;
    for (const Entry &entry : allEntries()) {
        if (entry.status != EntryStatus::Discarded && entry.collection.compare(collection, Qt::CaseInsensitive) == 0)
            result.append(entryVariant(entry));
    }
    return result;
}

QVariantList EntryRepository::indexItems() const
{
    QMap<QString, int> months;
    QMap<QString, QPair<QString, int>> collections;
    for (const Entry &entry : allEntries()) {
        if (entry.status == EntryStatus::Discarded)
            continue;
        const QString month = !entry.scheduledDate.isEmpty()
            ? entry.scheduledDate.left(7)
            : !entry.scheduledMonth.isEmpty()
                ? entry.scheduledMonth
                : entry.createdLocalDate.toString(QStringLiteral("yyyy-MM"));
        if (!month.isEmpty())
            months[month] += 1;
        if (!entry.collection.isEmpty()) {
            const QString key = entry.collection.toCaseFolded();
            auto it = collections.find(key);
            if (it == collections.end())
                collections.insert(key, qMakePair(entry.collection, 1));
            else
                it.value().second += 1;
        }
    }

    QVariantList result;
    for (auto it = months.cbegin(); it != months.cend(); ++it) {
        result.append(QVariantMap{
            {QStringLiteral("type"), QStringLiteral("month")},
            {QStringLiteral("name"), it.key()},
            {QStringLiteral("count"), it.value()}
        });
    }
    for (auto it = collections.cbegin(); it != collections.cend(); ++it) {
        result.append(QVariantMap{
            {QStringLiteral("type"), QStringLiteral("collection")},
            {QStringLiteral("name"), it.value().first},
            {QStringLiteral("count"), it.value().second}
        });
    }
    return result;
}

bool EntryRepository::undo()
{
    m_error.clear();
    if (m_undoStack.isEmpty()) {
        m_error = QStringLiteral("Nada para desfazer nesta sessão.");
        return false;
    }
    const QString historyId = m_undoStack.takeLast();
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT entry_id,before_json FROM entry_history WHERE id=?"));
    query.addBindValue(historyId);
    if (!query.exec() || !query.next()) {
        m_error = query.lastError().text();
        return false;
    }
    const QString entryId = query.value(0).toString();
    const QJsonObject before = QJsonDocument::fromJson(query.value(1).toString().toUtf8()).object();
    Entry restored = entryFromObject(before);
    restored.updatedAt = QDateTime::currentMSecsSinceEpoch();

    Entry current;
    for (const Entry &entry : allEntries()) {
        if (entry.id == entryId) { current = entry; break; }
    }
    if (current.id.isEmpty())
        return false;

    if (!m_database.transaction()) {
        m_error = m_database.lastError().text();
        return false;
    }
    QSqlQuery updateQuery(m_database);
    updateQuery.prepare(QStringLiteral("UPDATE entries SET text=?,kind=?,status=?,priority=?,inspiration=?,updated_at=?,scheduled_date=?,scheduled_month=?,collection=? WHERE id=?"));
    updateQuery.addBindValue(restored.text);
    updateQuery.addBindValue(static_cast<int>(restored.kind));
    updateQuery.addBindValue(static_cast<int>(restored.status));
    updateQuery.addBindValue(restored.priority);
    updateQuery.addBindValue(restored.inspiration);
    updateQuery.addBindValue(restored.updatedAt);
    updateQuery.addBindValue(restored.scheduledDate.isEmpty() ? QVariant() : QVariant(restored.scheduledDate));
    updateQuery.addBindValue(restored.scheduledMonth.isEmpty() ? QVariant() : QVariant(restored.scheduledMonth));
    updateQuery.addBindValue(restored.collection.isEmpty() ? QVariant() : QVariant(restored.collection));
    updateQuery.addBindValue(restored.id);
    if (!updateQuery.exec() || !recordHistory(restored.id, QStringLiteral("undone"), snapshot(current), snapshot(restored))) {
        m_error = updateQuery.lastError().text();
        m_database.rollback();
        return false;
    }
    if (!m_database.commit()) {
        m_error = m_database.lastError().text();
        m_database.rollback();
        return false;
    }
    return true;
}

bool EntryRepository::exportMarkdown(const QString &path) const
{
    auto *self = const_cast<EntryRepository *>(this);
    self->m_error.clear();

    const QFileInfo destinationInfo(path);
    const QFileInfo databaseInfo(m_database.databaseName());
    const QString destinationCanonical = destinationInfo.canonicalFilePath();
    const QString databaseCanonical = databaseInfo.canonicalFilePath();
    const QString destinationPath = QDir::cleanPath(destinationCanonical.isEmpty()
        ? destinationInfo.absoluteFilePath() : destinationCanonical);
    const QString databasePath = QDir::cleanPath(databaseCanonical.isEmpty()
        ? databaseInfo.absoluteFilePath() : databaseCanonical);
    if (destinationPath == databasePath) {
        self->m_error = QStringLiteral("O destino da exportação não pode ser o próprio banco de dados.");
        return false;
    }

    QString output = QStringLiteral("---\nformat_id: entry-stream\nformat_version: 1\nexported_at: %1\n---\n\n# Entries\n\n")
        .arg(QDateTime::currentMSecsSinceEpoch());

    QSqlQuery entriesQuery(m_database);
    if (!entriesQuery.exec(QStringLiteral(
            "SELECT id,text,kind,status,priority,inspiration,created_at,created_local_date,updated_at,"
            "scheduled_date,scheduled_month,collection,sort_order FROM entries ORDER BY sort_order"))) {
        self->m_error = entriesQuery.lastError().text();
        return false;
    }
    const QString yamlFence = QString(3, QLatin1Char(96)) + QStringLiteral("yaml");
    const QString fence = QString(3, QLatin1Char(96));
    while (entriesQuery.next()) {
        output += QStringLiteral("<!-- entry -->\n%1\n%2\n%3\n\n")
            .arg(yamlFence, compactJson(entryObject(readEntry(entriesQuery))), fence);
    }
    if (entriesQuery.lastError().isValid()) {
        self->m_error = entriesQuery.lastError().text();
        return false;
    }

    output += QStringLiteral("# History\n\n");
    QSqlQuery historyQuery(m_database);
    if (!historyQuery.exec(QStringLiteral(
            "SELECT id,entry_id,action,before_json,after_json,occurred_at "
            "FROM entry_history ORDER BY occurred_at,id"))) {
        self->m_error = historyQuery.lastError().text();
        return false;
    }
    while (historyQuery.next()) {
        QJsonValue beforeValue(QJsonValue::Null);
        QJsonValue afterValue(QJsonValue::Null);
        if (!historyQuery.value(3).isNull()) {
            const QJsonDocument beforeDocument = QJsonDocument::fromJson(historyQuery.value(3).toString().toUtf8());
            if (!beforeDocument.isObject()) {
                self->m_error = QStringLiteral("Não foi possível ler um snapshot do histórico durante a exportação.");
                return false;
            }
            beforeValue = beforeDocument.object();
        }
        if (!historyQuery.value(4).isNull()) {
            const QJsonDocument afterDocument = QJsonDocument::fromJson(historyQuery.value(4).toString().toUtf8());
            if (!afterDocument.isObject()) {
                self->m_error = QStringLiteral("Não foi possível ler um snapshot do histórico durante a exportação.");
                return false;
            }
            afterValue = afterDocument.object();
        }
        const QJsonObject history{
            {QStringLiteral("id"), historyQuery.value(0).toString()},
            {QStringLiteral("entry_id"), historyQuery.value(1).toString()},
            {QStringLiteral("action"), historyQuery.value(2).toString()},
            {QStringLiteral("before"), beforeValue},
            {QStringLiteral("after"), afterValue},
            {QStringLiteral("occurred_at"), historyQuery.value(5).toLongLong()}
        };
        output += QStringLiteral("<!-- history -->\n%1\n%2\n%3\n\n")
            .arg(yamlFence, compactJson(history), fence);
    }
    if (historyQuery.lastError().isValid()) {
        self->m_error = historyQuery.lastError().text();
        return false;
    }

    const QByteArray bytes = output.toUtf8();
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        self->m_error = file.errorString();
        return false;
    }
    if (file.write(bytes) != bytes.size()) {
        self->m_error = file.errorString().isEmpty()
            ? QStringLiteral("Falha ao gravar o arquivo de exportação.") : file.errorString();
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        self->m_error = file.errorString();
        return false;
    }
    return true;
}

bool EntryRepository::importMarkdown(const QString &path)
{
    m_error.clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        m_error = file.errorString();
        return false;
    }
    const QByteArray inputBytes = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        m_error = file.errorString();
        return false;
    }
    const QString input = QString::fromUtf8(inputBytes);
    const QRegularExpression frontMatter(QStringLiteral("^---\\s*\\n([\\s\\S]*?)\\n---\\s*\\n"));
    const auto front = frontMatter.match(input);
    if (!front.hasMatch()) {
        m_error = QStringLiteral("Front matter ausente ou inválido.");
        return false;
    }
    const QString metadata = front.captured(1);
    const QRegularExpression idVersion(QStringLiteral("^format_id: entry-stream$"), QRegularExpression::MultilineOption);
    const QRegularExpression version(QStringLiteral("^format_version: 1$"), QRegularExpression::MultilineOption);
    const QRegularExpression exportedAt(QStringLiteral("^exported_at: [0-9]+$"), QRegularExpression::MultilineOption);
    if (!idVersion.match(metadata).hasMatch() || !version.match(metadata).hasMatch()
        || !exportedAt.match(metadata).hasMatch()) {
        m_error = QStringLiteral("Formato incompatível ou versão não suportada.");
        return false;
    }

    const QString body = input.mid(front.capturedEnd());
    const QRegularExpression entriesHeader(QStringLiteral("^# Entries\r?$"),
                                           QRegularExpression::MultilineOption);
    const QRegularExpression historyHeader(QStringLiteral("^# History\r?$"),
                                           QRegularExpression::MultilineOption);
    auto entriesMatches = entriesHeader.globalMatch(body);
    auto historyMatches = historyHeader.globalMatch(body);
    if (!entriesMatches.hasNext() || !historyMatches.hasNext()) {
        m_error = QStringLiteral("As seções Entries e History são obrigatórias.");
        return false;
    }
    const QRegularExpressionMatch entriesMatch = entriesMatches.next();
    const QRegularExpressionMatch historyMatch = historyMatches.next();
    if (entriesMatches.hasNext() || historyMatches.hasNext()
        || entriesMatch.capturedStart() > historyMatch.capturedStart()
        || !body.left(entriesMatch.capturedStart()).trimmed().isEmpty()) {
        m_error = QStringLiteral("As seções devem aparecer uma única vez, na ordem Entries e History, logo após o front matter.");
        return false;
    }

    const QString entriesSection = body.mid(entriesMatch.capturedEnd(),
        historyMatch.capturedStart() - entriesMatch.capturedEnd());
    const QString historySection = body.mid(historyMatch.capturedEnd());
    QList<QJsonObject> importedEntries;
    QList<QJsonObject> importedHistory;
    if (!readBlocks(entriesSection, QStringLiteral("<!-- entry -->"), &importedEntries, &m_error)
        || !readBlocks(historySection, QStringLiteral("<!-- history -->"), &importedHistory, &m_error))
        return false;

    QMap<QString, QJsonObject> entryById;
    QList<QJsonObject> uniqueEntries;
    for (const QJsonObject &object : importedEntries) {
        if (!validEntryObject(object)) {
            m_error = QStringLiteral("Entry inválido no arquivo: campos obrigatórios ou valores fora do formato.");
            return false;
        }
        const QString id = object.value(QStringLiteral("id")).toString();
        if (entryById.contains(id)) {
            if (entryById.value(id) != object) {
                m_error = QStringLiteral("O arquivo contém IDs de Entry repetidos com conteúdo divergente.");
                return false;
            }
            continue;
        }
        entryById.insert(id, object);
        uniqueEntries.append(object);
    }

    QMap<QString, QJsonObject> uniqueHistory;
    for (const QJsonObject &object : importedHistory) {
        const QString id = object.value(QStringLiteral("id")).toString();
        const QString entryId = object.value(QStringLiteral("entry_id")).toString();
        const QJsonValue beforeValue = object.value(QStringLiteral("before"));
        const QJsonValue afterValue = object.value(QStringLiteral("after"));
        if (!validUuid(id) || !validUuid(entryId) || object.value(QStringLiteral("action")).toString().isEmpty()
            || !object.value(QStringLiteral("occurred_at")).isDouble()
            || object.value(QStringLiteral("occurred_at")).toDouble() < 0
            || (beforeValue.isNull() && afterValue.isNull())
            || !(beforeValue.isNull() || beforeValue.isObject())
            || !(afterValue.isNull() || afterValue.isObject())
            || (beforeValue.isObject() && (!validEntryObject(beforeValue.toObject())
                || beforeValue.toObject().value(QStringLiteral("id")).toString() != entryId))
            || (afterValue.isObject() && (!validEntryObject(afterValue.toObject())
                || afterValue.toObject().value(QStringLiteral("id")).toString() != entryId))) {
            m_error = QStringLiteral("Evento de histórico inválido.");
            return false;
        }
        if (uniqueHistory.contains(id) && uniqueHistory.value(id) != object) {
            m_error = QStringLiteral("O arquivo contém IDs de histórico repetidos com conteúdo divergente.");
            return false;
        }
        uniqueHistory.insert(id, object);
    }

    if (!m_database.transaction()) {
        m_error = m_database.lastError().text();
        return false;
    }
    auto fail = [this]() {
        m_database.rollback();
        return false;
    };

    QSet<qint64> usedOrders;
    qint64 maxOrder = 0;
    QSqlQuery existingQuery(m_database);
    if (!existingQuery.exec(QStringLiteral("SELECT id,text,kind,status,priority,inspiration,created_at,created_local_date,updated_at,scheduled_date,scheduled_month,collection,sort_order FROM entries"))) {
        m_error = existingQuery.lastError().text();
        return fail();
    }
    QMap<QString, QJsonObject> existingEntries;
    while (existingQuery.next()) {
        const Entry e = readEntry(existingQuery);
        existingEntries.insert(e.id, entryObject(e));
        usedOrders.insert(e.sortOrder);
        maxOrder = qMax(maxOrder, e.sortOrder);
    }

    QMap<QString, qint64> sortOrderRemap;
    for (const QJsonObject &sourceObject : uniqueEntries) {
        const QString id = sourceObject.value(QStringLiteral("id")).toString();
        if (existingEntries.contains(id)) {
            QJsonObject existingObject = existingEntries.value(id);
            QJsonObject sourceComparable = sourceObject;
            QJsonObject existingComparable = existingObject;
            const qint64 sourceOrder = sourceComparable.value(QStringLiteral("sort_order")).toVariant().toLongLong();
            const qint64 existingOrder = existingComparable.value(QStringLiteral("sort_order")).toVariant().toLongLong();
            sourceComparable.remove(QStringLiteral("sort_order"));
            existingComparable.remove(QStringLiteral("sort_order"));
            if (existingComparable != sourceComparable) {
                m_error = QStringLiteral("Conflito: o ID %1 já existe com conteúdo diferente.").arg(id);
                return fail();
            }
            if (sourceOrder != existingOrder)
                sortOrderRemap.insert(id, existingOrder);
            continue;
        }

        QJsonObject object = sourceObject;
        Entry e = entryFromObject(object);
        if (usedOrders.contains(e.sortOrder)) {
            do { ++maxOrder; } while (usedOrders.contains(maxOrder));
            e.sortOrder = maxOrder;
            object.insert(QStringLiteral("sort_order"), static_cast<double>(maxOrder));
            sortOrderRemap.insert(id, e.sortOrder);
        } else {
            maxOrder = qMax(maxOrder, e.sortOrder);
        }
        usedOrders.insert(e.sortOrder);

        QSqlQuery insert(m_database);
        insert.prepare(QStringLiteral("INSERT INTO entries(id,text,kind,status,priority,inspiration,created_at,created_local_date,updated_at,scheduled_date,scheduled_month,collection,sort_order) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?)"));
        insert.addBindValue(e.id);
        insert.addBindValue(e.text);
        insert.addBindValue(static_cast<int>(e.kind));
        insert.addBindValue(static_cast<int>(e.status));
        insert.addBindValue(e.priority);
        insert.addBindValue(e.inspiration);
        insert.addBindValue(e.createdAt);
        insert.addBindValue(e.createdLocalDate.toString(Qt::ISODate));
        insert.addBindValue(e.updatedAt);
        insert.addBindValue(e.scheduledDate.isEmpty() ? QVariant() : QVariant(e.scheduledDate));
        insert.addBindValue(e.scheduledMonth.isEmpty() ? QVariant() : QVariant(e.scheduledMonth));
        insert.addBindValue(e.collection.isEmpty() ? QVariant() : QVariant(e.collection));
        insert.addBindValue(e.sortOrder);
        if (!insert.exec()) {
            m_error = insert.lastError().text();
            return fail();
        }
        existingEntries.insert(id, object);
    }

    for (const QJsonObject &object : uniqueHistory) {
        const QString id = object.value(QStringLiteral("id")).toString();
        const QString entryId = object.value(QStringLiteral("entry_id")).toString();
        if (!existingEntries.contains(entryId)) {
            m_error = QStringLiteral("Histórico referencia Entry inexistente: %1").arg(entryId);
            return fail();
        }
        QSqlQuery existingHistory(m_database);
        existingHistory.prepare(QStringLiteral("SELECT entry_id,action,before_json,after_json,occurred_at FROM entry_history WHERE id=?"));
        existingHistory.addBindValue(id);
        if (!existingHistory.exec()) {
            m_error = existingHistory.lastError().text();
            return fail();
        }
        QJsonValue beforeValue = object.value(QStringLiteral("before"));
        QJsonValue afterValue = object.value(QStringLiteral("after"));
        if (sortOrderRemap.contains(entryId)) {
            const double remappedOrder = static_cast<double>(sortOrderRemap.value(entryId));
            if (beforeValue.isObject()) {
                QJsonObject snapshot = beforeValue.toObject();
                if (snapshot.value(QStringLiteral("id")).toString() == entryId)
                    snapshot.insert(QStringLiteral("sort_order"), remappedOrder);
                beforeValue = snapshot;
            }
            if (afterValue.isObject()) {
                QJsonObject snapshot = afterValue.toObject();
                if (snapshot.value(QStringLiteral("id")).toString() == entryId)
                    snapshot.insert(QStringLiteral("sort_order"), remappedOrder);
                afterValue = snapshot;
            }
        }
        const QString before = beforeValue.isNull() ? QString() : compactJson(beforeValue.toObject());
        const QString after = afterValue.isNull() ? QString() : compactJson(afterValue.toObject());
        if (existingHistory.next()) {
            const bool same = existingHistory.value(0).toString() == entryId
                && existingHistory.value(1).toString() == object.value(QStringLiteral("action")).toString()
                && existingHistory.value(2).toString() == before
                && existingHistory.value(3).toString() == after
                && existingHistory.value(4).toLongLong() == object.value(QStringLiteral("occurred_at")).toVariant().toLongLong();
            if (!same) {
                m_error = QStringLiteral("Conflito no ID de histórico %1.").arg(id);
                return fail();
            }
            continue;
        }

        QSqlQuery insertHistory(m_database);
        insertHistory.prepare(QStringLiteral("INSERT INTO entry_history(id,entry_id,action,before_json,after_json,occurred_at) VALUES(?,?,?,?,?,?)"));
        insertHistory.addBindValue(id);
        insertHistory.addBindValue(entryId);
        insertHistory.addBindValue(object.value(QStringLiteral("action")).toString());
        insertHistory.addBindValue(before.isEmpty() ? QVariant() : QVariant(before));
        insertHistory.addBindValue(after.isEmpty() ? QVariant() : QVariant(after));
        insertHistory.addBindValue(object.value(QStringLiteral("occurred_at")).toVariant().toLongLong());
        if (!insertHistory.exec()) {
            m_error = insertHistory.lastError().text();
            return fail();
        }
    }

    if (!m_database.commit()) {
        m_error = m_database.lastError().text();
        m_database.rollback();
        return false;
    }
    return true;
}
