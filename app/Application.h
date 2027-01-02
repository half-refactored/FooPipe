#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariant>
#include <QVariantList>
#include <atomic>
#include <thread>

#include "core/database/DatabaseManager.h"
#include "core/downloads/DownloadManager.h"
#include "core/extraction/ServiceRegistry.h"
#include "core/networking/HttpClient.h"
#include "core/playback/PlaybackEngine.h"
#include "services/bandcamp/BandcampService.h"
#include "services/mediaccc/MediaCCCService.h"
#include "services/peertube/PeerTubeService.h"
#include "services/soundcloud/SoundCloudService.h"
#include "services/youtube/YouTubeService.h"
#include "services/youtube_music/YouTubeMusicService.h"

class FooPipeApplication : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString appName READ appName CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString status READ status WRITE setStatus NOTIFY statusChanged)
    Q_PROPERTY(QString playbackSource READ playbackSource NOTIFY playbackSourceChanged)
    Q_PROPERTY(int playbackState READ playbackState NOTIFY playbackStateChanged)
    Q_PROPERTY(QStringList availableServices READ availableServices CONSTANT)
    Q_PROPERTY(QVariantList serviceCatalog READ serviceCatalog NOTIFY serviceCatalogChanged)
    Q_PROPERTY(QStringList recentSearches READ recentSearches NOTIFY recentSearchesChanged)
    Q_PROPERTY(int pendingDownloadCount READ pendingDownloadCount NOTIFY pendingDownloadCountChanged)
    Q_PROPERTY(QVariantList downloadTasks READ downloadTasks NOTIFY pendingDownloadCountChanged)
    Q_PROPERTY(bool workInProgress READ workInProgress NOTIFY workInProgressChanged)
    Q_PROPERTY(QVariantMap extractedVideo READ extractedVideo NOTIFY extractedVideoChanged)
    Q_PROPERTY(QVariantList feedResults READ feedResults NOTIFY feedResultsChanged)
    Q_PROPERTY(QVariantList subscriptions READ subscriptions NOTIFY subscriptionsChanged)
    // Latest videos of the subscribed channels, newest first, each with isNew.
    Q_PROPERTY(QVariantList subscriptionFeed READ subscriptionFeed NOTIFY subscriptionFeedChanged)
    Q_PROPERTY(int newSubscriptionCount READ newSubscriptionCount NOTIFY subscriptionFeedChanged)
    Q_PROPERTY(bool subscriptionsRefreshing READ subscriptionsRefreshing NOTIFY subscriptionsRefreshingChanged)
    // Unix seconds of the last finished refresh, 0 if never.
    Q_PROPERTY(double subscriptionsCheckedAt READ subscriptionsCheckedAt NOTIFY subscriptionFeedChanged)
    Q_PROPERTY(QVariantList playlists READ playlists NOTIFY playlistsChanged)
    Q_PROPERTY(QVariantList watchHistory READ watchHistory NOTIFY watchHistoryChanged)
    Q_PROPERTY(int playbackPosition READ playbackPosition NOTIFY playbackPositionChanged)
    // The tracks of the album that is playing (Bandcamp), empty otherwise.
    Q_PROPERTY(QVariantList playingTracks READ playingTracks NOTIFY playingTracksChanged)
    Q_PROPERTY(int currentTrack READ currentTrack NOTIFY playingTracksChanged)

