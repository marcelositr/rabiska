// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QSettings>

class CollectionFavorites final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList favorites READ favorites NOTIFY favoritesChanged)

public:
    explicit CollectionFavorites(QObject *parent = nullptr);
    QStringList favorites() const;

    Q_INVOKABLE void toggleFavorite(const QString &collection);
    Q_INVOKABLE QVariantList indexRows(const QVariant &items) const;
    Q_INVOKABLE bool isFavorite(const QString &collection) const;

signals:
    void favoritesChanged();

private:
    QSettings m_settings;
    QStringList m_favorites;
    void save();
};
