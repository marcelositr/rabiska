// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "EntryRepository.h"

#include <QObject>
#include <QTimer>
#include <QVariantList>

class CaptureController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    Q_PROPERTY(QVariantList indexItems READ indexItems NOTIFY indexItemsChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString feedback READ feedback NOTIFY feedbackChanged)
    Q_PROPERTY(QString view READ view NOTIFY viewChanged)
    Q_PROPERTY(QString monthLabel READ monthLabel NOTIFY monthLabelChanged)
    Q_PROPERTY(QString todayLabel READ todayLabel NOTIFY todayLabelChanged)
    Q_PROPERTY(QVariantList monthCalendar READ monthCalendar NOTIFY monthCalendarChanged)
    Q_PROPERTY(QString searchTerm READ searchTerm NOTIFY searchTermChanged)
    Q_PROPERTY(bool showingDiscarded READ showingDiscarded NOTIFY showingDiscardedChanged)

public:
    explicit CaptureController(QObject *parent = nullptr,
                                const QString &databasePath = QString(),
                                EntryRepository::TodayProvider todayProvider = {});

    QVariantList entries() const;
    QVariantList indexItems() const;
    QString error() const;
    QString feedback() const;
    QString view() const;
    QString monthLabel() const;
    QString todayLabel() const;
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
    Q_INVOKABLE bool removeSchedule(const QString &id);
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool exportMarkdown(const QString &url);
    Q_INVOKABLE bool importMarkdown(const QString &url);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void dismissError();
    Q_INVOKABLE void refreshToday();

signals:
    void entriesChanged();
    void indexItemsChanged();
    void errorChanged();
    void feedbackChanged();
    void viewChanged();
    void monthLabelChanged();
    void todayLabelChanged();
    void monthCalendarChanged();
    void searchTermChanged();
    void showingDiscardedChanged();

private:
    QVariantList buildEntries() const;
    QVariantList buildMonthCalendar() const;
    void refreshEntriesCache();
    void refreshMonthEntriesCache();
    void refreshIndexItemsCache();
    void refreshMonthCalendarCache();
    void refreshDataCaches();
    void scheduleMidnightRefresh();
    void setError(const QString &message);
    void setFeedback(const QString &message);
    QString localPath(const QString &url) const;

    EntryRepository m_repository;
    QString m_error;
    QString m_feedback;
    QString m_view = QStringLiteral("daily");
    QString m_searchTerm;
    QString m_collection;
    QDate m_month;
    QDate m_lastKnownToday;
    QString m_todayLabel;
    bool m_showDiscarded = false;

    QVariantList m_entriesCache;
    QVariantList m_indexItemsCache;
    QVariantList m_monthEntriesCache;
    QVariantList m_monthGhostsCache;
    QVariantList m_monthCalendarCache;
    bool m_entriesCacheValid = false;
    bool m_monthEntriesCacheDirty = true;
    bool m_indexItemsCacheDirty = true;
    bool m_monthCalendarCacheDirty = true;

    QTimer m_searchDebounceTimer;
    QTimer m_feedbackTimer;
    QTimer m_midnightTimer;
};
