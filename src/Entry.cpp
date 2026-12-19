#include "Entry.h"

#include <QDateTime>

Entry Entry::create(const QString &content)
{
    return create(content, QDate::currentDate());
}

Entry Entry::create(const QString &content, const QDate &createdLocalDate)
{
    Entry entry;
    entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    entry.text = content;
    entry.createdAt = QDateTime::currentMSecsSinceEpoch();
    entry.updatedAt = entry.createdAt;
    entry.createdLocalDate = createdLocalDate;
    return entry;
}

QString Entry::activeDate() const
{
    if (!scheduledDate.isEmpty())
        return scheduledDate;
    if (!scheduledMonth.isEmpty())
        return scheduledMonth + QStringLiteral("-01");
    return createdLocalDate.toString(Qt::ISODate);
}