public:
    explicit FooPipeApplication(QObject* parent = nullptr);
    ~FooPipeApplication() override;

    QString appName() const;
    QString version() const;
    QString status() const;
    QString playbackSource() const;
    int playbackState() const;
    QStringList availableServices() const;
    QVariantList serviceCatalog() const;
    QStringList recentSearches() const;

    bool openDatabase(const QString& databasePath = QString());
    Q_INVOKABLE bool setSetting(const QString& key, const QVariant& value);
    // Drops the result of a playback request that is still loading.
    Q_INVOKABLE void cancelPendingPlayback();
    // Files in the downloads folder: name, path, sizeBytes, modified.
    Q_INVOKABLE QVariantList downloadedFiles() const;
    Q_INVOKABLE bool playLocalFile(const QString& path);
    // Deletes a file, but only one inside the downloads folder.
    Q_INVOKABLE bool deleteDownloadedFile(const QString& path);
    Q_INVOKABLE QVariant getSetting(const QString& key, const QVariant& defaultValue = QVariant()) const;
    Q_INVOKABLE bool saveSearch(const QString& query, const QString& serviceId = QStringLiteral("soundcloud"));
    bool supportsSearch(const QString& serviceId) const;
    Q_INVOKABLE QVariantList search(const QString& serviceId, const QString& query, const QUrl& endpointOverride = QUrl());
    Q_INVOKABLE QVariantMap extractVideo(const QString& serviceId, const QString& mediaId, const QUrl& endpointOverride = QUrl());
    Q_INVOKABLE bool playMedia(const QString& serviceId, const QString& mediaId, const QUrl& endpointOverride = QUrl());
    Q_INVOKABLE bool downloadMedia(const QString& serviceId, const QString& mediaId, const QString& fileName = QStringLiteral("download.mp3"), const QUrl& endpointOverride = QUrl());
    Q_INVOKABLE void pausePlayback();
    Q_INVOKABLE void stopPlayback();
    Q_INVOKABLE void clearCompletedDownloads();
    Q_INVOKABLE bool cancelDownload(const QString& taskId);
    Q_INVOKABLE bool pauseDownload(const QString& taskId);
    Q_INVOKABLE bool resumeDownload(const QString& taskId);
    // page > 1 appends the next page of results (duplicates left out) and
    // reports how many were new with feedPageLoaded.
    // Fetch a selected video's streams in the background, so Play starts
    // faster (#54). Only the latest selection is kept.
    Q_INVOKABLE void prefetchMedia(const QString& serviceId, const QString& mediaId, const QString& mediaUrl);
    // A YouTube, media.ccc, PeerTube, SoundCloud or Bandcamp link as a
    // result map (id, url, serviceId, type) to play; empty if not supported
    // (#57, links opened from other apps).
    Q_INVOKABLE QVariantMap mediaForUrl(const QString& url) const;
    Q_INVOKABLE void searchAsync(const QString& serviceId, const QString& query, int page = 1);
    Q_INVOKABLE bool addSubscription(const QString& serviceId, const QString& channelId, const QString& name);
    Q_INVOKABLE bool removeSubscription(const QString& serviceId, const QString& channelId);
    // Subscriptions (docs/SUBSCRIPTIONS.md).
    Q_INVOKABLE bool supportsSubscriptions(const QString& serviceId) const;
    Q_INVOKABLE bool subscribe(const QString& serviceId, const QString& channelId, const QString& name,
                               const QString& channelUrl, const QString& thumbnailUrl);
    Q_INVOKABLE bool unsubscribe(const QString& serviceId, const QString& channelId);
    Q_INVOKABLE bool isSubscribed(const QString& serviceId, const QString& channelId) const;
    // Loads the channels' latest videos in the background. Without force it
    // does nothing if the last refresh is less than 15 minutes old.
    Q_INVOKABLE void refreshSubscriptions(bool force = false);
    // Everything published so far no longer counts as new.
    Q_INVOKABLE void markSubscriptionsSeen();
    Q_INVOKABLE bool createPlaylist(const QString& name);
    Q_INVOKABLE bool deletePlaylist(int playlistId);
    // media: a feed result map (id, title, author, url, thumbnailUrl,
    // durationSeconds) plus serviceId. playlistId < 0 with newPlaylistName
    // creates the playlist first. Returns "added", "duplicate" or "failed".
    Q_INVOKABLE QString addToPlaylist(int playlistId, const QVariantMap& media,
                                      const QString& newPlaylistName = QString());
    Q_INVOKABLE QVariantList playlistItems(int playlistId) const;
    Q_INVOKABLE bool removePlaylistItem(int playlistId, int itemId);
    Q_INVOKABLE bool movePlaylistItem(int playlistId, int itemId, int delta);
    Q_INVOKABLE bool removeWatchHistoryItem(const QString& serviceId, const QString& mediaId);
    Q_INVOKABLE bool clearWatchHistory();
    Q_INVOKABLE bool removeRecentSearch(const QString& query);
    Q_INVOKABLE bool clearSearchHistory();
    Q_INVOKABLE bool saveWatchPosition(const QString& serviceId, const QString& mediaId, const QString& title, int positionSeconds);
    int playbackPosition() const;
    QVariantList playingTracks() const { return m_playingTracks; }
    int currentTrack() const { return m_currentTrack; }
    // Play track "index" of the playing album; false if there is none.
    Q_INVOKABLE bool playTrack(int index);
    Q_INVOKABLE void extractVideoAsync(const QString& serviceId, const QString& mediaId, const QString& mediaUrl = QString());
    Q_INVOKABLE void playMediaAsync(const QString& serviceId, const QString& mediaId, const QString& mediaUrl = QString());
    Q_INVOKABLE void resumePlayback();
    // Plays the extracted media's audio stream instead of the video.
    Q_INVOKABLE bool playAudioOnly();
    Q_INVOKABLE bool downloadUrl(const QString& url, const QString& fileName);
    int pendingDownloadCount() const;
    QVariantList downloadTasks() const;
    bool workInProgress() const;
    QVariantMap extractedVideo() const;
    QVariantList feedResults() const;
    QVariantList subscriptions() const;
    QVariantList subscriptionFeed() const;
    int newSubscriptionCount() const;
    bool subscriptionsRefreshing() const;
    double subscriptionsCheckedAt() const;
    QVariantList playlists() const;
    QVariantList watchHistory() const;

