// SPDX-License-Identifier: GPL-3.0-or-later
#include "CollectionFavorites.h"

#include <algorithm>
#include <QVariantMap>

CollectionFavorites::CollectionFavorites(QObject *parent)
    : QObject(parent)
{
    m_favorites = m_settings.value(QStringLiteral("index/favoriteCollections")).toStringList();
    m_favorites.removeAll(QString());
}

QStringList CollectionFavorites::favorites() const
{
    return m_favorites;
}

void CollectionFavorites::toggleFavorite(const QString &collection)
{
    const QString name = collection.trimmed();
    if (name.isEmpty())
        return;

    auto it = std::find_if(m_favorites.begin(), m_favorites.end(), [&name](const QString &favorite) {
        return favorite.compare(name, Qt::CaseInsensitive) == 0;
    });

    if (it == m_favorites.end())
        m_favorites.append(name);
    else
        m_favorites.erase(it);

    save();
    emit favoritesChanged();
}

void CollectionFavorites::save()
{
    m_settings.setValue(QStringLiteral("index/favoriteCollections"), m_favorites);
    m_settings.sync();
}

QVariantList CollectionFavorites::indexRows(const QVariant &source) const
{
    const QVariantList items = source.toList();
    QVariantList collections;
    QVariantList months;
    for (const QVariant &value : items) {
        QVariantMap item = value.toMap();
        item.insert(QStringLiteral("title"), QString());
        if (item.value(QStringLiteral("type")).toString() == QStringLiteral("collection"))
            collections.append(item);
        else if (item.value(QStringLiteral("type")).toString() == QStringLiteral("month"))
            months.append(item);
    }

    auto nameOf = [](const QVariant &value) {
        return value.toMap().value(QStringLiteral("name")).toString();
    };
    auto findCollection = [&collections, &nameOf](const QString &name) -> QVariant {
        for (const QVariant &item : collections) {
            if (nameOf(item).compare(name, Qt::CaseInsensitive) == 0)
                return item;
        }
        return {};
    };

    QVariantList favoriteRows;
    QStringList favoriteKeys;
    for (const QString &favorite : m_favorites) {
        const QVariant match = findCollection(favorite);
        if (match.isValid()) {
            const QString key = nameOf(match).toCaseFolded();
            if (!favoriteKeys.contains(key)) {
                favoriteRows.append(match);
                favoriteKeys.append(key);
            }
        }
    }

    QVariantList ordinaryCollections;
    for (const QVariant &item : collections) {
        if (!favoriteKeys.contains(nameOf(item).toCaseFolded()))
            ordinaryCollections.append(item);
    }
    std::sort(ordinaryCollections.begin(), ordinaryCollections.end(),
              [&nameOf](const QVariant &left, const QVariant &right) {
        return QString::compare(nameOf(left), nameOf(right), Qt::CaseInsensitive) < 0;
    });
    std::sort(months.begin(), months.end(), [&nameOf](const QVariant &left, const QVariant &right) {
        return nameOf(left) < nameOf(right);
    });

    QVariantList rows;
    auto appendSection = [&rows](const QString &title, const QVariantList &entries) {
        if (entries.isEmpty())
            return;
        rows.append(QVariantMap{{QStringLiteral("type"), QStringLiteral("section")},
                                {QStringLiteral("title"), title},
                                {QStringLiteral("name"), QString()},
                                {QStringLiteral("count"), 0}});
        for (const QVariant &entry : entries)
            rows.append(entry);
    };
    appendSection(QStringLiteral("Favoritos"), favoriteRows);
    appendSection(QStringLiteral("Coleções"), ordinaryCollections);
    appendSection(QStringLiteral("Meses"), months);
    return rows;
}

bool CollectionFavorites::isFavorite(const QString &collection) const
{
    return std::any_of(m_favorites.cbegin(), m_favorites.cend(), [&collection](const QString &favorite) {
        return favorite.compare(collection, Qt::CaseInsensitive) == 0;
    });
}
