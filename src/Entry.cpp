#include "Entry.h"

#include <QDateTime>

Entry Entry::create(const QString &content)
{
    Entry entry;
    entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    entry.text = content;
    entry.createdAt = QDateTime::currentMSecsSinceEpoch();
    entry.updatedAt = entry.createdAt;
    entry.createdLocalDate = QDate::currentDate();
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
