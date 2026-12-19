#include "EntryParser.h"
#include "CollectionFavorites.h"
#include "EntryRepository.h"

#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QSet>

class RabiskaTest final : public QObject
{
    Q_OBJECT

private slots:

    void collectionFavoritesToggleAndPersistInOrder()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
        QCoreApplication::setOrganizationName(QStringLiteral("RabiskaTests"));
        QCoreApplication::setApplicationName(QStringLiteral("CollectionFavorites"));
        {
            QSettings settings;
            settings.clear();
            settings.sync();
        }

        {
            CollectionFavorites favorites;
            favorites.toggleFavorite(QStringLiteral("radio"));
            favorites.toggleFavorite(QStringLiteral("Linux"));
            QCOMPARE(favorites.favorites(),
                     QStringList({QStringLiteral("radio"), QStringLiteral("Linux")}));

            favorites.toggleFavorite(QStringLiteral("radio"));
            QCOMPARE(favorites.favorites(), QStringList({QStringLiteral("Linux")}));

            favorites.toggleFavorite(QStringLiteral("radio"));
            QCOMPARE(favorites.favorites(),
                     QStringList({QStringLiteral("Linux"), QStringLiteral("radio")}));
        }
        {
            CollectionFavorites reopened;
            QCOMPARE(reopened.favorites(),
                     QStringList({QStringLiteral("Linux"), QStringLiteral("radio")}));
        }
    }

    void indexPresentationOrdersFavoritesCollectionsAndMonths()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
        QCoreApplication::setOrganizationName(QStringLiteral("RabiskaTests"));
        QCoreApplication::setApplicationName(QStringLiteral("IndexPresentation"));
        {
            QSettings settings;
            settings.clear();
            settings.sync();
        }

        CollectionFavorites favorites;
        favorites.toggleFavorite(QStringLiteral("Radio"));
        favorites.toggleFavorite(QStringLiteral("linux"));
        favorites.toggleFavorite(QStringLiteral("colecao removida"));

        const QVariantList source{
            QVariantMap{{QStringLiteral("type"), QStringLiteral("month")},
                        {QStringLiteral("name"), QStringLiteral("2027-03")},
                        {QStringLiteral("count"), 4}},
            QVariantMap{{QStringLiteral("type"), QStringLiteral("collection")},
                        {QStringLiteral("name"), QStringLiteral("zebra")},
                        {QStringLiteral("count"), 2}},
            QVariantMap{{QStringLiteral("type"), QStringLiteral("collection")},
                        {QStringLiteral("name"), QStringLiteral("radio")},
                        {QStringLiteral("count"), 3}},
            QVariantMap{{QStringLiteral("type"), QStringLiteral("month")},
                        {QStringLiteral("name"), QStringLiteral("2027-01")},
                        {QStringLiteral("count"), 1}},
            QVariantMap{{QStringLiteral("type"), QStringLiteral("collection")},
                        {QStringLiteral("name"), QStringLiteral("Linux")},
                        {QStringLiteral("count"), 5}},
            QVariantMap{{QStringLiteral("type"), QStringLiteral("collection")},
                        {QStringLiteral("name"), QStringLiteral("Alpha")},
                        {QStringLiteral("count"), 6}}
        };

        QVariantList rows = favorites.indexRows(source);
        QStringList labels;
        for (const QVariant &row : rows) {
            const QVariantMap item = row.toMap();
            labels.append(item.value(QStringLiteral("type")).toString() == QStringLiteral("section")
                              ? item.value(QStringLiteral("title")).toString()
                              : item.value(QStringLiteral("name")).toString());
        }
        QCOMPARE(labels, QStringList({QStringLiteral("Favoritos"), QStringLiteral("radio"),
                                      QStringLiteral("Linux"), QStringLiteral("Coleções"),
                                      QStringLiteral("Alpha"), QStringLiteral("zebra"),
                                      QStringLiteral("Meses"), QStringLiteral("2027-01"),
                                      QStringLiteral("2027-03")}));

        for (const QVariant &row : rows) {
            const QVariantMap item = row.toMap();
            QVERIFY(item.contains(QStringLiteral("type")));
            QVERIFY(item.contains(QStringLiteral("title")));
            QVERIFY(item.contains(QStringLiteral("name")));
            QVERIFY(item.contains(QStringLiteral("count")));
            if (item.value(QStringLiteral("type")).toString() == QStringLiteral("section")) {
                QVERIFY(item.value(QStringLiteral("name")).toString().isEmpty());
                QCOMPARE(item.value(QStringLiteral("count")).toInt(), 0);
            }
        }
        QCOMPARE(rows.at(1).toMap().value(QStringLiteral("count")).toInt(), 3);

        favorites.toggleFavorite(QStringLiteral("radio"));
        rows = favorites.indexRows(source);
        labels.clear();
        for (const QVariant &row : rows) {
            const QVariantMap item = row.toMap();
            labels.append(item.value(QStringLiteral("type")).toString() == QStringLiteral("section")
                              ? item.value(QStringLiteral("title")).toString()
                              : item.value(QStringLiteral("name")).toString());
        }
        QCOMPARE(labels, QStringList({QStringLiteral("Favoritos"), QStringLiteral("Linux"),
                                      QStringLiteral("Coleções"), QStringLiteral("Alpha"),
                                      QStringLiteral("radio"), QStringLiteral("zebra"),
                                      QStringLiteral("Meses"), QStringLiteral("2027-01"),
                                      QStringLiteral("2027-03")}));

        favorites.toggleFavorite(QStringLiteral("Linux"));
        rows = favorites.indexRows(source);
        QVERIFY(!rows.isEmpty());
        QCOMPARE(rows.first().toMap().value(QStringLiteral("title")).toString(),
                 QStringLiteral("Coleções"));
    }

    void parsesPlainText()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("anotar consumo de energia"));
        QCOMPARE(parsed.entry.kind, EntryKind::Common);
        QCOMPARE(parsed.entry.text, QStringLiteral("anotar consumo de energia"));
        QCOMPARE(parsed.entry.status, EntryStatus::Open);
    }


    void parsesEventAndInspiredNote()
    {
        const auto event = EntryParser::parse(QStringLiteral("= consulta às 14h"));
        QCOMPARE(event.entry.kind, EntryKind::Event);
        QCOMPARE(event.entry.text, QStringLiteral("consulta às 14h"));

        const auto note = EntryParser::parse(QStringLiteral("~ ! ideia para o projeto"));
        QCOMPARE(note.entry.kind, EntryKind::Note);
        QVERIFY(note.entry.inspiration);
        QCOMPARE(note.entry.text, QStringLiteral("ideia para o projeto"));
    }

    void parsesAsciiTypeMarkers()
    {
        const auto task = EntryParser::parse(QStringLiteral("+ comprar cabo"));
        QCOMPARE(task.entry.kind, EntryKind::Task);
        QCOMPARE(task.entry.text, QStringLiteral("comprar cabo"));
        QVERIFY(!task.entry.priority);
        QVERIFY(task.entry.collection.isEmpty());

        const auto event = EntryParser::parse(QStringLiteral("= consulta às 14h"));
        QCOMPARE(event.entry.kind, EntryKind::Event);
        QCOMPARE(event.entry.text, QStringLiteral("consulta às 14h"));
        QVERIFY(!event.entry.priority);

        const auto note = EntryParser::parse(QStringLiteral("~ ideia para o projeto"));
        QCOMPARE(note.entry.kind, EntryKind::Note);
        QCOMPARE(note.entry.text, QStringLiteral("ideia para o projeto"));
        QVERIFY(!note.entry.priority);
    }

    void parsesPriorityAndCollectionIndependently()
    {
        const auto priority = EntryParser::parse(QStringLiteral("comprar cabo *"));
        QCOMPARE(priority.entry.text, QStringLiteral("comprar cabo"));
        QVERIFY(priority.entry.priority);
        QVERIFY(priority.entry.collection.isEmpty());

        const auto collection = EntryParser::parse(QStringLiteral("anotar leitura #radio"));
        QCOMPARE(collection.entry.text, QStringLiteral("anotar leitura"));
        QVERIFY(!collection.entry.priority);
        QCOMPARE(collection.entry.collection, QStringLiteral("radio"));
    }

    void parsesCollectionOnlyLineWithoutLosingMetadata()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("#linux"));
        QCOMPARE(parsed.entry.collection, QStringLiteral("linux"));
        QCOMPARE(parsed.entry.text, QStringLiteral("#linux"));
        QVERIFY(!parsed.entry.priority);
        QCOMPARE(parsed.entry.kind, EntryKind::Common);
    }

    void parsesCombinedAsciiMarkers()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("+ comprar cabo * #radio"));
        QCOMPARE(parsed.entry.kind, EntryKind::Task);
        QCOMPARE(parsed.entry.text, QStringLiteral("comprar cabo"));
        QVERIFY(parsed.entry.priority);
        QCOMPARE(parsed.entry.collection, QStringLiteral("radio"));
    }

    void markerCharactersInsideWordsRemainText()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("C++ usa operadores e item*"));
        QCOMPARE(parsed.entry.kind, EntryKind::Common);
        QCOMPARE(parsed.entry.text, QStringLiteral("C++ usa operadores e item*"));
        QVERIFY(!parsed.entry.priority);
        QVERIFY(parsed.entry.collection.isEmpty());
    }

    void parsesFirstHashtagAndKeepsFollowingTags()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("revisar #radio #linux depois"));
        QCOMPARE(parsed.entry.collection, QStringLiteral("radio"));
        QCOMPARE(parsed.entry.text, QStringLiteral("revisar #linux depois"));
    }

    void symbolOnlyLinesRemainUnparsed()
    {
        const QString line = QStringLiteral("+ = ~ X * !");
        const auto parsed = EntryParser::parse(line);
        QCOMPARE(parsed.entry.text, line);
        QCOMPARE(parsed.entry.kind, EntryKind::Common);
        QCOMPARE(parsed.entry.status, EntryStatus::Open);
        QVERIFY(!parsed.entry.priority);
        QVERIFY(!parsed.entry.inspiration);
        QVERIFY(parsed.entry.collection.isEmpty());
        QVERIFY(parsed.entry.scheduledDate.isEmpty());
        QVERIFY(parsed.entry.scheduledMonth.isEmpty());
    }

    void statusAndInspirationInsideSentencesRemainLiteral()
    {
        const auto status = EntryParser::parse(QStringLiteral("marcar X no mapa"));
        QCOMPARE(status.entry.status, EntryStatus::Open);
        QCOMPARE(status.entry.text, QStringLiteral("marcar X no mapa"));

        const auto inspiration = EntryParser::parse(QStringLiteral("gritar ! agora"));
        QVERIFY(!inspiration.entry.inspiration);
        QCOMPARE(inspiration.entry.text, QStringLiteral("gritar ! agora"));
    }

    void removesOnlyRecognizedMarkerOccurrences()
    {
        const auto completed = EntryParser::parse(QStringLiteral("X revisar X"));
        QCOMPARE(completed.entry.status, EntryStatus::Done);
        QCOMPARE(completed.entry.text, QStringLiteral("revisar X"));

        const auto inspired = EntryParser::parse(QStringLiteral("! anotar ! no caderno"));
        QVERIFY(inspired.entry.inspiration);
        QCOMPARE(inspired.entry.text, QStringLiteral("anotar ! no caderno"));

        const auto task = EntryParser::parse(QStringLiteral("+ escrever C++"));
        QCOMPARE(task.entry.kind, EntryKind::Task);
        QCOMPARE(task.entry.text, QStringLiteral("escrever C++"));
    }

    void repeatedTypeMarkersRemainLiteral()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("+ + texto"));
        QCOMPARE(parsed.entry.kind, EntryKind::Common);
        QCOMPARE(parsed.entry.text, QStringLiteral("+ + texto"));
    }

    void repeatedPriorityMarkersRemainLiteral()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("* * revisar"));
        QVERIFY(!parsed.entry.priority);
        QCOMPARE(parsed.entry.text, QStringLiteral("* * revisar"));
    }

    void validDestinationWinsOverInvalidDestination()
    {
        const auto parsed = EntryParser::parse(
            QStringLiteral("revisar >2027-02-30 >2027-03-01"));
        QCOMPARE(parsed.entry.scheduledDate, QStringLiteral("2027-03-01"));
        QVERIFY(parsed.entry.scheduledMonth.isEmpty());
        QCOMPARE(parsed.entry.text, QStringLiteral("revisar >2027-02-30"));
    }

    void hashtagBeforePunctuationPreservesPunctuation()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("#radio, revisar"));
        QCOMPARE(parsed.entry.collection, QStringLiteral("radio"));
        QCOMPARE(parsed.entry.text, QStringLiteral(", revisar"));
    }

    void parsesAccentedCollectionNames()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("anotar #rádio"));
        QCOMPARE(parsed.entry.collection, QStringLiteral("rádio"));
        QCOMPARE(parsed.entry.text, QStringLiteral("anotar"));
    }

    void invalidLeapDayDestinationRemainsLiteral()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("anotar >2027-02-30"));
        QVERIFY(parsed.entry.scheduledDate.isEmpty());
        QVERIFY(parsed.entry.scheduledMonth.isEmpty());
        QCOMPARE(parsed.entry.text, QStringLiteral("anotar >2027-02-30"));
    }

    void preservesInternalWhitespace()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("texto   com   espaços"));
        QCOMPARE(parsed.entry.text, QStringLiteral("texto   com   espaços"));
    }

    void completedEntriesRemainVisible()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("completed.sqlite")));
        Entry entry = Entry::create(QStringLiteral("tarefa concluída"));
        entry.kind = EntryKind::Task;
        QVERIFY(repository.add(entry));
        QVERIFY(repository.setStatus(entry.id, EntryStatus::Done));
        const QVariantList today = repository.entriesForDate(QDate::currentDate());
        QCOMPARE(today.size(), 1);
        QCOMPARE(today.first().toMap().value(QStringLiteral("status")).toInt(), static_cast<int>(EntryStatus::Done));
    }

    void discardedEntriesAreConsultable()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("discarded-view.sqlite")));
        Entry entry = Entry::create(QStringLiteral("consulta descartada"));
        QVERIFY(repository.add(entry));
        QVERIFY(repository.setStatus(entry.id, EntryStatus::Discarded));
        QVERIFY(repository.entriesForDate(QDate::currentDate()).isEmpty());
        const QVariantList discarded = repository.entriesForDate(QDate::currentDate(), true);
        QCOMPARE(discarded.size(), 1);
        QCOMPARE(discarded.first().toMap().value(QStringLiteral("status")).toInt(), static_cast<int>(EntryStatus::Discarded));
    }

    void discardedEntriesCanBeUndone()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("discard.sqlite")));
        Entry entry = Entry::create(QStringLiteral("descartar e restaurar"));
        QVERIFY(repository.add(entry));
        QVERIFY(repository.setStatus(entry.id, EntryStatus::Discarded));
        QVERIFY(repository.entriesForDate(QDate::currentDate()).isEmpty());
        QVERIFY(repository.undo());
        QCOMPARE(repository.entriesForDate(QDate::currentDate()).size(), 1);
        QCOMPARE(repository.allEntries().first().status, EntryStatus::Open);
    }

    void storesTwentyIndependentLines()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("twenty.sqlite")));
        for (int i = 0; i < 20; ++i)
            QVERIFY(repository.add(Entry::create(QStringLiteral("linha %1").arg(i + 1))));
        QCOMPARE(repository.allEntries().size(), 20);
    }

    void parsesTaskAndCollection()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("+ * comprar cabo #radio"));
        QCOMPARE(parsed.entry.kind, EntryKind::Task);
        QVERIFY(parsed.entry.priority);
        QCOMPARE(parsed.entry.collection, QStringLiteral("radio"));
        QCOMPARE(parsed.entry.text, QStringLiteral("comprar cabo"));
    }

    void parsesCompletedStatus()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("X + * revisar antena"));
        QCOMPARE(parsed.entry.kind, EntryKind::Task);
        QCOMPARE(parsed.entry.status, EntryStatus::Done);
        QVERIFY(parsed.entry.priority);
        QCOMPARE(parsed.entry.text, QStringLiteral("revisar antena"));
    }

    void conflictingTypesRemainLiteral()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("+ comprar = cabo"));
        QCOMPARE(parsed.entry.kind, EntryKind::Common);
        QCOMPARE(parsed.entry.text, QStringLiteral("+ comprar = cabo"));
    }

    void multipleDestinationsRemainLiteral()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("revisar >2027-02 >2027-03"));
        QVERIFY(parsed.entry.scheduledDate.isEmpty());
        QVERIFY(parsed.entry.scheduledMonth.isEmpty());
        QCOMPARE(parsed.entry.text, QStringLiteral("revisar >2027-02 >2027-03"));
    }

    void parsesExactSchedule()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("+ revisar antena >2027-02-15"));
        QCOMPARE(parsed.entry.scheduledDate, QStringLiteral("2027-02-15"));
        QVERIFY(parsed.entry.scheduledMonth.isEmpty());
    }

    void parsesMonthSchedule()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("evento >2027-02"));
        QCOMPARE(parsed.entry.scheduledMonth, QStringLiteral("2027-02"));
        QVERIFY(parsed.entry.scheduledDate.isEmpty());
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
        const QString path = directory.filePath(QStringLiteral("test.sqlite"));
        const QString id = Entry::create(QStringLiteral("linha persistida")).id;
        {
            EntryRepository repository(path);
            QVERIFY2(repository.isOpen(), qPrintable(repository.errorString()));
            Entry entry = Entry::create(QStringLiteral("linha persistida"));
            entry.id = id;
            QVERIFY2(repository.add(entry), qPrintable(repository.errorString()));
            QCOMPARE(repository.allEntries().size(), 1);
            QCOMPARE(repository.allEntries().first().text, QStringLiteral("linha persistida"));
        }
        {
            EntryRepository repository(path);
            QVERIFY2(repository.isOpen(), qPrintable(repository.errorString()));
            QCOMPARE(repository.allEntries().size(), 1);
            QCOMPARE(repository.allEntries().first().text, QStringLiteral("linha persistida"));
        }
    }

    void overdueOnlyIncludesOpenScheduledTasks()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("overdue.sqlite")));
        QVERIFY(repository.isOpen());

        Entry overdue = Entry::create(QStringLiteral("tarefa vencida"));
        overdue.kind = EntryKind::Task;
        QVERIFY(repository.add(overdue));
        const QString yesterday = QDate::currentDate().addDays(-1).toString(Qt::ISODate);
        QVERIFY(repository.schedule(overdue.id, yesterday, QString()));

        Entry ordinary = Entry::create(QStringLiteral("linha comum"));
        QVERIFY(repository.add(ordinary));
        QVERIFY(repository.schedule(ordinary.id, yesterday, QString()));

        const QVariantList today = repository.entriesForDate(QDate::currentDate());
        QCOMPARE(today.size(), 1);
        QCOMPARE(today.first().toMap().value(QStringLiteral("id")).toString(), overdue.id);
        QVERIFY(today.first().toMap().value(QStringLiteral("overdue")).toBool());
    }

    void undoWithoutSessionActionReportsClearly()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("empty-undo.sqlite")));
        QVERIFY(!repository.undo());
        QCOMPARE(repository.errorString(), QStringLiteral("Nada para desfazer nesta sessão."));
    }

    void undoRestoresSequentialEdits()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("undo.sqlite")));
        QVERIFY(repository.isOpen());
        Entry entry = Entry::create(QStringLiteral("original"));
        QVERIFY(repository.add(entry));

        Entry edited = repository.allEntries().first();
        edited.text = QStringLiteral("editado");
        QVERIFY(repository.update(edited));
        edited = repository.allEntries().first();
        edited.priority = true;
        QVERIFY(repository.update(edited));

        QVERIFY(repository.undo());
        QCOMPARE(repository.allEntries().first().text, QStringLiteral("editado"));
        QVERIFY(!repository.allEntries().first().priority);
        QVERIFY(repository.undo());
        QCOMPARE(repository.allEntries().first().text, QStringLiteral("original"));
    }

    void undoRestoresPreviousSchedule()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("schedule.sqlite")));
        QVERIFY(repository.isOpen());
        Entry entry = Entry::create(QStringLiteral("migrar registro"));
        entry.kind = EntryKind::Task;
        QVERIFY(repository.add(entry));
        QVERIFY(repository.schedule(entry.id, QStringLiteral("2027-02-15"), QString()));
        QCOMPARE(repository.allEntries().first().scheduledDate, QStringLiteral("2027-02-15"));
        QVERIFY(repository.undo());
        QVERIFY(repository.allEntries().first().scheduledDate.isEmpty());
    }

    void exportImportRoundTripIsIdempotent()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString sourcePath = directory.filePath(QStringLiteral("source.sqlite"));
        const QString targetPath = directory.filePath(QStringLiteral("target.sqlite"));
        const QString markdownPath = directory.filePath(QStringLiteral("backup.md"));
        QString id;
        {
            EntryRepository source(sourcePath);
            QVERIFY(source.isOpen());
            Entry entry = Entry::create(QStringLiteral("+ tarefa #radio >2027-02"));
            entry.kind = EntryKind::Task;
            entry.priority = true;
            entry.collection = QStringLiteral("radio");
            entry.scheduledMonth = QStringLiteral("2027-02");
            id = entry.id;
            QVERIFY(source.add(entry));
            QVERIFY(source.schedule(id, QStringLiteral("2027-02-15"), QString()));
            QVERIFY(source.exportMarkdown(markdownPath));
        }
        {
            EntryRepository target(targetPath);
            QVERIFY(target.isOpen());
            QVERIFY2(target.importMarkdown(markdownPath), qPrintable(target.errorString()));
            QCOMPARE(target.allEntries().size(), 1);
            QCOMPARE(target.allEntries().first().id, id);
            QCOMPARE(target.allEntries().first().scheduledDate, QStringLiteral("2027-02-15"));
            const int importedHistoryCount = target.historyCount();
            QVERIFY(importedHistoryCount >= 2);
            QVERIFY2(target.importMarkdown(markdownPath), qPrintable(target.errorString()));
            QCOMPARE(target.allEntries().size(), 1);
            QCOMPARE(target.historyCount(), importedHistoryCount);
        }
    }


    void markdownRoundTripPreservesTextFieldsOrderAndHistory()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString sourcePath = directory.filePath(QStringLiteral("roundtrip-source.sqlite"));
        const QString targetPath = directory.filePath(QStringLiteral("roundtrip-target.sqlite"));
        const QString markdownPath = directory.filePath(QStringLiteral("roundtrip.md"));
        {
            EntryRepository source(sourcePath);
            QVERIFY(source.isOpen());

            Entry first = Entry::create(QStringLiteral("texto inicial\n# History\ntexto intermediário\n# Entries\ntexto final"));
            first.kind = EntryKind::Task;
            first.priority = true;
            first.inspiration = true;
            first.collection = QStringLiteral("radio");
            first.scheduledDate = QStringLiteral("2027-02-14");
            first.createdAt = 1700000000123;
            first.createdLocalDate = QDate(2023, 11, 14);
            first.updatedAt = 1700000000456;
            QVERIFY(source.add(first));
            QVERIFY(source.setStatus(first.id, EntryStatus::Done));

            Entry second = Entry::create(QStringLiteral("nota sem agendamento"));
            second.kind = EntryKind::Note;
            second.collection = QStringLiteral("Linux");
            second.scheduledMonth = QStringLiteral("2028-06");
            second.inspiration = true;
            QVERIFY(source.add(second));

            Entry third = Entry::create(QStringLiteral("evento descartado"));
            third.kind = EntryKind::Event;
            third.status = EntryStatus::Discarded;
            third.priority = true;
            third.scheduledDate = QStringLiteral("2029-01-03");
            QVERIFY(source.add(third));

            QVERIFY(source.exportMarkdown(markdownPath));
        }

        {
            EntryRepository target(targetPath);
            QVERIFY(target.isOpen());
            QVERIFY2(target.importMarkdown(markdownPath), qPrintable(target.errorString()));
            const QList<Entry> imported = target.allEntries();
            QCOMPARE(imported.size(), 3);

            EntryRepository source(sourcePath);
            QVERIFY(source.isOpen());
            const QList<Entry> original = source.allEntries();
            QCOMPARE(original.size(), imported.size());
            for (qsizetype i = 0; i < original.size(); ++i) {
                const Entry &expected = original.at(i);
                const Entry &actual = imported.at(i);
                QCOMPARE(actual.id, expected.id);
                QCOMPARE(actual.text, expected.text);
                QCOMPARE(static_cast<int>(actual.kind), static_cast<int>(expected.kind));
                QCOMPARE(static_cast<int>(actual.status), static_cast<int>(expected.status));
                QCOMPARE(actual.priority, expected.priority);
                QCOMPARE(actual.inspiration, expected.inspiration);
                QCOMPARE(actual.collection, expected.collection);
                QCOMPARE(actual.createdAt, expected.createdAt);
                QCOMPARE(actual.createdLocalDate, expected.createdLocalDate);
                QCOMPARE(actual.updatedAt, expected.updatedAt);
                QCOMPARE(actual.scheduledDate, expected.scheduledDate);
                QCOMPARE(actual.scheduledMonth, expected.scheduledMonth);
                QCOMPARE(actual.sortOrder, expected.sortOrder);
            }

            QCOMPARE(target.historyCount(), source.historyCount());
            const QString historyPath = directory.filePath(QStringLiteral("roundtrip-history.md"));
            QVERIFY2(target.exportMarkdown(historyPath), qPrintable(target.errorString()));
            QFile sourceFile(markdownPath);
            QFile importedFile(historyPath);
            QVERIFY(sourceFile.open(QIODevice::ReadOnly | QIODevice::Text));
            QVERIFY(importedFile.open(QIODevice::ReadOnly | QIODevice::Text));
            const QString sourceMarkdown = QString::fromUtf8(sourceFile.readAll());
            const QString importedMarkdown = QString::fromUtf8(importedFile.readAll());
            const QString sourceHistory = sourceMarkdown.mid(sourceMarkdown.indexOf(QStringLiteral("# History")));
            const QString importedHistory = importedMarkdown.mid(importedMarkdown.indexOf(QStringLiteral("# History")));
            QCOMPARE(importedHistory, sourceHistory);
        }
    }

    void importRejectsBrokenFenceWithoutAnyChanges()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString sourcePath = directory.filePath(QStringLiteral("broken-source.sqlite"));
        const QString targetPath = directory.filePath(QStringLiteral("broken-target.sqlite"));
        const QString markdownPath = directory.filePath(QStringLiteral("broken.md"));
        {
            EntryRepository source(sourcePath);
            QVERIFY(source.add(Entry::create(QStringLiteral("registro válido"))));
            QVERIFY(source.exportMarkdown(markdownPath));
        }

        QFile backup(markdownPath);
        QVERIFY(backup.open(QIODevice::ReadOnly | QIODevice::Text));
        QString contents = QString::fromUtf8(backup.readAll());
        backup.close();
        const qsizetype marker = contents.indexOf(QStringLiteral("<!-- entry -->"));
        QVERIFY(marker >= 0);
        const QString openingFence = QStringLiteral("\n") + QString(3, QLatin1Char(96)) + QStringLiteral("yaml\n");
        const qsizetype openingFencePosition = contents.indexOf(openingFence, marker);
        QVERIFY(openingFencePosition >= 0);
        const QString closingFence = QStringLiteral("\n") + QString(3, QLatin1Char(96)) + QStringLiteral("\n");
        const qsizetype closingFencePosition = contents.indexOf(closingFence, openingFencePosition + openingFence.size());
        QVERIFY(closingFencePosition >= 0);
        contents.remove(closingFencePosition + 1, 3);
        QVERIFY(backup.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
        QCOMPARE(backup.write(contents.toUtf8()), contents.toUtf8().size());
        backup.close();

        EntryRepository target(targetPath);
        QVERIFY(target.add(Entry::create(QStringLiteral("não pode ser removido"))));
        const int previousHistoryCount = target.historyCount();
        QVERIFY(!target.importMarkdown(markdownPath));
        QVERIFY(!target.errorString().isEmpty());
        QCOMPARE(target.allEntries().size(), 1);
        QCOMPARE(target.allEntries().first().text, QStringLiteral("não pode ser removido"));
        QCOMPARE(target.historyCount(), previousHistoryCount);
    }

    void exportReadFailureKeepsExistingBackupIntact()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString databasePath = directory.filePath(QStringLiteral("read-failure.sqlite"));
        const QString backupPath = directory.filePath(QStringLiteral("existing-backup.md"));
        const QByteArray originalBytes("backup anterior intacto\n");
        QFile backup(backupPath);
        QVERIFY(backup.open(QIODevice::WriteOnly));
        QCOMPARE(backup.write(originalBytes), originalBytes.size());
        backup.close();

        EntryRepository repository(databasePath);
        QVERIFY(repository.isOpen());
        QVERIFY(repository.add(Entry::create(QStringLiteral("registro que seria exportado"))));

        const QString connectionName = QStringLiteral("rabiska-test-drop-history");
        {
            QSqlDatabase maintenance = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            maintenance.setDatabaseName(databasePath);
            QVERIFY(maintenance.open());
            {
                QSqlQuery query(maintenance);
                QVERIFY2(query.exec(QStringLiteral("DROP TABLE entry_history")), qPrintable(query.lastError().text()));
            }
            maintenance.close();
        }
        QSqlDatabase::removeDatabase(connectionName);

        QVERIFY(!repository.exportMarkdown(backupPath));
        QVERIFY(!repository.errorString().isEmpty());
        QFile preserved(backupPath);
        QVERIFY(preserved.open(QIODevice::ReadOnly));
        QCOMPARE(preserved.readAll(), originalBytes);
    }

    void exportWriteFailureKeepsExistingBackupIntact()
    {
#ifdef Q_OS_UNIX
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString databasePath = directory.filePath(QStringLiteral("write-failure.sqlite"));
        const QString backupPath = directory.filePath(QStringLiteral("existing-backup.md"));
        const QByteArray originalBytes("backup anterior intacto\n");
        QFile backup(backupPath);
        QVERIFY(backup.open(QIODevice::WriteOnly));
        QCOMPARE(backup.write(originalBytes), originalBytes.size());
        backup.close();

        EntryRepository repository(databasePath);
        QVERIFY(repository.isOpen());
        QVERIFY(repository.add(Entry::create(QStringLiteral("registro para exportar"))));

        const QFile::Permissions originalPermissions = QFile::permissions(directory.path());
        const QFile::Permissions readOnlyPermissions = originalPermissions
            & ~QFile::WriteOwner & ~QFile::WriteGroup & ~QFile::WriteOther;
        QVERIFY(QFile::setPermissions(directory.path(), readOnlyPermissions));
        const bool exported = repository.exportMarkdown(backupPath);
        const bool permissionsRestored = QFile::setPermissions(directory.path(), originalPermissions);

        QFile preserved(backupPath);
        QVERIFY(preserved.open(QIODevice::ReadOnly));
        const QByteArray preservedBytes = preserved.readAll();
        if (exported) {
            preserved.close();
            QVERIFY(QFile::setPermissions(directory.path(), originalPermissions | QFile::WriteOwner));
            QVERIFY(backup.open(QIODevice::WriteOnly | QIODevice::Truncate));
            QCOMPARE(backup.write(originalBytes), originalBytes.size());
            backup.close();
            QSKIP("O usuário de teste pode escrever no diretório mesmo sem permissão explícita.");
        }
        QVERIFY(permissionsRestored);
        QCOMPARE(preservedBytes, originalBytes);
        QVERIFY(!repository.errorString().isEmpty());
#else
        QSKIP("O teste de permissão de diretório é específico de sistemas Unix.");
#endif
    }

    void exportRejectsDatabaseAsDestination()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString databasePath = directory.filePath(QStringLiteral("protected.sqlite"));
        EntryRepository repository(databasePath);
        QVERIFY(repository.isOpen());
        QVERIFY(repository.add(Entry::create(QStringLiteral("banco protegido"))));

        QVERIFY(!repository.exportMarkdown(databasePath));
        QVERIFY(!repository.errorString().isEmpty());
        QCOMPARE(repository.allEntries().size(), 1);
        QCOMPARE(repository.allEntries().first().text, QStringLiteral("banco protegido"));
    }

    void importSortOrderCollisionsRemainIdempotent()
    {
        QTemporaryDir directory;
        const QString sourcePath = directory.filePath(QStringLiteral("source-order.sqlite"));
        const QString targetPath = directory.filePath(QStringLiteral("target-order.sqlite"));
        const QString markdownPath = directory.filePath(QStringLiteral("order.md"));
        {
            EntryRepository source(sourcePath);
            Entry first = Entry::create(QStringLiteral("primeira"));
            Entry second = Entry::create(QStringLiteral("segunda"));
            QVERIFY(source.add(first));
            QVERIFY(source.add(second));
            QVERIFY(source.exportMarkdown(markdownPath));
        }
        {
            EntryRepository target(targetPath);
            Entry existing = Entry::create(QStringLiteral("já existente"));
            QVERIFY(target.add(existing));
            QVERIFY(target.importMarkdown(markdownPath));
            QCOMPARE(target.allEntries().size(), 3);
            const auto imported = target.allEntries();
            QSet<qint64> orders;
            for (const Entry &entry : imported)
                orders.insert(entry.sortOrder);
            QCOMPARE(orders.size(), 3);
            const int historyCount = target.historyCount();
            QVERIFY(target.importMarkdown(markdownPath));
            QCOMPARE(target.allEntries().size(), 3);
            QCOMPARE(target.historyCount(), historyCount);
        }
    }


    void importRejectsUnknownFormatVersionWithoutChanges()
    {
        QTemporaryDir directory;
        const QString sourcePath = directory.filePath(QStringLiteral("version-source.sqlite"));
        const QString targetPath = directory.filePath(QStringLiteral("version-target.sqlite"));
        const QString markdownPath = directory.filePath(QStringLiteral("version.md"));
        {
            EntryRepository source(sourcePath);
            QVERIFY(source.add(Entry::create(QStringLiteral("backup"))));
            QVERIFY(source.exportMarkdown(markdownPath));
        }
        QFile file(markdownPath);
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        QString contents = QString::fromUtf8(file.readAll());
        file.close();
        contents.replace(QStringLiteral("format_version: 1"), QStringLiteral("format_version: 2"));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
        QCOMPARE(file.write(contents.toUtf8()), contents.toUtf8().size());
        file.close();

        EntryRepository target(targetPath);
        QVERIFY(target.add(Entry::create(QStringLiteral("preservar"))));
        const int beforeCount = target.historyCount();
        QVERIFY(!target.importMarkdown(markdownPath));
        QCOMPARE(target.allEntries().size(), 1);
        QCOMPARE(target.allEntries().first().text, QStringLiteral("preservar"));
        QCOMPARE(target.historyCount(), beforeCount);
    }

    void importConflictDoesNotPartiallyWrite()
    {
        QTemporaryDir directory;
        const QString sourcePath = directory.filePath(QStringLiteral("source.sqlite"));
        const QString targetPath = directory.filePath(QStringLiteral("target.sqlite"));
        const QString markdownPath = directory.filePath(QStringLiteral("backup.md"));
        QString sharedId;
        {
            EntryRepository source(sourcePath);
            Entry entry = Entry::create(QStringLiteral("versao original"));
            sharedId = entry.id;
            QVERIFY(source.add(entry));
            QVERIFY(source.exportMarkdown(markdownPath));
        }
        {
            EntryRepository target(targetPath);
            Entry conflict = Entry::create(QStringLiteral("versao diferente"));
            conflict.id = sharedId;
            QVERIFY(target.add(conflict));
            QCOMPARE(target.allEntries().size(), 1);
            QVERIFY(!target.importMarkdown(markdownPath));
            QCOMPARE(target.allEntries().size(), 1);
            QCOMPARE(target.allEntries().first().text, QStringLiteral("versao diferente"));
        }
    }

    void monthlyViewUsesActiveLocation()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("monthly.sqlite")));
        Entry local = Entry::create(QStringLiteral("capturado neste mês"));
        QVERIFY(repository.add(local));

        Entry moved = Entry::create(QStringLiteral("destinado a outro mês"));
        const QString targetMonth = QDate::currentDate().addMonths(2).toString(QStringLiteral("yyyy-MM"));
        moved.scheduledMonth = targetMonth;
        QVERIFY(repository.add(moved));

        const QVariantList current = repository.entriesForMonth(QDate::currentDate());
        QCOMPARE(current.size(), 1);
        QCOMPARE(current.first().toMap().value(QStringLiteral("id")).toString(), local.id);

        const QDate targetDate = QDate::fromString(targetMonth + QStringLiteral("-01"), Qt::ISODate);
        const QVariantList futureMonth = repository.entriesForMonth(targetDate);
        QCOMPARE(futureMonth.size(), 1);
        QCOMPARE(futureMonth.first().toMap().value(QStringLiteral("id")).toString(), moved.id);
    }

    void monthOnlyScheduleHasNoCalendarDay()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("month-only-calendar.sqlite")));
        Entry entry = Entry::create(QStringLiteral("sem dia definido"));
        entry.scheduledMonth = QDate::currentDate().toString(QStringLiteral("yyyy-MM"));
        QVERIFY(repository.add(entry));

        const QVariantList entries = repository.entriesForMonth(QDate::currentDate());
        QCOMPARE(entries.size(), 1);
        const QVariantMap item = entries.first().toMap();
        QVERIFY(item.value(QStringLiteral("calendar_date")).toString().isEmpty());
        QCOMPARE(item.value(QStringLiteral("active_date")).toString(),
                 QDate::currentDate().toString(QStringLiteral("yyyy-MM")) + QStringLiteral("-01"));
    }

    void futureViewOnlyIncludesLaterMonths()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("future.sqlite")));
        Entry tomorrow = Entry::create(QStringLiteral("amanhã"));
        tomorrow.scheduledDate = QDate::currentDate().addDays(1).toString(Qt::ISODate);
        QVERIFY(repository.add(tomorrow));

        Entry nextMonth = Entry::create(QStringLiteral("mês seguinte"));
        nextMonth.scheduledMonth = QDate::currentDate().addMonths(1).toString(QStringLiteral("yyyy-MM"));
        QVERIFY(repository.add(nextMonth));

        const QVariantList future = repository.futureEntries(QDate::currentDate());
        QCOMPARE(future.size(), 1);
        QCOMPARE(future.first().toMap().value(QStringLiteral("id")).toString(), nextMonth.id);
    }

    void indexListsMonthsAndCollections()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("index.sqlite")));
        Entry entry = Entry::create(QStringLiteral("antena"));
        entry.collection = QStringLiteral("radio");
        QVERIFY(repository.add(entry));

        const QVariantList items = repository.indexItems();
        QCOMPARE(items.size(), 2);
        bool foundMonth = false;
        bool foundCollection = false;
        for (const QVariant &value : items) {
            const QVariantMap item = value.toMap();
            foundMonth |= item.value(QStringLiteral("type")).toString() == QStringLiteral("month")
                && item.value(QStringLiteral("name")).toString() == QDate::currentDate().toString(QStringLiteral("yyyy-MM"));
            foundCollection |= item.value(QStringLiteral("type")).toString() == QStringLiteral("collection")
                && item.value(QStringLiteral("name")).toString() == QStringLiteral("radio");
        }
        QVERIFY(foundMonth);
        QVERIFY(foundCollection);
    }

    void searchMatchesTextAndCollection()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("search.sqlite")));
        Entry textMatch = Entry::create(QStringLiteral("configurar antena"));
        QVERIFY(repository.add(textMatch));
        Entry collectionMatch = Entry::create(QStringLiteral("anotar leitura"));
        collectionMatch.collection = QStringLiteral("Radio");
        QVERIFY(repository.add(collectionMatch));
        Entry discarded = Entry::create(QStringLiteral("antena descartada"));
        QVERIFY(repository.add(discarded));
        QVERIFY(repository.setStatus(discarded.id, EntryStatus::Discarded));

        const QVariantList textResults = repository.searchEntries(QStringLiteral("ANTENA"));
        QCOMPARE(textResults.size(), 1);
        QCOMPARE(textResults.first().toMap().value(QStringLiteral("id")).toString(), textMatch.id);

        const QVariantList collectionResults = repository.searchEntries(QStringLiteral("radio"));
        QCOMPARE(collectionResults.size(), 1);
        QCOMPARE(collectionResults.first().toMap().value(QStringLiteral("id")).toString(), collectionMatch.id);
    }

    void collectionQueryIsExactAndCaseInsensitive()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("collection.sqlite")));
        Entry first = Entry::create(QStringLiteral("primeira"));
        first.collection = QStringLiteral("Radio");
        QVERIFY(repository.add(first));
        Entry second = Entry::create(QStringLiteral("segunda"));
        second.collection = QStringLiteral("Radioamador");
        QVERIFY(repository.add(second));

        const QVariantList results = repository.entriesForCollection(QStringLiteral("radio"));
        QCOMPARE(results.size(), 1);
        QCOMPARE(results.first().toMap().value(QStringLiteral("id")).toString(), first.id);
    }


    void indexCollectionsMergeCaseInsensitive()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("index-case.sqlite")));
        Entry upper = Entry::create(QStringLiteral("primeira"));
        upper.collection = QStringLiteral("Radio");
        QVERIFY(repository.add(upper));
        Entry lower = Entry::create(QStringLiteral("segunda"));
        lower.collection = QStringLiteral("radio");
        QVERIFY(repository.add(lower));

        int collectionItems = 0;
        for (const QVariant &value : repository.indexItems()) {
            const QVariantMap item = value.toMap();
            if (item.value(QStringLiteral("type")).toString() == QStringLiteral("collection")) {
                ++collectionItems;
                QCOMPARE(item.value(QStringLiteral("count")).toInt(), 2);
                QVERIFY(item.value(QStringLiteral("name")).toString().compare(QStringLiteral("Radio"), Qt::CaseInsensitive) == 0);
            }
        }
        QCOMPARE(collectionItems, 1);
    }

    void migrationGhostAppearsAtOriginAndUndoRemovesIt()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("migration-ghost.sqlite")));
        Entry entry = Entry::create(QStringLiteral("registro migrado"));
        const QString id = entry.id;
        const QDate origin = entry.createdLocalDate;
        QVERIFY(repository.add(entry));

        const QString destination = origin.addMonths(2).toString(QStringLiteral("yyyy-MM"));
        QVERIFY(repository.schedule(id, QString(), destination));

        const QVariantList ghosts = repository.migrationGhostsForMonth(origin);
        QCOMPARE(ghosts.size(), 1);
        QCOMPARE(ghosts.first().toMap().value(QStringLiteral("id")).toString(), id);
        QVERIFY(ghosts.first().toMap().value(QStringLiteral("is_ghost")).toBool());

        QVERIFY(repository.undo());
        QVERIFY(repository.migrationGhostsForMonth(origin).isEmpty());
    }

    void futureEntriesAreChronological()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("future-order.sqlite")));
        const QDate base = QDate::currentDate().addMonths(2);
        Entry later = Entry::create(QStringLiteral("mais tarde"));
        later.scheduledDate = base.addDays(18).toString(Qt::ISODate);
        QVERIFY(repository.add(later));
        Entry earlier = Entry::create(QStringLiteral("mais cedo"));
        earlier.scheduledDate = base.addDays(3).toString(Qt::ISODate);
        QVERIFY(repository.add(earlier));

        const QVariantList entries = repository.futureEntries(QDate::currentDate());
        QCOMPARE(entries.size(), 2);
        QCOMPARE(entries.at(0).toMap().value(QStringLiteral("id")).toString(), earlier.id);
        QCOMPARE(entries.at(1).toMap().value(QStringLiteral("id")).toString(), later.id);
    }

    void monthlyEntriesAreChronological()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("monthly-order.sqlite")));
        const QDate currentMonth = QDate::currentDate().addMonths(1);
        const QDate monthStart(currentMonth.year(), currentMonth.month(), 1);
        Entry later = Entry::create(QStringLiteral("mais tarde"));
        later.scheduledDate = monthStart.addDays(19).toString(Qt::ISODate);
        QVERIFY(repository.add(later));
        Entry earlier = Entry::create(QStringLiteral("mais cedo"));
        earlier.scheduledDate = monthStart.addDays(4).toString(Qt::ISODate);
        QVERIFY(repository.add(earlier));

        const QVariantList entries = repository.entriesForMonth(monthStart);
        QCOMPARE(entries.size(), 2);
        QCOMPARE(entries.at(0).toMap().value(QStringLiteral("id")).toString(), earlier.id);
        QCOMPARE(entries.at(1).toMap().value(QStringLiteral("id")).toString(), later.id);
    }

};

QTEST_GUILESS_MAIN(RabiskaTest)
#include "smoke_test.moc"
