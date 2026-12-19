#pragma once

#include <QString>
#include <QDate>
#include <QUuid>

enum class EntryKind : int { Common = 0, Task = 1, Event = 2, Note = 3 };
enum class EntryStatus : int { Open = 0, Done = 1, Discarded = 2 };

struct Entry {
    QString id;
    QString text;
    EntryKind kind = EntryKind::Common;
    EntryStatus status = EntryStatus::Open;
    bool priority = false;
    bool inspiration = false;
    qint64 createdAt = 0;
    QDate createdLocalDate;
    qint64 updatedAt = 0;
    QString scheduledDate;
    QString scheduledMonth;
    QString collection;
    qint64 sortOrder = 0;

    static Entry create(const QString &text);
    static Entry create(const QString &text, const QDate &createdLocalDate);
    QString activeDate() const;
};
