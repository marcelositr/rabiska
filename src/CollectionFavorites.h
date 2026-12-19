#pragma once

#include <QObject>
#include <QStringList>
#include <QSettings>

class CollectionFavorites final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList favorites READ favorites NOTIFY favoritesChanged)

public:
    explicit CollectionFavorites(QObject *parent = nullptr);
    QStringList favorites() const;

    Q_INVOKABLE void toggleFavorite(const QString &collection);

signals:
    void favoritesChanged();

private:
    QSettings m_settings;
    QStringList m_favorites;
    void save();
};
