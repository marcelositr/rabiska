#include "EntryParser.h"

#include <QRegularExpression>
#include <QSet>

namespace {
QList<QString> captures(const QString &text, const QRegularExpression &expression)
{
    QList<QString> result;
    auto it = expression.globalMatch(text);
    while (it.hasNext())
        result.append(it.next().captured());
    return result;
}
}

ParsedEntry EntryParser::parse(const QString &line)
{
    ParsedEntry parsed;
    parsed.original = line;
    parsed.entry = Entry::create(line);

    if (line.trimmed().isEmpty())
        return parsed;

    QString content = line;

    // ASCII markers are intentionally single, whitespace-delimited tokens.
    const QRegularExpression typeExpression(QStringLiteral("(^|\\s)([+=~])(?=\\s|$)"));
    const auto typeMatches = captures(content, typeExpression);
    QSet<QString> types;
    for (const QString &match : typeMatches)
        types.insert(match.trimmed());

    if (types.size() == 1) {
        const QString marker = *types.constBegin();
        if (marker == QStringLiteral("+"))
            parsed.entry.kind = EntryKind::Task;
        else if (marker == QStringLiteral("="))
            parsed.entry.kind = EntryKind::Event;
        else
            parsed.entry.kind = EntryKind::Note;
        content.remove(typeExpression);
    }

    const QRegularExpression completedExpression(QStringLiteral("(^|\\s)X(?=\\s|$)"));
    if (!captures(content, completedExpression).isEmpty()) {
        parsed.entry.status = EntryStatus::Done;
        content.remove(completedExpression);
    }

    // Asterisk is a priority flag only when it is a standalone token.
    const QRegularExpression priorityExpression(QStringLiteral("(^|\\s)\\*(?=\\s|$)"));
    if (!captures(content, priorityExpression).isEmpty()) {
        parsed.entry.priority = true;
        content.remove(priorityExpression);
    }

    const QRegularExpression inspirationExpression(QStringLiteral("(^|\\s)!(?=\\s|$)"));
    if (!captures(content, inspirationExpression).isEmpty()) {
        parsed.entry.inspiration = true;
        content.remove(inspirationExpression);
    }

    const QRegularExpression destinationExpression(QStringLiteral("(^|\\s)>(\\d{4}-\\d{2}(?:-\\d{2})?)(?=\\s|$)"));
    const auto destinations = captures(content, destinationExpression);
    if (destinations.size() == 1) {
        const QString destination = destinations.first().trimmed().mid(1);
        if (destination.size() == 7
            && QDate::fromString(destination + QStringLiteral("-01"), Qt::ISODate).isValid()) {
            parsed.entry.scheduledMonth = destination;
            content.remove(destinationExpression);
        } else if (destination.size() == 10
                   && QDate::fromString(destination, Qt::ISODate).isValid()) {
            parsed.entry.scheduledDate = destination;
            content.remove(destinationExpression);
        }
    }

    const QRegularExpression collectionExpression(QStringLiteral("(^|\\s)#([\\p{L}\\p{N}][\\p{L}\\p{N}_-]*)(?=\\s|$)"));
    const auto collectionMatches = captures(content, collectionExpression);
    if (collectionMatches.size() == 1) {
        const auto match = collectionExpression.match(content);
        if (match.hasMatch()) {
            parsed.entry.collection = match.captured(2);
            content.remove(match.capturedStart(), match.capturedLength());
        }
    }

    parsed.entry.text = content.trimmed();
    // Keep recognized metadata when the only content is a collection token.
    // Retain the original token as visible text rather than silently losing the tag.
    if (parsed.entry.text.isEmpty())
        parsed.entry.text = line.trimmed();

    return parsed;
}
