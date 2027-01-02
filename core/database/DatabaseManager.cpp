#include "core/database/DatabaseManager.h"

#include <QDir>
#include <QFileInfo>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <QDateTime>
#include <QSet>
#include <algorithm>
#include <QList>
#include <QPair>
#include <QVariant>
#include <QUuid>

DatabaseManager::DatabaseManager()
    : m_connectionName(QStringLiteral("foopipe_db_%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces)))
{
}

DatabaseManager::~DatabaseManager()
{
    close();
}

void DatabaseManager::close()
{
    if (m_database.isValid()) {
        if (m_database.isOpen()) {
            m_database.close();
        }
        m_database = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

bool DatabaseManager::open(const QString& databasePath)
{
    QString path = databasePath;
    if (path.isEmpty()) {
        path = QStringLiteral("./foopipe.db");
    }

    const QString absolutePath = QFileInfo(path).absoluteFilePath();
    if (m_database.isOpen()
        && QFileInfo(m_database.databaseName()).absoluteFilePath() == absolutePath) {
        return true;
    }
    if (m_database.isValid()) {
        close();
    }

    const QFileInfo fileInfo(path);
    if (!fileInfo.absoluteDir().exists()) {
        QDir dir;
        dir.mkpath(fileInfo.absolutePath());
    }

    m_database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_database.setDatabaseName(path);
    if (!m_database.open()) {
        return false;
    }

    return ensureSchema();
}

bool DatabaseManager::isOpen() const
{
    return m_database.isOpen();
}

bool DatabaseManager::setSetting(const QString& key, const QVariant& value)
{
    if (!isOpen()) {
        return false;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("INSERT INTO settings(key, value) VALUES(:key, :value) ON CONFLICT(key) DO UPDATE SET value = excluded.value"));
    query.bindValue(QStringLiteral(":key"), key);
    query.bindValue(QStringLiteral(":value"), value.toString());
    return query.exec();
}

QVariant DatabaseManager::getSetting(const QString& key, const QVariant& defaultValue) const
{
    if (!isOpen()) {
        return defaultValue;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT value FROM settings WHERE key = :key LIMIT 1"));
    query.bindValue(QStringLiteral(":key"), key);
    if (!query.exec() || !query.next()) {
        return defaultValue;
    }

    return query.value(0);
}

bool DatabaseManager::addSearchHistory(const QString& query, const QString& serviceId)
{
    if (!isOpen() || query.trimmed().isEmpty()) {
        return false;
    }

    QSqlQuery existsQuery(m_database);
    existsQuery.prepare(QStringLiteral("SELECT id FROM search_history WHERE query = :query AND service_id = :service_id LIMIT 1"));
    existsQuery.bindValue(QStringLiteral(":query"), query.trimmed());
    existsQuery.bindValue(QStringLiteral(":service_id"), serviceId);
    if (!existsQuery.exec() && existsQuery.lastError().isValid()) {
        return false;
    }
    if (existsQuery.next()) {
        return true;
    }

    QSqlQuery insertQuery(m_database);
    insertQuery.prepare(QStringLiteral("INSERT INTO search_history(query, service_id, created_at) VALUES(:query, :service_id, :created_at)"));
    insertQuery.bindValue(QStringLiteral(":query"), query.trimmed());
    insertQuery.bindValue(QStringLiteral(":service_id"), serviceId);
    insertQuery.bindValue(QStringLiteral(":created_at"), QDateTime::currentSecsSinceEpoch());
    return insertQuery.exec();
}

QStringList DatabaseManager::searchHistory() const
{
    QStringList results;
    if (!isOpen()) {
        return results;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT query FROM search_history ORDER BY created_at DESC"));
    if (!query.exec()) {
        return results;
    }

    while (query.next()) {
        const QString item = query.value(0).toString();
        if (!item.isEmpty() && !results.contains(item)) {
            results.append(item);
        }
    }

    return results;
}

bool DatabaseManager::addSubscription(const QString& serviceId, const QString& channelId, const QString& name,
                                      const QString& channelUrl, const QString& thumbnailUrl)
{
    if (!isOpen() || serviceId.isEmpty() || channelId.isEmpty()) {
        return false;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "INSERT INTO subscriptions(service_id, channel_id, name, channel_url, thumbnail_url, added_at) "
        "VALUES(:service_id, :channel_id, :name, :channel_url, :thumbnail_url, :added_at) "
        "ON CONFLICT(service_id, channel_id) DO UPDATE SET name = excluded.name, "
        "channel_url = COALESCE(NULLIF(excluded.channel_url, ''), channel_url), "
        "thumbnail_url = COALESCE(NULLIF(excluded.thumbnail_url, ''), thumbnail_url)"));
    query.bindValue(QStringLiteral(":service_id"), serviceId);
    query.bindValue(QStringLiteral(":channel_id"), channelId);
    query.bindValue(QStringLiteral(":name"), name);
    query.bindValue(QStringLiteral(":channel_url"), channelUrl);
    query.bindValue(QStringLiteral(":thumbnail_url"), thumbnailUrl);
    query.bindValue(QStringLiteral(":added_at"), QDateTime::currentSecsSinceEpoch());
    return query.exec();
}

bool DatabaseManager::isSubscribed(const QString& serviceId, const QString& channelId) const
{
    if (!isOpen() || channelId.isEmpty()) {
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT 1 FROM subscriptions WHERE service_id = :service_id AND channel_id = :channel_id"));
    query.bindValue(QStringLiteral(":service_id"), serviceId);
    query.bindValue(QStringLiteral(":channel_id"), channelId);
    return query.exec() && query.next();
}

bool DatabaseManager::setSubscriptionChecked(const QString& serviceId, const QString& channelId,
                                             qint64 checkedAt, const QString& error)
{
    if (!isOpen()) {
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE subscriptions SET last_checked_at = :checked, last_error = :error "
                                 "WHERE service_id = :service_id AND channel_id = :channel_id"));
    query.bindValue(QStringLiteral(":checked"), checkedAt);
    query.bindValue(QStringLiteral(":error"), error);
    query.bindValue(QStringLiteral(":service_id"), serviceId);
    query.bindValue(QStringLiteral(":channel_id"), channelId);
    return query.exec();
}

bool DatabaseManager::storeSubscriptionItems(const QString& serviceId, const QString& channelId,
                                             const QVariantList& items, int keep)
{
    if (!isOpen()) {
        return false;
    }
    // Undated items (YouTube fallback, newest first): a video not seen
    // before counts as published now, unless this is the channel's first
    // fetch (then no date at all, so the backlog isn't "new"). Known videos
    // keep their date. Inserted oldest first, so newer ones get higher ids.
    bool undated = false;
    for (const QVariant& value : items) {
        undated = undated || value.toMap().value(QStringLiteral("undated")).toBool();
    }
    bool channelHasItems = false;
    QSet<QString> known;
    if (undated) {
        QSqlQuery existing(m_database);
        existing.prepare(QStringLiteral(
            "SELECT media_id FROM subscription_items WHERE service_id = :service_id AND channel_id = :channel_id"));
        existing.bindValue(QStringLiteral(":service_id"), serviceId);
        existing.bindValue(QStringLiteral(":channel_id"), channelId);
        if (existing.exec()) {
            while (existing.next()) {
                known.insert(existing.value(0).toString());
            }
        }
        channelHasItems = !known.isEmpty();
    }
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QVariantList ordered = items;
    if (undated) {
        std::reverse(ordered.begin(), ordered.end());
    }

    m_database.transaction();
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "INSERT INTO subscription_items(service_id, channel_id, media_id, title, author, url, thumbnail_url, "
        "duration_seconds, published_at) VALUES(:service_id, :channel_id, :media_id, :title, :author, :url, "
        ":thumbnail_url, :duration, :published) ON CONFLICT(service_id, media_id) DO UPDATE SET "
        "title = excluded.title, author = excluded.author, url = excluded.url, "
        "thumbnail_url = excluded.thumbnail_url, duration_seconds = excluded.duration_seconds, "
        "published_at = CASE WHEN excluded.published_at > 0 THEN excluded.published_at ELSE published_at END"));
    for (const QVariant& value : ordered) {
        const QVariantMap item = value.toMap();
        qint64 published = item.value(QStringLiteral("publishedAt")).toLongLong();
        if (item.value(QStringLiteral("undated")).toBool()) {
            const bool isKnown = known.contains(item.value(QStringLiteral("mediaId")).toString());
            published = (isKnown || !channelHasItems) ? 0 : now;
        }
        query.bindValue(QStringLiteral(":service_id"), serviceId);
        query.bindValue(QStringLiteral(":channel_id"), channelId);
        query.bindValue(QStringLiteral(":media_id"), item.value(QStringLiteral("mediaId")).toString());
        query.bindValue(QStringLiteral(":title"), item.value(QStringLiteral("title")).toString());
        query.bindValue(QStringLiteral(":author"), item.value(QStringLiteral("author")).toString());
        query.bindValue(QStringLiteral(":url"), item.value(QStringLiteral("url")).toString());
        query.bindValue(QStringLiteral(":thumbnail_url"), item.value(QStringLiteral("thumbnailUrl")).toString());
        query.bindValue(QStringLiteral(":duration"), item.value(QStringLiteral("durationSeconds")).toInt());
        query.bindValue(QStringLiteral(":published"), published);
        if (!query.exec()) {
            m_database.rollback();
            return false;
        }
    }
    QSqlQuery trim(m_database);
    trim.prepare(QStringLiteral(
        "DELETE FROM subscription_items WHERE service_id = :service_id AND channel_id = :channel_id "
        "AND id NOT IN (SELECT id FROM subscription_items WHERE service_id = :service_id2 "
        "AND channel_id = :channel_id2 ORDER BY published_at DESC, id DESC LIMIT :keep)"));
    trim.bindValue(QStringLiteral(":service_id"), serviceId);
    trim.bindValue(QStringLiteral(":channel_id"), channelId);
    trim.bindValue(QStringLiteral(":service_id2"), serviceId);
    trim.bindValue(QStringLiteral(":channel_id2"), channelId);
    trim.bindValue(QStringLiteral(":keep"), keep);
    trim.exec();
    return m_database.commit();
}

QVariantList DatabaseManager::subscriptionItems(int limit) const
{
    QVariantList items;
    if (!isOpen()) {
        return items;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "SELECT i.service_id, i.channel_id, i.media_id, i.title, i.author, i.url, i.thumbnail_url, "
        "i.duration_seconds, i.published_at, s.name, COALESCE(s.added_at, 0) "
        "FROM subscription_items i JOIN subscriptions s "
        "ON s.service_id = i.service_id AND s.channel_id = i.channel_id "
        "ORDER BY i.published_at DESC, i.id DESC LIMIT :limit"));
    query.bindValue(QStringLiteral(":limit"), limit);
    if (!query.exec()) {
        return items;
    }
    while (query.next()) {
        QVariantMap item;
        item.insert(QStringLiteral("serviceId"), query.value(0).toString());
        item.insert(QStringLiteral("channelId"), query.value(1).toString());
        item.insert(QStringLiteral("id"), query.value(2).toString());
        item.insert(QStringLiteral("title"), query.value(3).toString());
        item.insert(QStringLiteral("author"), query.value(4).toString());
        item.insert(QStringLiteral("url"), query.value(5).toString());
        item.insert(QStringLiteral("thumbnailUrl"), query.value(6).toString());
        item.insert(QStringLiteral("durationSeconds"), query.value(7).toInt());
        item.insert(QStringLiteral("publishedAt"), query.value(8).toLongLong());
        item.insert(QStringLiteral("channelName"), query.value(9).toString());
        item.insert(QStringLiteral("subscribedAt"), query.value(10).toLongLong());
        item.insert(QStringLiteral("type"), QStringLiteral("video"));
        items.append(item);
    }
    return items;
}

QVariantList DatabaseManager::subscriptions() const
{
    QVariantList items;
    if (!isOpen()) {
        return items;
    }

    QSqlQuery query(m_database);
    if (!query.exec(QStringLiteral(
            "SELECT service_id, channel_id, name, COALESCE(channel_url, ''), COALESCE(thumbnail_url, ''), "
            "COALESCE(added_at, 0), COALESCE(last_checked_at, 0), COALESCE(last_error, '') "
            "FROM subscriptions ORDER BY name COLLATE NOCASE ASC"))) {
        return items;
    }
    while (query.next()) {
        QVariantMap item;
        item.insert(QStringLiteral("serviceId"), query.value(0).toString());
        item.insert(QStringLiteral("channelId"), query.value(1).toString());
        item.insert(QStringLiteral("name"), query.value(2).toString());
        item.insert(QStringLiteral("channelUrl"), query.value(3).toString());
        item.insert(QStringLiteral("thumbnailUrl"), query.value(4).toString());
        item.insert(QStringLiteral("addedAt"), query.value(5).toLongLong());
        item.insert(QStringLiteral("lastCheckedAt"), query.value(6).toLongLong());
        item.insert(QStringLiteral("lastError"), query.value(7).toString());
        items.append(item);
    }
    return items;
}

bool DatabaseManager::removeSubscription(const QString& serviceId, const QString& channelId)
{
    if (!isOpen()) {
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("DELETE FROM subscriptions WHERE service_id = :service_id AND channel_id = :channel_id"));
    query.bindValue(QStringLiteral(":service_id"), serviceId);
    query.bindValue(QStringLiteral(":channel_id"), channelId);
    if (!query.exec()) {
        return false;
    }
    QSqlQuery items(m_database);
    items.prepare(QStringLiteral("DELETE FROM subscription_items WHERE service_id = :service_id AND channel_id = :channel_id"));
    items.bindValue(QStringLiteral(":service_id"), serviceId);
    items.bindValue(QStringLiteral(":channel_id"), channelId);
    items.exec();
    return true;
}

bool DatabaseManager::createPlaylist(const QString& name)
{
    if (!isOpen() || name.trimmed().isEmpty()) {
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("INSERT INTO playlists(name, created_at) VALUES(:name, :created_at) ON CONFLICT(name) DO NOTHING"));
    query.bindValue(QStringLiteral(":name"), name.trimmed());
    query.bindValue(QStringLiteral(":created_at"), QDateTime::currentSecsSinceEpoch());
    return query.exec();
}

QVariantList DatabaseManager::playlists() const
{
    QVariantList items;
    if (!isOpen()) {
        return items;
    }

    QSqlQuery query(m_database);
    if (!query.exec(QStringLiteral(
            "SELECT p.id, p.name, (SELECT COUNT(*) FROM playlist_items i WHERE i.playlist_id = p.id) "
            "FROM playlists p ORDER BY p.created_at DESC, p.id DESC"))) {
        return items;
    }
    while (query.next()) {
        QVariantMap item;
        item.insert(QStringLiteral("id"), query.value(0).toInt());
        item.insert(QStringLiteral("name"), query.value(1).toString());
        item.insert(QStringLiteral("itemCount"), query.value(2).toInt());
        items.append(item);
    }
    return items;
}

int DatabaseManager::playlistIdByName(const QString& name) const
{
    if (!isOpen()) {
        return -1;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT id FROM playlists WHERE name = :name"));
    query.bindValue(QStringLiteral(":name"), name.trimmed());
    return query.exec() && query.next() ? query.value(0).toInt() : -1;
}

bool DatabaseManager::deletePlaylist(int playlistId)
{
    if (!isOpen()) {
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("DELETE FROM playlist_items WHERE playlist_id = :id"));
    query.bindValue(QStringLiteral(":id"), playlistId);
    if (!query.exec()) {
        return false;
    }
    query.prepare(QStringLiteral("DELETE FROM playlists WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), playlistId);
    return query.exec() && query.numRowsAffected() > 0;
}

bool DatabaseManager::addPlaylistItem(int playlistId, const QVariantMap& item)
{
    const QString serviceId = item.value(QStringLiteral("serviceId")).toString();
    const QString mediaId = item.value(QStringLiteral("mediaId")).toString();
    if (!isOpen() || serviceId.isEmpty() || mediaId.isEmpty()) {
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM playlist_items WHERE playlist_id = :playlist AND service_id = :service AND media_id = :media"));
    query.bindValue(QStringLiteral(":playlist"), playlistId);
    query.bindValue(QStringLiteral(":service"), serviceId);
    query.bindValue(QStringLiteral(":media"), mediaId);
    if (!query.exec() || !query.next() || query.value(0).toInt() > 0) {
        return false;
    }
    query.prepare(QStringLiteral("SELECT COALESCE(MAX(position), -1) + 1 FROM playlist_items WHERE playlist_id = :playlist"));
    query.bindValue(QStringLiteral(":playlist"), playlistId);
    if (!query.exec() || !query.next()) {
        return false;
    }
    const int position = query.value(0).toInt();
    query.prepare(QStringLiteral(
        "INSERT INTO playlist_items(playlist_id, position, service_id, media_id, title, author, url, thumbnail_url, duration_seconds, added_at) "
        "VALUES(:playlist, :position, :service, :media, :title, :author, :url, :thumbnail, :duration, :added)"));
    query.bindValue(QStringLiteral(":playlist"), playlistId);
    query.bindValue(QStringLiteral(":position"), position);
    query.bindValue(QStringLiteral(":service"), serviceId);
    query.bindValue(QStringLiteral(":media"), mediaId);
    query.bindValue(QStringLiteral(":title"), item.value(QStringLiteral("title")).toString());
    query.bindValue(QStringLiteral(":author"), item.value(QStringLiteral("author")).toString());
    query.bindValue(QStringLiteral(":url"), item.value(QStringLiteral("url")).toString());
    query.bindValue(QStringLiteral(":thumbnail"), item.value(QStringLiteral("thumbnailUrl")).toString());
    query.bindValue(QStringLiteral(":duration"), item.value(QStringLiteral("durationSeconds")).toInt());
    query.bindValue(QStringLiteral(":added"), QDateTime::currentSecsSinceEpoch());
    return query.exec();
}

QVariantList DatabaseManager::playlistItems(int playlistId) const
{
    QVariantList items;
    if (!isOpen()) {
        return items;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "SELECT id, service_id, media_id, title, author, url, thumbnail_url, duration_seconds "
        "FROM playlist_items WHERE playlist_id = :playlist ORDER BY position, id"));
    query.bindValue(QStringLiteral(":playlist"), playlistId);
    if (!query.exec()) {
        return items;
    }
    while (query.next()) {
        QVariantMap item;
        item.insert(QStringLiteral("itemId"), query.value(0).toInt());
        item.insert(QStringLiteral("serviceId"), query.value(1).toString());
        item.insert(QStringLiteral("id"), query.value(2).toString());
        item.insert(QStringLiteral("title"), query.value(3).toString());
        item.insert(QStringLiteral("author"), query.value(4).toString());
        item.insert(QStringLiteral("url"), query.value(5).toString());
        item.insert(QStringLiteral("thumbnailUrl"), query.value(6).toString());
        item.insert(QStringLiteral("durationSeconds"), query.value(7).toInt());
        item.insert(QStringLiteral("type"), QStringLiteral("video"));
        items.append(item);
    }
    return items;
}

bool DatabaseManager::removePlaylistItem(int itemId)
{
    if (!isOpen()) {
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT playlist_id, position FROM playlist_items WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), itemId);
    if (!query.exec() || !query.next()) {
        return false;
    }
    const int playlistId = query.value(0).toInt();
    const int position = query.value(1).toInt();
    query.prepare(QStringLiteral("DELETE FROM playlist_items WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), itemId);
    if (!query.exec()) {
        return false;
    }
    query.prepare(QStringLiteral("UPDATE playlist_items SET position = position - 1 WHERE playlist_id = :playlist AND position > :position"));
    query.bindValue(QStringLiteral(":playlist"), playlistId);
    query.bindValue(QStringLiteral(":position"), position);
    return query.exec();
}

bool DatabaseManager::movePlaylistItem(int itemId, int delta)
{
    if (!isOpen() || (delta != -1 && delta != 1)) {
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT playlist_id, position FROM playlist_items WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), itemId);
    if (!query.exec() || !query.next()) {
        return false;
    }
    const int playlistId = query.value(0).toInt();
    const int position = query.value(1).toInt();

    query.prepare(QStringLiteral("SELECT id FROM playlist_items WHERE playlist_id = :playlist AND position = :position"));
    query.bindValue(QStringLiteral(":playlist"), playlistId);
    query.bindValue(QStringLiteral(":position"), position + delta);
    if (!query.exec() || !query.next()) {
        return false; // already first or last
    }
    const int neighbourId = query.value(0).toInt();

    m_database.transaction();
    QSqlQuery update(m_database);
    update.prepare(QStringLiteral("UPDATE playlist_items SET position = :position WHERE id = :id"));
    update.bindValue(QStringLiteral(":position"), position + delta);
    update.bindValue(QStringLiteral(":id"), itemId);
    bool ok = update.exec();
    update.bindValue(QStringLiteral(":position"), position);
    update.bindValue(QStringLiteral(":id"), neighbourId);
    ok = ok && update.exec();
    if (ok) {
        m_database.commit();
    } else {
        m_database.rollback();
    }
    return ok;
}

bool DatabaseManager::saveWatchHistory(const QString& serviceId, const QString& mediaId, const QString& title, int positionSeconds)
{
    if (!isOpen() || serviceId.isEmpty() || mediaId.isEmpty()) {
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("INSERT INTO watch_history(service_id, media_id, title, position_seconds, updated_at) VALUES(:service_id, :media_id, :title, :position, :updated) ON CONFLICT(service_id, media_id) DO UPDATE SET title = excluded.title, position_seconds = excluded.position_seconds, updated_at = excluded.updated_at"));
    query.bindValue(QStringLiteral(":service_id"), serviceId);
    query.bindValue(QStringLiteral(":media_id"), mediaId);
    query.bindValue(QStringLiteral(":title"), title);
    query.bindValue(QStringLiteral(":position"), positionSeconds);
    query.bindValue(QStringLiteral(":updated"), QDateTime::currentSecsSinceEpoch());
    return query.exec();
}

bool DatabaseManager::saveWatchDetails(const QString& serviceId, const QString& mediaId, const QString& url,
                                       const QString& author, const QString& thumbnailUrl, int durationSeconds)
{
    if (!isOpen() || serviceId.isEmpty() || mediaId.isEmpty()) {
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "UPDATE watch_history SET url = COALESCE(NULLIF(:url, ''), url), author = :author, "
        "thumbnail_url = :thumbnail, duration_seconds = :duration "
        "WHERE service_id = :service_id AND media_id = :media_id"));
    query.bindValue(QStringLiteral(":url"), url);
    query.bindValue(QStringLiteral(":author"), author);
    query.bindValue(QStringLiteral(":thumbnail"), thumbnailUrl);
    query.bindValue(QStringLiteral(":duration"), durationSeconds);
    query.bindValue(QStringLiteral(":service_id"), serviceId);
    query.bindValue(QStringLiteral(":media_id"), mediaId);
    return query.exec();
}

QVariantList DatabaseManager::watchHistory() const
{
    QVariantList items;
    if (!isOpen()) {
        return items;
    }
    QSqlQuery query(m_database);
    if (!query.exec(QStringLiteral(
            "SELECT service_id, media_id, title, position_seconds, url, author, thumbnail_url, duration_seconds, updated_at "
            "FROM watch_history ORDER BY updated_at DESC"))) {
        return items;
    }
    while (query.next()) {
        QVariantMap item;
        item.insert(QStringLiteral("serviceId"), query.value(0).toString());
        item.insert(QStringLiteral("mediaId"), query.value(1).toString());
        item.insert(QStringLiteral("title"), query.value(2).toString());
        item.insert(QStringLiteral("positionSeconds"), query.value(3).toInt());
        item.insert(QStringLiteral("url"), query.value(4).toString());
        item.insert(QStringLiteral("author"), query.value(5).toString());
        item.insert(QStringLiteral("thumbnailUrl"), query.value(6).toString());
        item.insert(QStringLiteral("durationSeconds"), query.value(7).toInt());
        item.insert(QStringLiteral("updatedAt"), query.value(8).toLongLong());
        items.append(item);
    }
    return items;
}

bool DatabaseManager::removeWatchHistory(const QString& serviceId, const QString& mediaId)
{
    if (!isOpen()) {
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("DELETE FROM watch_history WHERE service_id = :service_id AND media_id = :media_id"));
    query.bindValue(QStringLiteral(":service_id"), serviceId);
    query.bindValue(QStringLiteral(":media_id"), mediaId);
    return query.exec() && query.numRowsAffected() > 0;
}

bool DatabaseManager::clearWatchHistory()
{
    if (!isOpen()) {
        return false;
    }
    QSqlQuery query(m_database);
    return query.exec(QStringLiteral("DELETE FROM watch_history"));
}

bool DatabaseManager::removeSearchHistory(const QString& searchQuery)
{
    if (!isOpen()) {
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("DELETE FROM search_history WHERE query = :query"));
    query.bindValue(QStringLiteral(":query"), searchQuery);
    return query.exec() && query.numRowsAffected() > 0;
}

bool DatabaseManager::clearSearchHistory()
{
    if (!isOpen()) {
        return false;
    }
    QSqlQuery query(m_database);
    return query.exec(QStringLiteral("DELETE FROM search_history"));
}

bool DatabaseManager::ensureSchema() const
{
    if (!isOpen()) {
        return false;
    }

    QSqlQuery query(m_database);
    const bool settingsOk = query.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS settings (key TEXT PRIMARY KEY, value TEXT)"));
    if (!settingsOk) {
        return false;
    }

    const bool historyOk = query.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS search_history (id INTEGER PRIMARY KEY AUTOINCREMENT, query TEXT NOT NULL, service_id TEXT, created_at INTEGER NOT NULL)"));
    if (!historyOk) {
        return false;
    }

    const bool subscriptionsOk = query.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS subscriptions (id INTEGER PRIMARY KEY AUTOINCREMENT, service_id TEXT NOT NULL, channel_id TEXT NOT NULL, name TEXT NOT NULL, UNIQUE(service_id, channel_id))"));
    if (!subscriptionsOk) {
        return false;
    }

    const bool playlistsOk = query.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS playlists (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL UNIQUE, created_at INTEGER NOT NULL)"));
    if (!playlistsOk) {
        return false;
    }

    const bool playlistItemsOk = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS playlist_items (id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "playlist_id INTEGER NOT NULL, position INTEGER NOT NULL, service_id TEXT NOT NULL, "
        "media_id TEXT NOT NULL, title TEXT NOT NULL, author TEXT, url TEXT, thumbnail_url TEXT, "
        "duration_seconds INTEGER NOT NULL DEFAULT 0, added_at INTEGER NOT NULL)"));
    if (!playlistItemsOk) {
        return false;
    }

    const bool watchHistoryOk = query.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS watch_history (id INTEGER PRIMARY KEY AUTOINCREMENT, service_id TEXT NOT NULL, media_id TEXT NOT NULL, title TEXT NOT NULL, position_seconds INTEGER NOT NULL DEFAULT 0, updated_at INTEGER NOT NULL, UNIQUE(service_id, media_id))"));
    if (!watchHistoryOk) {
        return false;
    }

    // Columns added in 0.1.21 so entries can be played again from the
    // history. Older databases get them here.
    QStringList existingColumns;
    if (query.exec(QStringLiteral("PRAGMA table_info(watch_history)"))) {
        while (query.next()) {
            existingColumns.append(query.value(1).toString());
        }
    }
    const QList<QPair<QString, QString>> addedColumns = {
        {QStringLiteral("url"), QStringLiteral("TEXT")},
        {QStringLiteral("author"), QStringLiteral("TEXT")},
        {QStringLiteral("thumbnail_url"), QStringLiteral("TEXT")},
        {QStringLiteral("duration_seconds"), QStringLiteral("INTEGER NOT NULL DEFAULT 0")},
    };
    for (const auto& column : addedColumns) {
        if (!existingColumns.contains(column.first)
            && !query.exec(QStringLiteral("ALTER TABLE watch_history ADD COLUMN %1 %2").arg(column.first, column.second))) {
            return false;
        }
    }

    // Subscriptions (0.2.0, docs/SUBSCRIPTIONS.md): channel details, refresh
    // state and the channels' latest videos.
    QStringList subscriptionColumns;
    if (query.exec(QStringLiteral("PRAGMA table_info(subscriptions)"))) {
        while (query.next()) {
            subscriptionColumns.append(query.value(1).toString());
        }
    }
    const QList<QPair<QString, QString>> addedSubscriptionColumns = {
        {QStringLiteral("channel_url"), QStringLiteral("TEXT")},
        {QStringLiteral("thumbnail_url"), QStringLiteral("TEXT")},
        {QStringLiteral("added_at"), QStringLiteral("INTEGER NOT NULL DEFAULT 0")},
        {QStringLiteral("last_checked_at"), QStringLiteral("INTEGER NOT NULL DEFAULT 0")},
        {QStringLiteral("last_error"), QStringLiteral("TEXT")},
    };
    for (const auto& column : addedSubscriptionColumns) {
        if (!subscriptionColumns.contains(column.first)
            && !query.exec(QStringLiteral("ALTER TABLE subscriptions ADD COLUMN %1 %2").arg(column.first, column.second))) {
            return false;
        }
    }
    return query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS subscription_items (id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "service_id TEXT NOT NULL, channel_id TEXT NOT NULL, media_id TEXT NOT NULL, title TEXT NOT NULL, "
        "author TEXT, url TEXT, thumbnail_url TEXT, duration_seconds INTEGER NOT NULL DEFAULT 0, "
        "published_at INTEGER NOT NULL DEFAULT 0, UNIQUE(service_id, media_id))"));
}
