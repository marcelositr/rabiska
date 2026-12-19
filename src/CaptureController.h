#pragma once

#include "EntryRepository.h"
#include <QObject>
#include <QVariantList>

class CaptureController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    Q_PROPERTY(QVariantList indexItems READ indexItems NOTIFY entriesChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString view READ view NOTIFY entriesChanged)
    Q_PROPERTY(QString monthLabel READ monthLabel NOTIFY entriesChanged)
    Q_PROPERTY(QVariantList monthCalendar READ monthCalendar NOTIFY entriesChanged)
    Q_PROPERTY(QString searchTerm READ searchTerm NOTIFY entriesChanged)
    Q_PROPERTY(bool showingDiscarded READ showingDiscarded NOTIFY entriesChanged)
public:
    explicit CaptureController(QObject *parent = nullptr,
                                const QString &databasePath = QString(),
                                EntryRepository::TodayProvider todayProvider = {});
    QVariantList entries() const;
    QVariantList indexItems() const;
    QString error() const;
    QString view() const;
    QString monthLabel() const;
    QVariantList monthCalendar() const;
    QString searchTerm() const;
    bool showingDiscarded() const;

    Q_INVOKABLE void navigate(const QString &destination);
    Q_INVOKABLE void previousMonth();
    Q_INVOKABLE void nextMonth();
    Q_INVOKABLE void openMonth(const QString &month);
    Q_INVOKABLE void openEntry(const QString &id);
    Q_INVOKABLE void openCollection(const QString &collection);
    Q_INVOKABLE void setSearchTerm(const QString &term);
    Q_INVOKABLE void toggleDiscarded();
    Q_INVOKABLE bool capture(const QString &line);
    Q_INVOKABLE bool edit(const QString &id, const QString &text);
    Q_INVOKABLE bool complete(const QString &id);
    Q_INVOKABLE bool discard(const QString &id);
    Q_INVOKABLE bool schedule(const QString &id, const QString &destination);
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool exportMarkdown(const QString &url);
    Q_INVOKABLE bool importMarkdown(const QString &url);
    Q_INVOKABLE void refresh();

signals:
    void entriesChanged();
    void errorChanged();

private:
    void setError(const QString &message);
    QString localPath(const QString &url) const;
    EntryRepository m_repository;
    QString m_error;
    QString m_view = QStringLiteral("daily");
    QString m_searchTerm;
    QString m_collection;
    QDate m_month;
    bool m_showDiscarded = false;
};
