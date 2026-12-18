#include "EntryParser.h"

#include <QRegularExpression>

namespace {
struct Token {
    QString value;
    int start = 0;
    int length = 0;
};

QList<Token> matches(const QString &text, const QRegularExpression &expression)
{
    QList<Token> result;
    auto it = expression.globalMatch(text);
    while (it.hasNext()) {
        const auto match = it.next();
        result.append({match.captured(), match.capturedStart(), match.capturedLength()});
    }
    return result;
}

bool separated(const QString &text, int position)
{
    if (position == 0)
        return true;
    const QChar previous = text.at(position - 1);
    return previous.isSpace() || previous.isPunctuation();
}
}

ParsedEntry EntryParser::parse(const QString &line)
{
    ParsedEntry parsed;
    parsed.original = line;
    parsed.entry = Entry::create(line);

    if (line.trimmed().isEmpty())
        return parsed;

    const auto typeTokens = matches(line, QRegularExpression(QStringLiteral("(^|\\s)([•○–])(?=\\s|$)")));
    QSet<QString> types;
    for (const auto &token : typeTokens)
        types.insert(token.value.trimmed());

    if (types.size() == 1) {
        const QString marker = *types.constBegin();
        if (marker == QStringLiteral("•"))
            parsed.entry.kind = EntryKind::Task;
        else if (marker == QStringLiteral("○"))
            parsed.entry.kind = EntryKind::Event;
        else
            parsed.entry.kind = EntryKind::Note;
    }

    QString content = line;
    if (types.size() == 1) {
        const QChar marker = parsed.entry.kind == EntryKind::Task ? QChar(0x2022)
            : parsed.entry.kind == EntryKind::Event ? QChar(0x25CB) : QChar(0x2013);
        content.remove(QRegularExpression(QStringLiteral("(^|\\s)%1(?=\\s|$)").arg(QString(marker))));
    }

    const auto priorities = matches(content, QRegularExpression(QStringLiteral("(^|\\s)\\*(?=\\s|$)")));
    if (!priorities.isEmpty()) {
        parsed.entry.priority = true;
        content.remove(QRegularExpression(QStringLiteral("(^|\\s)\\*(?=\\s|$)")));
    }

    const auto inspirations = matches(content, QRegularExpression(QStringLiteral("(^|\\s)!(?=\\s|$)")));
    if (!inspirations.isEmpty()) {
        parsed.entry.inspiration = true;
        content.remove(QRegularExpression(QStringLiteral("(^|\\s)!(?=\\s|$)")));
    }

    const auto destinations = matches(content, QRegularExpression(QStringLiteral("(^|\\s)>(\\d{4}-\\d{2}(?:-\\d{2})?)(?=\\s|$)")));
    if (destinations.size() == 1) {
        const QString destination = destinations.first().value.mid(1).trimmed();
        const QDate date = QDate::fromString(destination, Qt::ISODate);
        if (destination.size() == 7 && QDate::fromString(destination + QStringLiteral("-01"), Qt::ISODate).isValid()) {
            parsed.entry.scheduledMonth = destination;
            content.remove(QRegularExpression(QStringLiteral("(^|\\s)>%1(?=\\s|$)").arg(QRegularExpression::escape(destination))));
        } else if (destination.size() == 10 && date.isValid()) {
            parsed.entry.scheduledDate = destination;
            content.remove(QRegularExpression(QStringLiteral("(^|\\s)>%1(?=\\s|$)").arg(QRegularExpression::escape(destination))));
        }
    }

    const QRegularExpression collectionExpression(QStringLiteral("(^|\\s)#([\\p{L}\\p{N}][\\p{L}\\p{N}_-]*)(?=\\s|$)"));
    const auto collections = matches(content, collectionExpression);
    if (!collections.isEmpty()) {
        const auto match = collectionExpression.match(content);
        if (match.hasMatch()) {
            parsed.entry.collection = match.captured(2);
            content.remove(match.capturedStart(), match.capturedLength());
        }
    }

    parsed.entry.text = content.simplified();
    if (parsed.entry.text.isEmpty()) {
        parsed.entry = Entry::create(line);
    }
    return parsed;
}