public slots:
    void setStatus(const QString& status);

signals:
    void statusChanged();
    void playbackSourceChanged();
    void playingTracksChanged();
    void playbackStateChanged();
    void serviceCatalogChanged();
    void recentSearchesChanged();
    void pendingDownloadCountChanged();
    void workInProgressChanged();
    void extractedVideoChanged();
    void feedResultsChanged();
    void feedPageLoaded(int page, int added);
    void subscriptionsChanged();
    void subscriptionFeedChanged();
    void subscriptionsRefreshingChanged();
    void playlistsChanged();
    void playlistItemsChanged(int playlistId);
    void watchHistoryChanged();
    void playbackPositionChanged();

private:
    void initializeServices();
    void refreshRecentSearches();
    // Reads the stored subscription videos and marks the new ones.
    void reloadSubscriptionFeed();

    QString m_appName;
    QString m_version;
    QString m_status;
    DatabaseManager m_database;
    QStringList m_recentSearches;
    PlaybackEngine m_playbackEngine;
    DownloadManager m_downloadManager;
    ServiceRegistry m_serviceRegistry;
    SoundCloudService m_soundCloudService;
    PeerTubeService m_peerTubeService;
    BandcampService m_bandcampService;
    MediaCCCService m_mediaCccService;
    YouTubeService m_youTubeService;
    YouTubeMusicService m_youTubeMusicService;
    std::atomic<bool> m_workInProgress{false};
    // Background jobs take seconds (yt-dlp). Each request gets a number; a
    // finished job whose number is no longer the latest is discarded, so a
    // slow earlier request cannot replace what the user picked later.
    // Only touched on the GUI thread.
    int m_playRequestId = 0;
    int m_extractRequestId = 0;
    int m_searchRequestId = 0;
    // After extraction: choose the stream (quality, audio only), check the
    // media.ccc mirror, then beginPlayback.
    void continuePlayback(const QVariantMap& video, const QString& serviceId,
        const QString& mediaId, const QString& mediaUrl, int request);
    // Prefetch state (#54), GUI thread only.
    QString m_prefetchKey;
    QVariantMap m_prefetchedVideo;
    qint64 m_prefetchedAt = 0;
    bool m_prefetchInFlight = false;
    int m_prefetchWaitingRequest = 0;
    QStringList m_prefetchWaitingMedia;
    // Sets the chosen stream as source, starts it and records the history.
    void beginPlayback(const QString& sourceUrl, const QVariantMap& video,
        const QString& serviceId, const QString& mediaId, const QString& mediaUrl);
    QVariantMap m_extractedVideo;
    QVariantList m_playingTracks;
    int m_currentTrack = 0;
    int m_playbackPosition = 0;
    QVariantList m_feedResults;
    QVariantList m_subscriptionFeed;
    int m_newSubscriptionCount = 0;
    bool m_subscriptionsRefreshing = false;
};
