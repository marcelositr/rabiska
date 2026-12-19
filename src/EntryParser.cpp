// SPDX-License-Identifier: GPL-3.0-or-later
#include "EntryParser.h"

#include <QRegularExpression>
#include <algorithm>

namespace {
struct TextSpan {
    qsizetype start;
    qsizetype length;
};

QList<QRegularExpressionMatch> findMatches(const QString &text,
                                           const QRegularExpression &expression)
{
    QList<QRegularExpressionMatch> result;
    auto iterator = expression.globalMatch(text);
    while (iterator.hasNext())
        result.append(iterator.next());
    return result;
}

void appendSpan(const QRegularExpressionMatch &match, int capture,
                QList<TextSpan> &spans)
{
    spans.append({match.capturedStart(capture), match.capturedLength(capture)});
}

QString removeSpans(QString text, QList<TextSpan> spans)
{
    std::sort(spans.begin(), spans.end(),
              [](const TextSpan &left, const TextSpan &right) {
                  return left.start > right.start;
              });
    for (const TextSpan &span : spans)
        text.remove(span.start, span.length);
    return text;
}

bool isMarkerOnlyLine(const QString &line)
{
    static const QRegularExpression expression(
        QStringLiteral("^(?:\\s*(?:[+=~]|X|\\*|!)\\s*)+$"));
    return expression.match(line).hasMatch();
}

bool isInLeadingMetadata(const QString &line, int position)
{
    static const QRegularExpression expression(QStringLiteral(
        "^(?:\\s*(?:[+=~]|X|\\*|!|#[\\p{L}\\p{N}][\\p{L}\\p{N}_-]*"
        "|>\\d{4}-\\d{2}(?:-\\d{2})?)\\s*)*$"));
    return expression.match(line.left(position)).hasMatch();
}

bool isValidDestination(const QString &destination, bool *isMonth)
{
    if (destination.size() == 7) {
        const bool valid =
            QDate::fromString(destination + QStringLiteral("-01"), Qt::ISODate).isValid();
        if (valid && isMonth)
            *isMonth = true;
        return valid;
    }

    if (destination.size() == 10) {
        const bool valid = QDate::fromString(destination, Qt::ISODate).isValid();
        if (valid && isMonth)
            *isMonth = false;
        return valid;
    }

    return false;
}
}

ParsedEntry EntryParser::parse(const QString &line, const QDate &createdLocalDate)
{
    ParsedEntry parsed;
    parsed.original = line;
    parsed.entry = Entry::create(line, createdLocalDate);

    if (line.trimmed().isEmpty() || isMarkerOnlyLine(line))
        return parsed;

    QList<TextSpan> spans;

    // A type marker is structural only when exactly one standalone type token exists.
    static const QRegularExpression typeExpression(
        QStringLiteral("(^|\\s)([+=~])(?=\\s|$)"));
    const auto typeMatches = findMatches(line, typeExpression);
    if (typeMatches.size() == 1) {
        const auto &match = typeMatches.first();
        const QString marker = match.captured(2);
        if (marker == QStringLiteral("+"))
            parsed.entry.kind = EntryKind::Task;
        else if (marker == QStringLiteral("="))
            parsed.entry.kind = EntryKind::Event;
        else
            parsed.entry.kind = EntryKind::Note;
        appendSpan(match, 0, spans);
    }

    // X and ! are prefix metadata. Identical tokens after ordinary text stay literal.
    static const QRegularExpression completedExpression(
        QStringLiteral("(^|\\s)(X)(?=\\s|$)"));
    QList<QRegularExpressionMatch> leadingCompleted;
    for (const auto &match : findMatches(line, completedExpression)) {
        if (isInLeadingMetadata(line, match.capturedStart(2)))
            leadingCompleted.append(match);
    }
    if (leadingCompleted.size() == 1) {
        parsed.entry.status = EntryStatus::Done;
        appendSpan(leadingCompleted.first(), 0, spans);
    }

    // Priority is a standalone token; repeated occurrences are left untouched.
    static const QRegularExpression priorityExpression(
        QStringLiteral("(^|\\s)(\\*)(?=\\s|$)"));
    const auto priorityMatches = findMatches(line, priorityExpression);
    if (priorityMatches.size() == 1) {
        parsed.entry.priority = true;
        appendSpan(priorityMatches.first(), 0, spans);
    }

    static const QRegularExpression inspirationExpression(
        QStringLiteral("(^|\\s)(!)(?=\\s|$)"));
    QList<QRegularExpressionMatch> leadingInspiration;
    for (const auto &match : findMatches(line, inspirationExpression)) {
        if (isInLeadingMetadata(line, match.capturedStart(2)))
            leadingInspiration.append(match);
    }
    if (leadingInspiration.size() == 1) {
        parsed.entry.inspiration = true;
        appendSpan(leadingInspiration.first(), 0, spans);
    }

    // Invalid destinations remain literal. Only valid destinations are counted.
    static const QRegularExpression destinationExpression(
        QStringLiteral("(^|\\s)(>\\d{4}-\\d{2}(?:-\\d{2})?)(?=\\s|$)"));
    QList<QRegularExpressionMatch> validDestinations;
    QString validDestination;
    bool destinationIsMonth = false;
    for (const auto &match : findMatches(line, destinationExpression)) {
        bool isMonth = false;
        const QString destination = match.captured(2).mid(1);
        if (isValidDestination(destination, &isMonth)) {
            validDestinations.append(match);
            validDestination = destination;
            destinationIsMonth = isMonth;
        }
    }
    if (validDestinations.size() == 1) {
        if (destinationIsMonth)
            parsed.entry.scheduledMonth = validDestination;
        else
            parsed.entry.scheduledDate = validDestination;
        appendSpan(validDestinations.first(), 0, spans);
    }

    // The first valid hashtag is structural; later hashtags remain ordinary text.
    static const QRegularExpression collectionExpression(QStringLiteral(
        "(^|\\s)(#[\\p{L}\\p{N}][\\p{L}\\p{N}_-]*)(?=$|\\s|[\\p{P}\\p{S}])"));
    const auto collectionMatches = findMatches(line, collectionExpression);
    if (!collectionMatches.isEmpty()) {
        const auto &match = collectionMatches.first();
        parsed.entry.collection = match.captured(2).mid(1);
        appendSpan(match, 0, spans);
    }

    parsed.entry.text = removeSpans(line, spans).trimmed();

    // Keep collection-only input visible, preserving the existing capture contract.
    if (parsed.entry.text.isEmpty())
        parsed.entry.text = line.trimmed();

    return parsed;
}
