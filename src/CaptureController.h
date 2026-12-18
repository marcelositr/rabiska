#pragma once

#include "EntryRepository.h"
#include <QObject>
#include <QVariantList>

class CaptureController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(bool showingDiscarded READ showingDiscarded NOTIFY entriesChanged)
public:
    explicit CaptureController(QObject *parent = nullptr);
    QVariantList entries() const;
    QString error() const;
    bool showingDiscarded() const;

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
    bool m_showDiscarded = false;
};
