#include "EntryParser.h"
#include "EntryRepository.h"

#include <QtTest>
#include <QTemporaryDir>

class RabiskaTest final : public QObject
{
    Q_OBJECT

private slots:
    void parsesPlainText()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("anotar consumo de energia"));
        QCOMPARE(parsed.entry.kind, EntryKind::Common);
        QCOMPARE(parsed.entry.text, QStringLiteral("anotar consumo de energia"));
        QCOMPARE(parsed.entry.status, EntryStatus::Open);
    }

    void parsesTaskAndCollection()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("• * comprar cabo #radio"));
        QCOMPARE(parsed.entry.kind, EntryKind::Task);
        QVERIFY(parsed.entry.priority);
        QCOMPARE(parsed.entry.collection, QStringLiteral("radio"));
        QCOMPARE(parsed.entry.text, QStringLiteral("comprar cabo"));
    }

    void parsesSchedule()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("• revisar antena >2027-02-15"));
        QCOMPARE(parsed.entry.scheduledDate, QStringLiteral("2027-02-15"));
        QVERIFY(parsed.entry.scheduledMonth.isEmpty());
    }

    void invalidDestinationDoesNotLoseText()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("anotar >2027-99"));
        QCOMPARE(parsed.entry.text, QStringLiteral("anotar >2027-99"));
    }

    void persistsAndReloads()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        {
            EntryRepository repository(directory.filePath(QStringLiteral("test.sqlite")));
            QVERIFY2(repository.isOpen(), qPrintable(repository.errorString()));
            Entry entry = Entry::create(QStringLiteral("linha persistida"));
            QVERIFY2(repository.add(entry), qPrintable(repository.errorString()));
            QCOMPARE(repository.allEntries().size(), 1);
            QCOMPARE(repository.allEntries().first().text, QStringLiteral("linha persistida"));
        }
        {
            EntryRepository repository(directory.filePath(QStringLiteral("test.sqlite")));
            QVERIFY2(repository.isOpen(), qPrintable(repository.errorString()));
            QCOMPARE(repository.allEntries().size(), 1);
            QCOMPARE(repository.allEntries().first().text, QStringLiteral("linha persistida"));
        }
    }
};

QTEST_GUILESS_MAIN(RabiskaTest)
#include "smoke_test.moc"
