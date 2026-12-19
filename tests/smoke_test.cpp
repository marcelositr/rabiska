// SPDX-License-Identifier: GPL-3.0-or-later
#include "EntryParser.h"
#include "CollectionFavorites.h"
#include "EntryRepository.h"
#include "CaptureController.h"

#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QSet>
#include <QJsonDocument>
#include <QJsonObject>
#include <atomic>
#include <thread>
#include <chrono>
#include <QElapsedTimer>
#include <QDateTime>
#include <QSignalSpy>
#include <QLocale>

namespace {
const QDate kFixedToday(2027, 3, 15);

QString createLegacyDatabase(const QString &path, const QString &text)
{
    const QString connectionName = QStringLiteral("rabiska-legacy-%1")
        .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    QString error;
    {
        QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        database.setDatabaseName(path);
        if (!database.open()) {
            error = database.lastError().text();
        } else {
            QSqlQuery query(database);
            const QStringList statements{
                QStringLiteral("CREATE TABLE entries ("
                    "id TEXT PRIMARY KEY, text TEXT NOT NULL, "
                    "kind INTEGER NOT NULL DEFAULT 0 CHECK(kind BETWEEN 0 AND 3), "
                    "status INTEGER NOT NULL DEFAULT 0 CHECK(status BETWEEN 0 AND 2), "
                    "priority INTEGER NOT NULL DEFAULT 0, inspiration INTEGER NOT NULL DEFAULT 0, "
                    "created_at INTEGER NOT NULL, created_local_date TEXT NOT NULL, "
                    "updated_at INTEGER NOT NULL, scheduled_date TEXT, scheduled_month TEXT, "
                    "collection TEXT, sort_order INTEGER NOT NULL UNIQUE, "
                    "CHECK(scheduled_date IS NULL OR scheduled_month IS NULL))"),
                QStringLiteral("CREATE TABLE entry_history ("
                    "id TEXT PRIMARY KEY, entry_id TEXT NOT NULL REFERENCES entries(id), "
                    "action TEXT NOT NULL, before_json TEXT, after_json TEXT, occurred_at INTEGER NOT NULL)")
            };
            for (const QString &sql : statements) {
                if (!query.exec(sql)) {
                    error = query.lastError().text();
                    break;
                }
            }
            if (error.isEmpty()) {
                const QString entryId = QStringLiteral("11111111-1111-4111-8111-111111111111");
                const QDate date(2026, 12, 19);
                const QJsonObject snapshot{
                    {QStringLiteral("id"), entryId},
                    {QStringLiteral("text"), text},
                    {QStringLiteral("kind"), 1},
                    {QStringLiteral("status"), 0},
                    {QStringLiteral("priority"), true},
                    {QStringLiteral("inspiration"), false},
                    {QStringLiteral("created_at"), 1766100000000LL},
                    {QStringLiteral("created_local_date"), date.toString(Qt::ISODate)},
                    {QStringLiteral("updated_at"), 1766100000000LL},
                    {QStringLiteral("scheduled_date"), QJsonValue(QJsonValue::Null)},
                    {QStringLiteral("scheduled_month"), QJsonValue(QJsonValue::Null)},
                    {QStringLiteral("collection"), QStringLiteral("radio")},
                    {QStringLiteral("sort_order"), 1}
                };
                QSqlQuery insert(database);
                insert.prepare(QStringLiteral(
                    "INSERT INTO entries(id,text,kind,status,priority,inspiration,created_at,"
                    "created_local_date,updated_at,scheduled_date,scheduled_month,collection,sort_order) "
                    "VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?)"));
                insert.addBindValue(entryId);
                insert.addBindValue(text);
                insert.addBindValue(1);
                insert.addBindValue(0);
                insert.addBindValue(1);
                insert.addBindValue(0);
                insert.addBindValue(1766100000000LL);
                insert.addBindValue(date.toString(Qt::ISODate));
                insert.addBindValue(1766100000000LL);
                insert.addBindValue(QVariant());
                insert.addBindValue(QVariant());
                insert.addBindValue(QStringLiteral("radio"));
                insert.addBindValue(1);
                if (!insert.exec()) {
                    error = insert.lastError().text();
                } else {
                    QSqlQuery history(database);
                    history.prepare(QStringLiteral(
                        "INSERT INTO entry_history(id,entry_id,action,before_json,after_json,occurred_at) "
                        "VALUES(?,?,?,NULL,?,?)"));
                    history.addBindValue(QStringLiteral("22222222-2222-4222-8222-222222222222"));
                    history.addBindValue(entryId);
                    history.addBindValue(QStringLiteral("created"));
                    history.addBindValue(QString::fromUtf8(
                        QJsonDocument(snapshot).toJson(QJsonDocument::Compact)));
                    history.addBindValue(1766100000000LL);
                    if (!history.exec())
                        error = history.lastError().text();
                }
            }
        }
        database.close();
    }
    QSqlDatabase::removeDatabase(connectionName);
    return error;
}
}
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
        const auto parsed = EntryParser::parse(QStringLiteral("anotar consumo de energia"), kFixedToday);
        QCOMPARE(parsed.entry.kind, EntryKind::Common);
        QCOMPARE(parsed.entry.text, QStringLiteral("anotar consumo de energia"));
        QCOMPARE(parsed.entry.status, EntryStatus::Open);
    }


    void parsesEventAndInspiredNote()
    {
        const auto event = EntryParser::parse(QStringLiteral("= consulta às 14h"), kFixedToday);
        QCOMPARE(event.entry.kind, EntryKind::Event);
        QCOMPARE(event.entry.text, QStringLiteral("consulta às 14h"));

        const auto note = EntryParser::parse(QStringLiteral("~ ! ideia para o projeto"), kFixedToday);
        QCOMPARE(note.entry.kind, EntryKind::Note);
        QVERIFY(note.entry.inspiration);
        QCOMPARE(note.entry.text, QStringLiteral("ideia para o projeto"));
    }

    void parsesAsciiTypeMarkers()
    {
        const auto task = EntryParser::parse(QStringLiteral("+ comprar cabo"), kFixedToday);
        QCOMPARE(task.entry.kind, EntryKind::Task);
        QCOMPARE(task.entry.text, QStringLiteral("comprar cabo"));
        QVERIFY(!task.entry.priority);
        QVERIFY(task.entry.collection.isEmpty());

        const auto event = EntryParser::parse(QStringLiteral("= consulta às 14h"), kFixedToday);
        QCOMPARE(event.entry.kind, EntryKind::Event);
        QCOMPARE(event.entry.text, QStringLiteral("consulta às 14h"));
        QVERIFY(!event.entry.priority);

        const auto note = EntryParser::parse(QStringLiteral("~ ideia para o projeto"), kFixedToday);
        QCOMPARE(note.entry.kind, EntryKind::Note);
        QCOMPARE(note.entry.text, QStringLiteral("ideia para o projeto"));
        QVERIFY(!note.entry.priority);
    }

    void parsesPriorityAndCollectionIndependently()
    {
        const auto priority = EntryParser::parse(QStringLiteral("comprar cabo *"), kFixedToday);
        QCOMPARE(priority.entry.text, QStringLiteral("comprar cabo"));
        QVERIFY(priority.entry.priority);
        QVERIFY(priority.entry.collection.isEmpty());

        const auto collection = EntryParser::parse(QStringLiteral("anotar leitura #radio"), kFixedToday);
        QCOMPARE(collection.entry.text, QStringLiteral("anotar leitura"));
        QVERIFY(!collection.entry.priority);
        QCOMPARE(collection.entry.collection, QStringLiteral("radio"));
    }

    void parsesCollectionOnlyLineWithoutLosingMetadata()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("#linux"), kFixedToday);
        QCOMPARE(parsed.entry.collection, QStringLiteral("linux"));
        QCOMPARE(parsed.entry.text, QStringLiteral("#linux"));
        QVERIFY(!parsed.entry.priority);
        QCOMPARE(parsed.entry.kind, EntryKind::Common);
    }

    void parsesCombinedAsciiMarkers()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("+ comprar cabo * #radio"), kFixedToday);
        QCOMPARE(parsed.entry.kind, EntryKind::Task);
        QCOMPARE(parsed.entry.text, QStringLiteral("comprar cabo"));
        QVERIFY(parsed.entry.priority);
        QCOMPARE(parsed.entry.collection, QStringLiteral("radio"));
    }

    void markerCharactersInsideWordsRemainText()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("C++ usa operadores e item*"), kFixedToday);
        QCOMPARE(parsed.entry.kind, EntryKind::Common);
        QCOMPARE(parsed.entry.text, QStringLiteral("C++ usa operadores e item*"));
        QVERIFY(!parsed.entry.priority);
        QVERIFY(parsed.entry.collection.isEmpty());
    }

    void parsesFirstHashtagAndKeepsFollowingTags()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("revisar #radio #linux depois"), kFixedToday);
        QCOMPARE(parsed.entry.collection, QStringLiteral("radio"));
        QCOMPARE(parsed.entry.text, QStringLiteral("revisar #linux depois"));
    }

    void symbolOnlyLinesRemainUnparsed()
    {
        const QString line = QStringLiteral("+ = ~ X * !");
        const auto parsed = EntryParser::parse(line, kFixedToday);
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
        const auto status = EntryParser::parse(QStringLiteral("marcar X no mapa"), kFixedToday);
        QCOMPARE(status.entry.status, EntryStatus::Open);
        QCOMPARE(status.entry.text, QStringLiteral("marcar X no mapa"));

        const auto inspiration = EntryParser::parse(QStringLiteral("gritar ! agora"), kFixedToday);
        QVERIFY(!inspiration.entry.inspiration);
        QCOMPARE(inspiration.entry.text, QStringLiteral("gritar ! agora"));
    }

    void removesOnlyRecognizedMarkerOccurrences()
    {
        const auto completed = EntryParser::parse(QStringLiteral("X revisar X"), kFixedToday);
        QCOMPARE(completed.entry.status, EntryStatus::Done);
        QCOMPARE(completed.entry.text, QStringLiteral("revisar X"));

        const auto inspired = EntryParser::parse(QStringLiteral("! anotar ! no caderno"), kFixedToday);
        QVERIFY(inspired.entry.inspiration);
        QCOMPARE(inspired.entry.text, QStringLiteral("anotar ! no caderno"));

        const auto task = EntryParser::parse(QStringLiteral("+ escrever C++"), kFixedToday);
        QCOMPARE(task.entry.kind, EntryKind::Task);
        QCOMPARE(task.entry.text, QStringLiteral("escrever C++"));
    }

    void repeatedTypeMarkersRemainLiteral()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("+ + texto"), kFixedToday);
        QCOMPARE(parsed.entry.kind, EntryKind::Common);
        QCOMPARE(parsed.entry.text, QStringLiteral("+ + texto"));
    }

    void repeatedPriorityMarkersRemainLiteral()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("* * revisar"), kFixedToday);
        QVERIFY(!parsed.entry.priority);
        QCOMPARE(parsed.entry.text, QStringLiteral("* * revisar"));
    }

    void parserUsesInjectedCreationDate()
    {
        const QDate injectedDate(2027, 12, 31);
        const ParsedEntry parsed = EntryParser::parse(
            QStringLiteral("linha com data fixa"), injectedDate);
        QCOMPARE(parsed.entry.createdLocalDate, injectedDate);
    }

    void validDestinationWinsOverInvalidDestination()
    {
        const auto parsed = EntryParser::parse(
            QStringLiteral("revisar >2027-02-30 >2027-03-01"), kFixedToday);
        QCOMPARE(parsed.entry.scheduledDate, QStringLiteral("2027-03-01"));
        QVERIFY(parsed.entry.scheduledMonth.isEmpty());
        QCOMPARE(parsed.entry.text, QStringLiteral("revisar >2027-02-30"));
    }

    void hashtagBeforePunctuationPreservesPunctuation()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("#radio, revisar"), kFixedToday);
        QCOMPARE(parsed.entry.collection, QStringLiteral("radio"));
        QCOMPARE(parsed.entry.text, QStringLiteral(", revisar"));
    }

    void parsesAccentedCollectionNames()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("anotar #rádio"), kFixedToday);
        QCOMPARE(parsed.entry.collection, QStringLiteral("rádio"));
        QCOMPARE(parsed.entry.text, QStringLiteral("anotar"));
    }

    void invalidLeapDayDestinationRemainsLiteral()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("anotar >2027-02-30"), kFixedToday);
        QVERIFY(parsed.entry.scheduledDate.isEmpty());
        QVERIFY(parsed.entry.scheduledMonth.isEmpty());
        QCOMPARE(parsed.entry.text, QStringLiteral("anotar >2027-02-30"));
    }

    void newDatabaseUsesCurrentSchemaVersion()
    {
        QTemporaryDir directory;
        const QString path = directory.filePath(QStringLiteral("schema-new.sqlite"));
        {
            EntryRepository repository(path);
            QVERIFY2(repository.isOpen(), qPrintable(repository.errorString()));
            QVERIFY(repository.add(Entry::create(QStringLiteral("schema atual"), kFixedToday)));
        }
        const QString connectionName = QStringLiteral("rabiska-check-version-new");
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(path);
            QVERIFY(database.open());
            QSqlQuery query(database);
            QVERIFY(query.exec(QStringLiteral("PRAGMA user_version")));
            QVERIFY(query.next());
            QCOMPARE(query.value(0).toInt(), 1);
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);
    }

    void legacyVersionZeroMigratesEntriesAndHistory()
    {
        QTemporaryDir directory;
        const QString path = directory.filePath(QStringLiteral("legacy-valid.sqlite"));
        QCOMPARE(createLegacyDatabase(path, QStringLiteral("registro legado com histórico")), QString());
        EntryRepository repository(path);
        QVERIFY2(repository.isOpen(), qPrintable(repository.errorString()));
        const QList<Entry> entries = repository.allEntries();
        QCOMPARE(entries.size(), 1);
        QCOMPARE(entries.first().id, QStringLiteral("11111111-1111-4111-8111-111111111111"));
        QCOMPARE(entries.first().text, QStringLiteral("registro legado com histórico"));
        QCOMPARE(entries.first().collection, QStringLiteral("radio"));
        QCOMPARE(entries.first().sortOrder, qint64(1));
        QCOMPARE(repository.historyCount(), 1);

        const QString connectionName = QStringLiteral("rabiska-check-version-legacy");
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(path);
            QVERIFY(database.open());
            QSqlQuery query(database);
            QVERIFY(query.exec(QStringLiteral("PRAGMA user_version")));
            QVERIFY(query.next());
            QCOMPARE(query.value(0).toInt(), 1);
            QVERIFY(query.exec(QStringLiteral("PRAGMA foreign_key_check")));
            QVERIFY(!query.next());
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);
    }

    void futureSchemaVersionIsRejectedWithoutMutation()
    {
        QTemporaryDir directory;
        const QString path = directory.filePath(QStringLiteral("future-version.sqlite"));
        {
            EntryRepository repository(path);
            QVERIFY(repository.isOpen());
            QVERIFY(repository.add(Entry::create(QStringLiteral("não tocar"), kFixedToday)));
        }
        const QString connectionName = QStringLiteral("rabiska-set-future-version");
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(path);
            QVERIFY(database.open());
            QSqlQuery query(database);
            QVERIFY(query.exec(QStringLiteral("PRAGMA user_version=77")));
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);
        {
            EntryRepository unsupported(path);
            QVERIFY(!unsupported.isOpen());
            QVERIFY(unsupported.errorString().contains(QStringLiteral("mais novo")));
        }
        const QString verifyName = QStringLiteral("rabiska-verify-future-version");
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), verifyName);
            database.setDatabaseName(path);
            QVERIFY(database.open());
            QSqlQuery query(database);
            QVERIFY(query.exec(QStringLiteral("PRAGMA user_version")));
            QVERIFY(query.next());
            QCOMPARE(query.value(0).toInt(), 77);
            QVERIFY(query.exec(QStringLiteral("SELECT text FROM entries")));
            QVERIFY(query.next());
            QCOMPARE(query.value(0).toString(), QStringLiteral("não tocar"));
            database.close();
        }
        QSqlDatabase::removeDatabase(verifyName);
    }

    void failedLegacyMigrationRollsBackAndKeepsOriginalDatabase()
    {
        QTemporaryDir directory;
        const QString path = directory.filePath(QStringLiteral("legacy-invalid.sqlite"));
        QCOMPARE(createLegacyDatabase(path, QStringLiteral("")), QString());
        {
            EntryRepository repository(path);
            QVERIFY(!repository.isOpen());
            QVERIFY(repository.errorString().contains(QStringLiteral("11111111-1111-4111-8111-111111111111")));
            QVERIFY(repository.errorString().contains(QStringLiteral("text não vazio")));
        }
        const QString connectionName = QStringLiteral("rabiska-check-legacy-rollback");
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(path);
            QVERIFY(database.open());
            QSqlQuery query(database);
            QVERIFY(query.exec(QStringLiteral("PRAGMA user_version")));
            QVERIFY(query.next());
            QCOMPARE(query.value(0).toInt(), 0);
            QVERIFY(query.exec(QStringLiteral("SELECT text FROM entries WHERE id='11111111-1111-4111-8111-111111111111'")));
            QVERIFY(query.next());
            QVERIFY(query.value(0).toString().isEmpty());
            QVERIFY(query.exec(QStringLiteral(
                "SELECT 1 FROM sqlite_master WHERE type='table' AND name='entries_new'")));
            QVERIFY(!query.next());
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);
    }

    void schemaConstraintsRejectInvalidValues()
    {
        QTemporaryDir directory;
        const QString path = directory.filePath(QStringLiteral("constraints.sqlite"));
        EntryRepository repository(path);
        QVERIFY2(repository.isOpen(), qPrintable(repository.errorString()));
        const QString connectionName = QStringLiteral("rabiska-constraint-probes");
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(path);
            QVERIFY(database.open());
            auto rejected = [&](const QString &text, const QString &createdDate,
                                int priority, int inspiration,
                                const QString &scheduledDate, const QString &scheduledMonth,
                                qint64 order) {
                QSqlQuery query(database);
                query.prepare(QStringLiteral(
                    "INSERT INTO entries(id,text,kind,status,priority,inspiration,created_at,"
                    "created_local_date,updated_at,scheduled_date,scheduled_month,collection,sort_order) "
                    "VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?)"));
                query.addBindValue(QUuid::createUuid().toString(QUuid::WithoutBraces));
                query.addBindValue(text);
                query.addBindValue(0);
                query.addBindValue(0);
                query.addBindValue(priority);
                query.addBindValue(inspiration);
                query.addBindValue(1766100000000LL);
                query.addBindValue(createdDate);
                query.addBindValue(1766100000000LL);
                query.addBindValue(scheduledDate.isEmpty() ? QVariant() : QVariant(scheduledDate));
                query.addBindValue(scheduledMonth.isEmpty() ? QVariant() : QVariant(scheduledMonth));
                query.addBindValue(QVariant());
                query.addBindValue(order);
                return !query.exec();
            };
            const QString validDate = QStringLiteral("2026-12-19");
            QVERIFY(rejected(QString(), validDate, 0, 0, QString(), QString(), 10));
            QVERIFY(rejected(QStringLiteral("data inválida"), QStringLiteral("2027-02-30"),
                             0, 0, QString(), QString(), 11));
            QVERIFY(rejected(QStringLiteral("destino inválido"), validDate, 0, 0,
                             QStringLiteral("2027-02-30"), QString(), 12));
            QVERIFY(rejected(QStringLiteral("mês inválido"), validDate, 0, 0,
                             QString(), QStringLiteral("2027-13"), 13));
            QVERIFY(rejected(QStringLiteral("prioridade inválida"), validDate, 2, 0,
                             QString(), QString(), 14));
            QVERIFY(rejected(QStringLiteral("inspiração inválida"), validDate, 0, -1,
                             QString(), QString(), 15));
            QVERIFY(rejected(QStringLiteral("ordem inválida"), validDate, 0, 0,
                             QString(), QString(), 0));
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);
        QVERIFY(repository.allEntries().isEmpty());
    }

    void concurrentCapturesSerializeAndKeepUniqueSortOrders()
    {
        QTemporaryDir directory;
        const QString path = directory.filePath(QStringLiteral("concurrent-captures.sqlite"));
        {
            EntryRepository initial(path);
            QVERIFY2(initial.isOpen(), qPrintable(initial.errorString()));
        }
        std::atomic<int> ready{0};
        std::atomic<int> failures{0};
        std::atomic<int> successes{0};
        std::atomic<bool> start{false};
        auto worker = [&](int workerNumber) {
            EntryRepository repository(path);
            if (!repository.isOpen()) {
                failures.fetch_add(1);
                ready.fetch_add(1);
                return;
            }
            ready.fetch_add(1);
            while (!start.load())
                std::this_thread::yield();
            for (int i = 0; i < 12; ++i) {
                const QString text = QStringLiteral("instância %1 registro %2")
                    .arg(workerNumber).arg(i);
                if (repository.add(Entry::create(text, kFixedToday)))
                    successes.fetch_add(1);
                else
                    failures.fetch_add(1);
            }
        };
        std::thread first(worker, 1);
        std::thread second(worker, 2);
        while (ready.load() < 2)
            std::this_thread::yield();
        start.store(true);
        first.join();
        second.join();
        QCOMPARE(failures.load(), 0);
        QCOMPARE(successes.load(), 24);

        EntryRepository verify(path);
        QVERIFY2(verify.isOpen(), qPrintable(verify.errorString()));
        const QList<Entry> entries = verify.allEntries();
        QCOMPARE(entries.size(), 24);
        QSet<qint64> orders;
        for (const Entry &entry : entries)
            orders.insert(entry.sortOrder);
        QCOMPARE(orders.size(), 24);
        QCOMPARE(verify.historyCount(), 24);
    }

    void completionToggleReadsAndWritesAtomicallyAcrossInstances()
    {
        QTemporaryDir directory;
        const QString path = directory.filePath(QStringLiteral("completion-toggle.sqlite"));
        EntryRepository first(path);
        QVERIFY2(first.isOpen(), qPrintable(first.errorString()));
        Entry entry = Entry::create(QStringLiteral("alternar conclusão"), kFixedToday);
        QVERIFY(first.add(entry));

        EntryRepository second(path);
        QVERIFY2(second.isOpen(), qPrintable(second.errorString()));

        QVERIFY2(first.toggleCompletion(entry.id), qPrintable(first.errorString()));
        QVERIFY2(second.toggleCompletion(entry.id), qPrintable(second.errorString()));
        QCOMPARE(first.allEntries().first().status, EntryStatus::Open);
        QCOMPARE(first.historyCount(), 3);
        QVERIFY(!first.undo());
        QVERIFY(first.errorString().contains(QStringLiteral("Desfazer recusado")));
        QCOMPARE(first.allEntries().first().status, EntryStatus::Open);

        QVERIFY2(second.undo(), qPrintable(second.errorString()));
        QCOMPARE(first.allEntries().first().status, EntryStatus::Done);
        QVERIFY2(first.undo(), qPrintable(first.errorString()));
        QCOMPARE(first.allEntries().first().status, EntryStatus::Open);
        QCOMPARE(first.historyCount(), 5);
    }

    void concurrentStaleEditIsRejectedAndHistoryBeforeIsCoherent()
    {
        QTemporaryDir directory;
        const QString path = directory.filePath(QStringLiteral("concurrent-edit.sqlite"));
        EntryRepository first(path);
        QVERIFY2(first.isOpen(), qPrintable(first.errorString()));
        QVERIFY(first.add(Entry::create(QStringLiteral("original"), kFixedToday)));
        EntryRepository second(path);
        QVERIFY2(second.isOpen(), qPrintable(second.errorString()));
        Entry stale = second.allEntries().first();
        Entry current = first.allEntries().first();
        current.text = QStringLiteral("alteração da primeira instância");
        QVERIFY(first.update(current));
        stale.text = QStringLiteral("alteração antiga da segunda instância");
        QVERIFY(!second.update(stale));
        QVERIFY(second.errorString().contains(QStringLiteral("Conflito de edição")));
        const QList<Entry> stored = first.allEntries();
        QCOMPARE(stored.size(), 1);
        QCOMPARE(stored.first().text, QStringLiteral("alteração da primeira instância"));
        QCOMPARE(first.historyCount(), 2);

        const QString connectionName = QStringLiteral("rabiska-check-edit-history");
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(path);
            QVERIFY(database.open());
            QSqlQuery query(database);
            QVERIFY(query.exec(QStringLiteral(
                "SELECT before_json,after_json FROM entry_history WHERE action='edited'")));
            QVERIFY(query.next());
            const QJsonObject before = QJsonDocument::fromJson(query.value(0).toString().toUtf8()).object();
            const QJsonObject after = QJsonDocument::fromJson(query.value(1).toString().toUtf8()).object();
            QCOMPARE(before.value(QStringLiteral("text")).toString(), QStringLiteral("original"));
            QCOMPARE(after.value(QStringLiteral("text")).toString(),
                     QStringLiteral("alteração da primeira instância"));
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);
    }

    void failedUndoKeepsActionAndCorruptBeforeReportsError()
    {
        QTemporaryDir directory;
        const QString path = directory.filePath(QStringLiteral("undo-corrupt-before.sqlite"));
        EntryRepository repository(path);
        QVERIFY2(repository.isOpen(), qPrintable(repository.errorString()));
        QVERIFY(repository.add(Entry::create(QStringLiteral("antes"), kFixedToday)));
        Entry changed = repository.allEntries().first();
        changed.text = QStringLiteral("depois");
        QVERIFY(repository.update(changed));

        const QString connectionName = QStringLiteral("rabiska-corrupt-before");
        QString beforeJson;
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(path);
            QVERIFY(database.open());
            QSqlQuery query(database);
            QVERIFY(query.exec(QStringLiteral(
                "SELECT before_json FROM entry_history WHERE action='edited'")));
            QVERIFY(query.next());
            beforeJson = query.value(0).toString();
            QSqlQuery corrupt(database);
            QVERIFY(corrupt.exec(QStringLiteral(
                "UPDATE entry_history SET before_json='not-json' WHERE action='edited'")));
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);
        QVERIFY(!repository.undo());
        QVERIFY(repository.errorString().contains(QStringLiteral("corrompido")));

        const QString restoreName = QStringLiteral("rabiska-restore-before");
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), restoreName);
            database.setDatabaseName(path);
            QVERIFY(database.open());
            QSqlQuery restore(database);
            restore.prepare(QStringLiteral("UPDATE entry_history SET before_json=? WHERE action='edited'"));
            restore.addBindValue(beforeJson);
            QVERIFY(restore.exec());
            database.close();
        }
        QSqlDatabase::removeDatabase(restoreName);
        QVERIFY2(repository.undo(), qPrintable(repository.errorString()));
        QCOMPARE(repository.allEntries().first().text, QStringLiteral("antes"));
    }

    void undoRejectsStateChangedByAnotherInstance()
    {
        QTemporaryDir directory;
        const QString path = directory.filePath(QStringLiteral("undo-divergent.sqlite"));
        EntryRepository first(path);
        QVERIFY2(first.isOpen(), qPrintable(first.errorString()));
        QVERIFY(first.add(Entry::create(QStringLiteral("original"), kFixedToday)));
        EntryRepository second(path);
        QVERIFY2(second.isOpen(), qPrintable(second.errorString()));
        Entry firstEdit = first.allEntries().first();
        firstEdit.text = QStringLiteral("edição A");
        QVERIFY(first.update(firstEdit));
        Entry secondEdit = second.allEntries().first();
        secondEdit.text = QStringLiteral("edição B");
        QVERIFY(second.update(secondEdit));
        QVERIFY(!first.undo());
        QVERIFY(first.errorString().contains(QStringLiteral("Desfazer recusado")));
        QCOMPARE(first.allEntries().first().text, QStringLiteral("edição B"));
    }

    void preservesInternalWhitespace()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("texto   com   espaços"), kFixedToday);
        QCOMPARE(parsed.entry.text, QStringLiteral("texto   com   espaços"));
    }

    void completedEntriesRemainVisible()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("completed.sqlite")));
        Entry entry = Entry::create(QStringLiteral("tarefa concluída"), kFixedToday);
        entry.createdLocalDate = kFixedToday;
        entry.kind = EntryKind::Task;
        QVERIFY(repository.add(entry));
        QVERIFY(repository.setStatus(entry.id, EntryStatus::Done));
        const QVariantList today = repository.entriesForDate(kFixedToday);
        QCOMPARE(today.size(), 1);
        QCOMPARE(today.first().toMap().value(QStringLiteral("status")).toInt(), static_cast<int>(EntryStatus::Done));
    }

    void discardedEntriesAreConsultable()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("discarded-view.sqlite")));
        Entry entry = Entry::create(QStringLiteral("consulta descartada"), kFixedToday);
        entry.createdLocalDate = kFixedToday;
        QVERIFY(repository.add(entry));
        QVERIFY(repository.setStatus(entry.id, EntryStatus::Discarded));
        QVERIFY(repository.entriesForDate(kFixedToday).isEmpty());
        const QVariantList discarded = repository.entriesForDate(kFixedToday, true);
        QCOMPARE(discarded.size(), 1);
        QCOMPARE(discarded.first().toMap().value(QStringLiteral("status")).toInt(), static_cast<int>(EntryStatus::Discarded));
    }

    void discardedEntriesCanBeUndone()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("discard.sqlite")));
        Entry entry = Entry::create(QStringLiteral("descartar e restaurar"), kFixedToday);
        entry.createdLocalDate = kFixedToday;
        QVERIFY(repository.add(entry));
        QVERIFY(repository.setStatus(entry.id, EntryStatus::Discarded));
        QVERIFY(repository.entriesForDate(kFixedToday).isEmpty());
        QVERIFY(repository.undo());
        QCOMPARE(repository.entriesForDate(kFixedToday).size(), 1);
        QCOMPARE(repository.allEntries().first().status, EntryStatus::Open);
    }

    void entryByIdReadsOneRecordAndRejectsUnknown()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("entry-by-id.sqlite")));
        Entry first = Entry::create(QStringLiteral("primeiro"), kFixedToday);
        first.createdLocalDate = kFixedToday;
        QVERIFY(repository.add(first));
        Entry second = Entry::create(QStringLiteral("segundo"), kFixedToday);
        second.createdLocalDate = kFixedToday;
        QVERIFY(repository.add(second));

        Entry result;
        QVERIFY(repository.entryById(second.id, &result));
        QCOMPARE(result.id, second.id);
        QCOMPARE(result.text, QStringLiteral("segundo"));
        QVERIFY(!repository.entryById(QStringLiteral("inexistente"), &result));
        QVERIFY(!repository.entryById(first.id, nullptr));
    }

    void storesTwentyIndependentLines()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("twenty.sqlite")));
        for (int i = 0; i < 20; ++i)
            QVERIFY(repository.add(Entry::create(QStringLiteral("linha %1").arg(i + 1), kFixedToday)));
        QCOMPARE(repository.allEntries().size(), 20);
    }

    void parsesTaskAndCollection()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("+ * comprar cabo #radio"), kFixedToday);
        QCOMPARE(parsed.entry.kind, EntryKind::Task);
        QVERIFY(parsed.entry.priority);
        QCOMPARE(parsed.entry.collection, QStringLiteral("radio"));
        QCOMPARE(parsed.entry.text, QStringLiteral("comprar cabo"));
    }

    void parsesCompletedStatus()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("X + * revisar antena"), kFixedToday);
        QCOMPARE(parsed.entry.kind, EntryKind::Task);
        QCOMPARE(parsed.entry.status, EntryStatus::Done);
        QVERIFY(parsed.entry.priority);
        QCOMPARE(parsed.entry.text, QStringLiteral("revisar antena"));
    }

    void conflictingTypesRemainLiteral()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("+ comprar = cabo"), kFixedToday);
        QCOMPARE(parsed.entry.kind, EntryKind::Common);
        QCOMPARE(parsed.entry.text, QStringLiteral("+ comprar = cabo"));
    }

    void multipleDestinationsRemainLiteral()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("revisar >2027-02 >2027-03"), kFixedToday);
        QVERIFY(parsed.entry.scheduledDate.isEmpty());
        QVERIFY(parsed.entry.scheduledMonth.isEmpty());
        QCOMPARE(parsed.entry.text, QStringLiteral("revisar >2027-02 >2027-03"));
    }

    void parsesExactSchedule()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("+ revisar antena >2027-02-15"), kFixedToday);
        QCOMPARE(parsed.entry.scheduledDate, QStringLiteral("2027-02-15"));
        QVERIFY(parsed.entry.scheduledMonth.isEmpty());
    }

    void parsesMonthSchedule()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("evento >2027-02"), kFixedToday);
        QCOMPARE(parsed.entry.scheduledMonth, QStringLiteral("2027-02"));
        QVERIFY(parsed.entry.scheduledDate.isEmpty());
    }

    void invalidDestinationDoesNotLoseText()
    {
        const auto parsed = EntryParser::parse(QStringLiteral("anotar >2027-99"), kFixedToday);
        QCOMPARE(parsed.entry.text, QStringLiteral("anotar >2027-99"));
    }

    void persistsAndReloads()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("test.sqlite"));
        const QString id = Entry::create(QStringLiteral("linha persistida"), kFixedToday).id;
        {
            EntryRepository repository(path);
            QVERIFY2(repository.isOpen(), qPrintable(repository.errorString()));
            Entry entry = Entry::create(QStringLiteral("linha persistida"), kFixedToday);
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

        Entry overdue = Entry::create(QStringLiteral("tarefa vencida"), kFixedToday);
        overdue.createdLocalDate = kFixedToday;
        overdue.kind = EntryKind::Task;
        QVERIFY(repository.add(overdue));
        const QString yesterday = kFixedToday.addDays(-1).toString(Qt::ISODate);
        QVERIFY(repository.schedule(overdue.id, yesterday, QString()));

        Entry ordinary = Entry::create(QStringLiteral("linha comum"), kFixedToday);
        ordinary.createdLocalDate = kFixedToday;
        QVERIFY(repository.add(ordinary));
        QVERIFY(repository.schedule(ordinary.id, yesterday, QString()));

        const QVariantList today = repository.entriesForDate(kFixedToday);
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
        Entry entry = Entry::create(QStringLiteral("original"), kFixedToday);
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
        Entry entry = Entry::create(QStringLiteral("migrar registro"), kFixedToday);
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
            Entry entry = Entry::create(QStringLiteral("+ tarefa #radio >2027-02"), kFixedToday);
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

            Entry first = Entry::create(QStringLiteral("texto inicial\n# History\ntexto intermediário\n# Entries\ntexto final"), kFixedToday);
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

            Entry second = Entry::create(QStringLiteral("nota sem agendamento"), kFixedToday);
            second.kind = EntryKind::Note;
            second.collection = QStringLiteral("Linux");
            second.scheduledMonth = QStringLiteral("2028-06");
            second.inspiration = true;
            QVERIFY(source.add(second));

            Entry third = Entry::create(QStringLiteral("evento descartado"), kFixedToday);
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
            QVERIFY(source.add(Entry::create(QStringLiteral("registro válido"), kFixedToday)));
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
        QVERIFY(target.add(Entry::create(QStringLiteral("não pode ser removido"), kFixedToday)));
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
        QVERIFY(repository.add(Entry::create(QStringLiteral("registro que seria exportado"), kFixedToday)));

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
        QVERIFY(repository.add(Entry::create(QStringLiteral("registro para exportar"), kFixedToday)));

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
        QVERIFY(repository.add(Entry::create(QStringLiteral("banco protegido"), kFixedToday)));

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
            Entry first = Entry::create(QStringLiteral("primeira"), kFixedToday);
            Entry second = Entry::create(QStringLiteral("segunda"), kFixedToday);
            QVERIFY(source.add(first));
            QVERIFY(source.add(second));
            QVERIFY(source.exportMarkdown(markdownPath));
        }
        {
            EntryRepository target(targetPath);
            Entry existing = Entry::create(QStringLiteral("já existente"), kFixedToday);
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
            QVERIFY(source.add(Entry::create(QStringLiteral("backup"), kFixedToday)));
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
        QVERIFY(target.add(Entry::create(QStringLiteral("preservar"), kFixedToday)));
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
            Entry entry = Entry::create(QStringLiteral("versao original"), kFixedToday);
            sharedId = entry.id;
            QVERIFY(source.add(entry));
            QVERIFY(source.exportMarkdown(markdownPath));
        }
        {
            EntryRepository target(targetPath);
            Entry conflict = Entry::create(QStringLiteral("versao diferente"), kFixedToday);
            conflict.id = sharedId;
            QVERIFY(target.add(conflict));
            QCOMPARE(target.allEntries().size(), 1);
            QVERIFY(!target.importMarkdown(markdownPath));
            QCOMPARE(target.allEntries().size(), 1);
            QCOMPARE(target.allEntries().first().text, QStringLiteral("versao diferente"));
        }
    }

    void exportSnapshotSurvivesConcurrentWritesAndAlwaysReimports()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString databasePath = directory.filePath(QStringLiteral("snapshot-source.sqlite"));
        const QString backupPath = directory.filePath(QStringLiteral("snapshot.md"));
        EntryRepository exporter(databasePath);
        QVERIFY2(exporter.isOpen(), qPrintable(exporter.errorString()));
        for (int i = 0; i < 20; ++i)
            QVERIFY(exporter.add(Entry::create(QStringLiteral("inicial %1").arg(i), kFixedToday)));

        std::atomic<bool> writerReady{false};
        std::atomic<bool> startWriter{false};
        std::atomic<bool> writerDone{false};
        std::atomic<int> writerFailures{0};
        std::thread writer([&] {
            EntryRepository writerRepository(databasePath);
            if (!writerRepository.isOpen()) {
                writerFailures.fetch_add(1);
                writerReady.store(true);
                writerDone.store(true);
                return;
            }
            writerReady.store(true);
            while (!startWriter.load())
                std::this_thread::yield();
            for (int i = 0; i < 100; ++i) {
                if (!writerRepository.add(Entry::create(QStringLiteral("concorrente %1").arg(i), kFixedToday)))
                    writerFailures.fetch_add(1);
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            writerDone.store(true);
        });

        while (!writerReady.load())
            std::this_thread::yield();
        startWriter.store(true);

        QString failure;
        int exports = 0;
        while ((!writerDone.load() || exports < 4) && exports < 8 && failure.isEmpty()) {
            if (!exporter.exportMarkdown(backupPath)) {
                failure = exporter.errorString();
                break;
            }
            const QString targetPath = directory.filePath(
                QStringLiteral("snapshot-target-%1.sqlite").arg(exports));
            EntryRepository target(targetPath);
            if (!target.isOpen() || !target.importMarkdown(backupPath)) {
                failure = target.errorString();
                break;
            }
            if (target.allEntries().size() != target.historyCount()) {
                failure = QStringLiteral("Export inconsistente: quantidade de Entries e History divergiu.");
                break;
            }
            ++exports;
        }
        writer.join();

        QVERIFY2(failure.isEmpty(), qPrintable(failure));
        QCOMPARE(writerFailures.load(), 0);
        QVERIFY(exports >= 4);
    }

    void monthlyViewUsesActiveLocation()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("monthly.sqlite")));
        Entry local = Entry::create(QStringLiteral("capturado neste mês"), kFixedToday);
        local.createdLocalDate = kFixedToday;
        QVERIFY(repository.add(local));

        Entry moved = Entry::create(QStringLiteral("destinado a outro mês"), kFixedToday);
        moved.createdLocalDate = kFixedToday;
        const QString targetMonth = kFixedToday.addMonths(2).toString(QStringLiteral("yyyy-MM"));
        moved.scheduledMonth = targetMonth;
        QVERIFY(repository.add(moved));

        const QVariantList current = repository.entriesForMonth(kFixedToday);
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
        Entry entry = Entry::create(QStringLiteral("sem dia definido"), kFixedToday);
        entry.createdLocalDate = kFixedToday;
        entry.scheduledMonth = kFixedToday.toString(QStringLiteral("yyyy-MM"));
        QVERIFY(repository.add(entry));

        const QVariantList entries = repository.entriesForMonth(kFixedToday);
        QCOMPARE(entries.size(), 1);
        const QVariantMap item = entries.first().toMap();
        QVERIFY(item.value(QStringLiteral("calendar_date")).toString().isEmpty());
        QCOMPARE(item.value(QStringLiteral("active_date")).toString(),
                 kFixedToday.toString(QStringLiteral("yyyy-MM")) + QStringLiteral("-01"));
    }

    void futureViewOnlyIncludesLaterMonths()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("future.sqlite")));
        const QDate today(2027, 1, 15);

        Entry tomorrow = Entry::create(QStringLiteral("amanhã no mesmo mês"), kFixedToday);
        tomorrow.createdLocalDate = today;
        tomorrow.scheduledDate = today.addDays(1).toString(Qt::ISODate);
        QVERIFY(repository.add(tomorrow));

        Entry nextMonth = Entry::create(QStringLiteral("mês seguinte"), kFixedToday);
        nextMonth.createdLocalDate = today;
        nextMonth.scheduledMonth = today.addMonths(1).toString(QStringLiteral("yyyy-MM"));
        QVERIFY(repository.add(nextMonth));

        const QVariantList future = repository.futureEntries(today);
        QCOMPARE(future.size(), 1);
        QCOMPARE(future.first().toMap().value(QStringLiteral("id")).toString(), nextMonth.id);
    }

    void injectedClockHandlesMonthYearAndLeapYearBoundaries()
    {
        const QList<QDate> referenceDates{
            QDate(2027, 1, 31),
            QDate(2026, 12, 31),
            QDate(2028, 2, 28)
        };
        int index = 0;
        for (const QDate &today : referenceDates) {
            QTemporaryDir directory;
            QVERIFY(directory.isValid());
            const QString path = directory.filePath(QStringLiteral("clock-%1.sqlite").arg(index++));
            CaptureController controller(nullptr, path, [today] { return today; });
            QVERIFY2(controller.error().isEmpty(), qPrintable(controller.error()));

            const QDate tomorrowDate = today.addDays(1);
            const QString tomorrow = tomorrowDate.toString(Qt::ISODate);
            QVERIFY(controller.capture(QStringLiteral("+ amanhã >%1").arg(tomorrow)));

            controller.navigate(QStringLiteral("future"));
            const QVariantList future = controller.entries();
            if (tomorrowDate.month() != today.month()) {
                QCOMPARE(future.size(), 1);
                QCOMPARE(future.first().toMap().value(QStringLiteral("scheduled_date")).toString(),
                         tomorrow);
            } else {
                QVERIFY(future.isEmpty());
                controller.navigate(QStringLiteral("monthly"));
                const QVariantList monthEntries = controller.entries();
                QCOMPARE(monthEntries.size(), 1);
                QCOMPARE(monthEntries.first().toMap().value(QStringLiteral("scheduled_date")).toString(),
                         tomorrow);
            }
        }
    }

    void injectedClockKeepsTomorrowInSameMonthOutOfFuture()
    {
        QTemporaryDir directory;
        const QDate today(2027, 3, 15);
        CaptureController controller(nullptr, directory.filePath(QStringLiteral("same-month.sqlite")),
                                     [today] { return today; });
        QVERIFY2(controller.error().isEmpty(), qPrintable(controller.error()));
        QVERIFY(controller.capture(QStringLiteral("+ amanhã >2027-03-16")));
        controller.navigate(QStringLiteral("future"));
        QVERIFY(controller.entries().isEmpty());
    }

    void indexListsMonthsAndCollections()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("index.sqlite")));
        Entry entry = Entry::create(QStringLiteral("antena"), kFixedToday);
        entry.createdLocalDate = kFixedToday;
        entry.collection = QStringLiteral("radio");
        QVERIFY(repository.add(entry));

        const QVariantList items = repository.indexItems();
        QCOMPARE(items.size(), 2);
        bool foundMonth = false;
        bool foundCollection = false;
        for (const QVariant &value : items) {
            const QVariantMap item = value.toMap();
            foundMonth |= item.value(QStringLiteral("type")).toString() == QStringLiteral("month")
                && item.value(QStringLiteral("name")).toString() == kFixedToday.toString(QStringLiteral("yyyy-MM"));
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
        Entry textMatch = Entry::create(QStringLiteral("configurar antena"), kFixedToday);
        QVERIFY(repository.add(textMatch));
        Entry collectionMatch = Entry::create(QStringLiteral("anotar leitura"), kFixedToday);
        collectionMatch.collection = QStringLiteral("Radio");
        QVERIFY(repository.add(collectionMatch));
        Entry discarded = Entry::create(QStringLiteral("antena descartada"), kFixedToday);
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
        Entry first = Entry::create(QStringLiteral("primeira"), kFixedToday);
        first.collection = QStringLiteral("Radio");
        QVERIFY(repository.add(first));
        Entry second = Entry::create(QStringLiteral("segunda"), kFixedToday);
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
        Entry upper = Entry::create(QStringLiteral("primeira"), kFixedToday);
        upper.collection = QStringLiteral("Radio");
        QVERIFY(repository.add(upper));
        Entry lower = Entry::create(QStringLiteral("segunda"), kFixedToday);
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
        Entry entry = Entry::create(QStringLiteral("registro migrado"), kFixedToday);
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

    void controllerCachesPropertiesAndInvalidatesOnlyChangedViews()
    {
        QTemporaryDir directory;
        const QDate today(2027, 3, 15);
        CaptureController controller(nullptr, directory.filePath(QStringLiteral("controller-cache.sqlite")),
                                     [today] { return today; });
        QVERIFY2(controller.error().isEmpty(), qPrintable(controller.error()));

        QSignalSpy entriesSpy(&controller, &CaptureController::entriesChanged);
        QVERIFY(controller.capture(QStringLiteral("anotação #radio")));
        QCOMPARE(controller.entries().size(), 1);
        const QString entryId = controller.entries().first().toMap()
            .value(QStringLiteral("id")).toString();

        const int emittedAfterCapture = entriesSpy.count();
        for (int i = 0; i < 5000; ++i)
            QCOMPARE(controller.entries().size(), 1);
        QCOMPARE(entriesSpy.count(), emittedAfterCapture);

        controller.navigate(QStringLiteral("index"));
        QCOMPARE(controller.indexItems().size(), 2);
        QSignalSpy indexSpy(&controller, &CaptureController::indexItemsChanged);
        QVERIFY(controller.edit(entryId, QStringLiteral("texto editado")));
        QCOMPARE(indexSpy.count(), 0);
        QCOMPARE(controller.indexItems().size(), 2);

        controller.openEntry(entryId);
        QCOMPARE(controller.view(), QStringLiteral("monthly"));
        QCOMPARE(controller.entries().size(), 1);
    }

    void controllerSearchUsesDebounceAndCachesResults()
    {
        QTemporaryDir directory;
        const QDate today(2027, 3, 15);
        CaptureController controller(nullptr, directory.filePath(QStringLiteral("controller-search.sqlite")),
                                     [today] { return today; });
        QVERIFY2(controller.error().isEmpty(), qPrintable(controller.error()));
        QVERIFY(controller.capture(QStringLiteral("rádio de bancada")));
        QSignalSpy entriesSpy(&controller, &CaptureController::entriesChanged);

        controller.setSearchTerm(QStringLiteral("r"));
        controller.setSearchTerm(QStringLiteral("rá"));
        controller.setSearchTerm(QStringLiteral("rádio"));
        QCOMPARE(controller.view(), QStringLiteral("search"));
        QCOMPARE(entriesSpy.count(), 0);
        QTRY_COMPARE(entriesSpy.count(), 1);
        QCOMPARE(controller.entries().size(), 1);
        QCOMPARE(controller.entries().first().toMap().value(QStringLiteral("text")).toString(),
                 QStringLiteral("rádio de bancada"));

        controller.setSearchTerm(QStringLiteral("inexistente"));
        controller.setSearchTerm(QStringLiteral("sem resultado"));
        QCOMPARE(entriesSpy.count(), 1);
        QTRY_COMPARE(entriesSpy.count(), 2);
        QVERIFY(controller.entries().isEmpty());
    }

    void capturesInTodayConfirmScheduledDateAndMonth()
    {
        QTemporaryDir directory;
        const QDate today(2027, 3, 15);
        CaptureController controller(nullptr,
            directory.filePath(QStringLiteral("today-schedule-feedback.sqlite")),
            [today] { return today; });
        QVERIFY2(controller.error().isEmpty(), qPrintable(controller.error()));
        QCOMPARE(controller.view(), QStringLiteral("daily"));

        QVERIFY(controller.capture(QStringLiteral("+ tarefa com data >2027-04-03")));
        QVERIFY(controller.entries().isEmpty());
        QCOMPARE(controller.feedback(), QStringLiteral("Salvo em 2027-04-03."));

        controller.openMonth(QStringLiteral("2027-04"));
        QCOMPARE(controller.entries().size(), 1);
        QCOMPARE(controller.entries().first().toMap()
                     .value(QStringLiteral("scheduled_date")).toString(),
                 QStringLiteral("2027-04-03"));

        controller.navigate(QStringLiteral("daily"));
        QVERIFY(controller.capture(QStringLiteral("evento do mês >2027-05")));
        QVERIFY(controller.entries().isEmpty());
        QCOMPARE(controller.feedback(), QStringLiteral("Salvo em 2027-05."));

        controller.openMonth(QStringLiteral("2027-05"));
        QCOMPARE(controller.entries().size(), 1);
        QCOMPARE(controller.entries().first().toMap()
                     .value(QStringLiteral("scheduled_month")).toString(),
                 QStringLiteral("2027-05"));
    }

    void controllerRefreshSeesExternalWritesAndKeepsWarmSnapshots()
    {
        QTemporaryDir directory;
        const QDate today(2027, 3, 15);

        const QString indexPath = directory.filePath(QStringLiteral("external-index.sqlite"));
        CaptureController indexWriter(nullptr, indexPath, [today] { return today; });
        CaptureController indexReader(nullptr, indexPath, [today] { return today; });
        indexReader.navigate(QStringLiteral("index"));
        QVERIFY(indexReader.indexItems().isEmpty());

        QVERIFY(indexWriter.capture(QStringLiteral("entrada externa #radio")));
        indexReader.navigate(QStringLiteral("daily"));
        indexReader.navigate(QStringLiteral("index"));
        QVERIFY(indexReader.indexItems().isEmpty());

        indexReader.refresh();
        QCOMPARE(indexReader.indexItems().size(), 2);

        const QString monthPath = directory.filePath(QStringLiteral("external-month.sqlite"));
        CaptureController monthWriter(nullptr, monthPath, [today] { return today; });
        CaptureController monthReader(nullptr, monthPath, [today] { return today; });
        monthReader.navigate(QStringLiteral("monthly"));
        QVERIFY(monthReader.entries().isEmpty());
        QCOMPARE(monthReader.monthCalendar().size(), 42);

        QVERIFY(monthWriter.capture(QStringLiteral("entrada externa no mês")));
        monthReader.navigate(QStringLiteral("daily"));
        monthReader.navigate(QStringLiteral("monthly"));
        QVERIFY(monthReader.entries().isEmpty());
        const auto beforeRefreshCells = monthReader.monthCalendar();
        for (const QVariant &value : beforeRefreshCells) {
            const QVariantMap cell = value.toMap();
            if (cell.value(QStringLiteral("date")).toString() == today.toString(Qt::ISODate))
                QCOMPARE(cell.value(QStringLiteral("count")).toInt(), 0);
        }

        monthReader.refresh();
        QCOMPARE(monthReader.entries().size(), 1);
        bool foundToday = false;
        for (const QVariant &value : monthReader.monthCalendar()) {
            const QVariantMap cell = value.toMap();
            if (cell.value(QStringLiteral("date")).toString() == today.toString(Qt::ISODate)) {
                QCOMPARE(cell.value(QStringLiteral("count")).toInt(), 1);
                foundToday = true;
            }
        }
        QVERIFY(foundToday);
    }

    void controllerErrorsCanBeDismissed()
    {
        QTemporaryDir directory;
        const QDate today(2027, 3, 15);
        CaptureController controller(nullptr,
            directory.filePath(QStringLiteral("controller-errors.sqlite")),
            [today] { return today; });
        QVERIFY2(controller.error().isEmpty(), qPrintable(controller.error()));

        QVERIFY(controller.capture(QStringLiteral("+ tarefa")));
        const QString id = controller.entries().first().toMap()
            .value(QStringLiteral("id")).toString();
        QVERIFY(!controller.schedule(id, QStringLiteral("2027-99")));
        QVERIFY(!controller.error().isEmpty());

        QSignalSpy errorSpy(&controller, &CaptureController::errorChanged);
        controller.dismissError();
        QVERIFY(controller.error().isEmpty());
        QCOMPARE(errorSpy.count(), 1);
    }

    void controllerAndEntryCreationShareTheInjectedDate()
    {
        QTemporaryDir directory;
        QDate injectedToday(2027, 3, 15);
        CaptureController controller(nullptr, directory.filePath(QStringLiteral("injected-today.sqlite")),
                                     [&injectedToday] { return injectedToday; });
        QVERIFY2(controller.error().isEmpty(), qPrintable(controller.error()));

        const Entry explicitDate = Entry::create(QStringLiteral("data explícita"), injectedToday);
        QCOMPARE(explicitDate.createdLocalDate, injectedToday);
        QVERIFY(controller.capture(QStringLiteral("capturado pelo controller")));
        QCOMPARE(controller.entries().size(), 1);
        QCOMPARE(QDate::fromString(
                     controller.entries().first().toMap()
                         .value(QStringLiteral("created_local_date")).toString(), Qt::ISODate),
                 injectedToday);

        const QLocale ptBr(QLocale::Portuguese, QLocale::Brazil);
        QCOMPARE(controller.todayLabel(),
                 ptBr.toString(injectedToday, QStringLiteral("dddd, d 'de' MMMM 'de' yyyy")));
        QCOMPARE(controller.monthLabel(), ptBr.toString(injectedToday, QStringLiteral("MMMM yyyy")));

        QSignalSpy todaySpy(&controller, &CaptureController::todayLabelChanged);
        injectedToday = injectedToday.addDays(1);
        controller.refreshToday();
        QCOMPARE(todaySpy.count(), 1);
        QCOMPARE(controller.todayLabel(),
                 ptBr.toString(injectedToday, QStringLiteral("dddd, d 'de' MMMM 'de' yyyy")));
        QVERIFY(controller.entries().isEmpty());
    }

    void controllerScaleSmokeWithTwoThousandEntries()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString databasePath = directory.filePath(QStringLiteral("scale.sqlite"));
        const QDate today(2027, 3, 15);
        EntryRepository seedRepository(databasePath);
        QVERIFY2(seedRepository.isOpen(), qPrintable(seedRepository.errorString()));

        const QString connectionName = QStringLiteral("rabiska-scale-%1")
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(databasePath);
            QVERIFY(database.open());
            QSqlQuery begin(database);
            QVERIFY(begin.exec(QStringLiteral("BEGIN IMMEDIATE")));
            QSqlQuery insert(database);
            QVERIFY(insert.prepare(QStringLiteral(
                "INSERT INTO entries(id,text,kind,status,priority,inspiration,created_at,"
                "created_local_date,updated_at,scheduled_date,scheduled_month,collection,sort_order) "
                "VALUES(?,?,0,0,0,0,?,?,?, ?,NULL,?,?)")));
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            const QString futureDate = today.addMonths(1).toString(Qt::ISODate);
            for (int i = 1; i <= 2000; ++i) {
                insert.addBindValue(QUuid::createUuid().toString(QUuid::WithoutBraces));
                insert.addBindValue(QStringLiteral("registro escala %1").arg(i));
                insert.addBindValue(now);
                insert.addBindValue(today.toString(Qt::ISODate));
                insert.addBindValue(now);
                insert.addBindValue(i % 5 == 0 ? QVariant(futureDate) : QVariant());
                insert.addBindValue(i % 20 == 0 ? QStringLiteral("radio") : QString());
                insert.addBindValue(i);
                QVERIFY2(insert.exec(), qPrintable(insert.lastError().text()));
                insert.finish();
            }
            QSqlQuery commit(database);
            QVERIFY(commit.exec(QStringLiteral("COMMIT")));
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);

        CaptureController controller(nullptr, databasePath, [today] { return today; });
        QVERIFY2(controller.error().isEmpty(), qPrintable(controller.error()));
        QCOMPARE(controller.view(), QStringLiteral("daily"));
        QCOMPARE(controller.entries().size(), 1600);

        constexpr int repetitions = 30;
        auto measure = [](auto &&operation) {
            QElapsedTimer timer;
            timer.start();
            for (int i = 0; i < repetitions; ++i)
                operation();
            return timer.nsecsElapsed() / 1000;
        };

        const qint64 dailyUs = measure([&] {
            QCOMPARE(controller.entries().size(), 1600);
        });

        controller.navigate(QStringLiteral("future"));
        QCOMPARE(controller.entries().size(), 400);
        const qint64 futureUs = measure([&] {
            QCOMPARE(controller.entries().size(), 400);
        });

        controller.navigate(QStringLiteral("monthly"));
        QCOMPARE(controller.entries().size(), 1600);
        QCOMPARE(controller.monthCalendar().size(), 42);
        int marchCount = -1;
        for (const QVariant &value : controller.monthCalendar()) {
            const QVariantMap cell = value.toMap();
            if (cell.value(QStringLiteral("date")).toString() == today.toString(Qt::ISODate))
                marchCount = cell.value(QStringLiteral("count")).toInt();
        }
        QCOMPARE(marchCount, 1600);
        const qint64 monthlyUs = measure([&] {
            QCOMPARE(controller.entries().size(), 1600);
            QCOMPARE(controller.monthCalendar().size(), 42);
        });

        controller.navigate(QStringLiteral("index"));
        QCOMPARE(controller.indexItems().size(), 3);
        const qint64 indexUs = measure([&] {
            QCOMPARE(controller.indexItems().size(), 3);
        });

        controller.navigate(QStringLiteral("search"));
        QElapsedTimer searchTimer;
        searchTimer.start();
        controller.setSearchTerm(QStringLiteral("registro escala 1999"));
        QTRY_COMPARE(controller.entries().size(), 1);
        const qint64 searchMs = searchTimer.elapsed();

        controller.navigate(QStringLiteral("daily"));
        QElapsedTimer captureTimer;
        captureTimer.start();
        QVERIFY(controller.capture(QStringLiteral("captura de escala #radio")));
        const qint64 captureMs = captureTimer.elapsed();
        QCOMPARE(controller.entries().size(), 1601);

        qInfo().noquote()
            << QStringLiteral("[scale smoke 2000] cache aquecido, %1 leituras por visão: "
                              "Hoje=%2us, Futuro=%3us, Mês(lista+calendário)=%4us, "
                              "Índice=%5us; Busca(1 consulta com debounce)=%6ms; "
                              "captura=%7ms. QML/delegates/renderização não incluídos.")
                   .arg(repetitions).arg(dailyUs).arg(futureUs).arg(monthlyUs)
                   .arg(indexUs).arg(searchMs).arg(captureMs);

        QVERIFY(dailyUs >= 0);
        QVERIFY(futureUs >= 0);
        QVERIFY(monthlyUs >= 0);
        QVERIFY(indexUs >= 0);
        QVERIFY(searchMs >= 160);
        QVERIFY(captureMs >= 0);
    }

    void futureEntriesAreChronological()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("future-order.sqlite")));
        const QDate today(2027, 3, 15);
        const QDate base = today.addMonths(2);
        Entry later = Entry::create(QStringLiteral("mais tarde"), kFixedToday);
        later.createdLocalDate = today;
        later.scheduledDate = base.addDays(18).toString(Qt::ISODate);
        QVERIFY(repository.add(later));
        Entry earlier = Entry::create(QStringLiteral("mais cedo"), kFixedToday);
        earlier.createdLocalDate = today;
        earlier.scheduledDate = base.addDays(3).toString(Qt::ISODate);
        QVERIFY(repository.add(earlier));

        const QVariantList entries = repository.futureEntries(today);
        QCOMPARE(entries.size(), 2);
        QCOMPARE(entries.at(0).toMap().value(QStringLiteral("id")).toString(), earlier.id);
        QCOMPARE(entries.at(1).toMap().value(QStringLiteral("id")).toString(), later.id);
    }

    void monthlyEntriesAreChronological()
    {
        QTemporaryDir directory;
        EntryRepository repository(directory.filePath(QStringLiteral("monthly-order.sqlite")));
        const QDate monthStart(2027, 4, 1);
        Entry later = Entry::create(QStringLiteral("mais tarde"), kFixedToday);
        later.createdLocalDate = QDate(2027, 3, 15);
        later.scheduledDate = monthStart.addDays(19).toString(Qt::ISODate);
        QVERIFY(repository.add(later));
        Entry earlier = Entry::create(QStringLiteral("mais cedo"), kFixedToday);
        earlier.createdLocalDate = QDate(2027, 3, 15);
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
