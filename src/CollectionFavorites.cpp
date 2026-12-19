#include "CollectionFavorites.h"

#include <algorithm>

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
