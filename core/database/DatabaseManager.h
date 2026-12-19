#pragma once

#include <QtSql/QSqlDatabase>
#include <QVariant>
#include <QStringList>
#include <QVariantList>

class DatabaseManager
{
public:
    DatabaseManager();
    ~DatabaseManager();

    bool open(const QString& databasePath = QString());
    void close();
    bool isOpen() const;

    bool setSetting(const QString& key, const QVariant& value);
    QVariant getSetting(const QString& key, const QVariant& defaultValue = QVariant()) const;

    bool addSearchHistory(const QString& query, const QString& serviceId);
    QStringList searchHistory() const;
    bool removeSearchHistory(const QString& query);
    bool clearSearchHistory();

    bool addSubscription(const QString& serviceId, const QString& channelId, const QString& name,
                         const QString& channelUrl = QString(), const QString& thumbnailUrl = QString());
    // serviceId, channelId, name, channelUrl, thumbnailUrl, addedAt,
    // lastCheckedAt, lastError; sorted by name.
    QVariantList subscriptions() const;
    bool isSubscribed(const QString& serviceId, const QString& channelId) const;
    // Also removes the channel's stored videos.
    bool removeSubscription(const QString& serviceId, const QString& channelId);
    bool setSubscriptionChecked(const QString& serviceId, const QString& channelId,
                                qint64 checkedAt, const QString& error);
    // Stores a channel's latest videos (items: mediaId, title, author, url,
    // thumbnailUrl, durationSeconds, publishedAt) and keeps the newest
    // "keep" per channel.
    bool storeSubscriptionItems(const QString& serviceId, const QString& channelId,
                                const QVariantList& items, int keep = 30);
    // Videos of all subscribed channels, newest first, with the channel's
    // name and addedAt.
    QVariantList subscriptionItems(int limit = 200) const;

    bool createPlaylist(const QString& name);
    // id, name and itemCount of every playlist, newest first.
    QVariantList playlists() const;
    int playlistIdByName(const QString& name) const;
    bool deletePlaylist(int playlistId);

    // item: serviceId, mediaId, title, author, url, thumbnailUrl,
    // durationSeconds. Returns false if the media is already in the playlist.
    bool addPlaylistItem(int playlistId, const QVariantMap& item);
    // Items in play order, each with its row id as "itemId".
    QVariantList playlistItems(int playlistId) const;
    bool removePlaylistItem(int itemId);
    // delta -1 moves the item up one place, +1 down.
    bool movePlaylistItem(int itemId, int delta);

    bool saveWatchHistory(const QString& serviceId, const QString& mediaId, const QString& title, int positionSeconds);
    // Details needed to play an entry again from the history.
    bool saveWatchDetails(const QString& serviceId, const QString& mediaId, const QString& url,
                          const QString& author, const QString& thumbnailUrl, int durationSeconds);
    QVariantList watchHistory() const;
    bool removeWatchHistory(const QString& serviceId, const QString& mediaId);
    bool clearWatchHistory();

private:
    bool ensureSchema() const;

    mutable QSqlDatabase m_database;
    QString m_connectionName;
};
