#include "Application.h"

#include "core/networking/MirrorResolver.h"
#include "core/networking/NetworkErrors.h"
#include "core/playback/StreamSelection.h"
#include "core/extraction/YtDlpRunner.h"
#include "core/subscriptions/SubscriptionFeeds.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QSet>
#include <QTimer>
#include <QUrlQuery>
#include <algorithm>
#include <thread>

namespace
{
QUrl serviceSearchUrl(const QString& serviceId, const QString& query, QUrl requestUrl = QUrl(), int page = 1)
{
    if (requestUrl.isEmpty()) {
        if (serviceId == QStringLiteral("peertube")) {
            requestUrl = QUrl(QStringLiteral("https://peertube.tv/api/v1/search/videos"));
        } else if (serviceId == QStringLiteral("bandcamp")) {
            // One page only; later pages repeat it and add nothing.
            return BandcampService::searchUrl(query);
        } else if (serviceId == QStringLiteral("mediaccc")) {
            requestUrl = query.compare(QStringLiteral("recent"), Qt::CaseInsensitive) == 0
                ? QUrl(QStringLiteral("https://api.media.ccc.de/public/events/recent"))
                : QUrl(QStringLiteral("https://api.media.ccc.de/public/events/search"));
        }
    }

    QUrlQuery queryBuilder;
    if (serviceId == QStringLiteral("peertube")) {
        if (query.compare(QStringLiteral("recent"), Qt::CaseInsensitive) == 0) {
            queryBuilder.addQueryItem(QStringLiteral("sort"), QStringLiteral("-publishedAt"));
        } else {
            queryBuilder.addQueryItem(QStringLiteral("search"), query);
        }
        queryBuilder.addQueryItem(QStringLiteral("count"), QStringLiteral("20"));
        if (page > 1) {
            queryBuilder.addQueryItem(QStringLiteral("start"), QString::number((page - 1) * 20));
        }
    } else if (serviceId == QStringLiteral("mediaccc")) {
        if (query.compare(QStringLiteral("recent"), Qt::CaseInsensitive) != 0) {
            queryBuilder.addQueryItem(QStringLiteral("q"), query);
        }
        if (page > 1) {
            queryBuilder.addQueryItem(QStringLiteral("page"), QString::number(page));
        }
    } else if (serviceId != QStringLiteral("soundcloud")) {
        queryBuilder.addQueryItem(QStringLiteral("q"), query);
        if (page > 1) {
            queryBuilder.addQueryItem(QStringLiteral("page"), QString::number(page));
        }
    }
    requestUrl.setQuery(queryBuilder);
    return requestUrl;
}

// What to extract: usually the page URL, but Bandcamp releases by their
// API ID (its pages show scripts a bot check).
QString extractionTarget(const QString& serviceId, const QString& mediaId, const QString& mediaUrl)
{
    if (serviceId == QStringLiteral("bandcamp") && BandcampService::isMediaId(mediaId)) {
        return mediaId;
    }
    return mediaUrl.isEmpty() ? mediaId : mediaUrl;
}
}

FooPipeApplication::~FooPipeApplication()
{
    m_database.close();
}

FooPipeApplication::FooPipeApplication(QObject* parent)
    : QObject(parent)
    , m_appName(QStringLiteral("FooPipe"))
    , m_version(QStringLiteral("0.2.3"))
    , m_status(QStringLiteral("Ready"))
{
    initializeServices();
    connect(&m_downloadManager, &DownloadManager::taskChanged, this, [this]() {
        emit pendingDownloadCountChanged();
    });

    const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString databasePath = appData.isEmpty() ? QStringLiteral("./foopipe.db") : appData + QStringLiteral("/foopipe.db");
    openDatabase(databasePath);
    if (getSetting(QStringLiteral("theme")).isNull()) {
        setSetting(QStringLiteral("theme"), QStringLiteral("light"));
    }
    refreshRecentSearches();
    reloadSubscriptionFeed();
    // New videos of subscribed channels: check a few seconds after the start
    // if the last check is more than an hour old.
    QTimer::singleShot(4000, this, [this]() {
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        if (now - static_cast<qint64>(subscriptionsCheckedAt()) > 3600) {
            refreshSubscriptions(true);
        }
    });
}

QString FooPipeApplication::appName() const
{
    return m_appName;
}

QString FooPipeApplication::version() const
{
    return m_version;
}

QString FooPipeApplication::status() const
{
    return m_status;
}

QString FooPipeApplication::playbackSource() const
{
    return m_playbackEngine.source();
}

int FooPipeApplication::playbackState() const
{
    return static_cast<int>(m_playbackEngine.state());
}

QStringList FooPipeApplication::availableServices() const
{
    return m_serviceRegistry.serviceIds();
}

QVariantList FooPipeApplication::serviceCatalog() const
{
    QVariantList catalog;
    const QStringList ids = m_serviceRegistry.serviceIds();
    for (const QString& id : ids) {
        ServiceInterface* service = m_serviceRegistry.service(id);
        if (!service) {
            continue;
        }

        QVariantMap entry;
        entry.insert(QStringLiteral("id"), service->serviceId());
        entry.insert(QStringLiteral("name"), service->serviceName());
        entry.insert(QStringLiteral("supportsSearch"), service->supportsSearch());
        entry.insert(QStringLiteral("supportsVideoDetails"), service->supportsVideoDetails());
        entry.insert(QStringLiteral("supportsStreamExtraction"), service->supportsStreamExtraction());
        catalog.append(entry);
    }

    return catalog;
}

QStringList FooPipeApplication::recentSearches() const
{
    return m_recentSearches;
}

bool FooPipeApplication::openDatabase(const QString& databasePath)
{
    const bool opened = m_database.open(databasePath);
    if (opened) {
        refreshRecentSearches();
    }
    return opened;
}

bool FooPipeApplication::setSetting(const QString& key, const QVariant& value)
{
    if (!m_database.isOpen()) {
        return false;
    }
    if (key == QStringLiteral("uiScale")) {
        // main.cpp needs it before the app (and the database) exists.
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
        QDir().mkpath(dir);
        QFile file(dir + QStringLiteral("/ui-scale"));
        if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            file.write(value.toString().toUtf8());
        }
    }
    return m_database.setSetting(key, value);
}

QVariant FooPipeApplication::getSetting(const QString& key, const QVariant& defaultValue) const
{
    if (!m_database.isOpen()) {
        return defaultValue;
    }
    return m_database.getSetting(key, defaultValue);
}

bool FooPipeApplication::saveSearch(const QString& query, const QString& serviceId)
{
    if (query.trimmed().isEmpty()) {
        return false;
    }
    if (!getSetting(QStringLiteral("saveSearchHistory"), true).toBool()) {
        return false;
    }

    const bool saved = m_database.addSearchHistory(query.trimmed(), serviceId);
    if (saved) {
        refreshRecentSearches();
    }
    return saved;
}

bool FooPipeApplication::supportsSearch(const QString& serviceId) const
{
    ServiceInterface* service = m_serviceRegistry.service(serviceId);
    return service != nullptr && service->supportsSearch();
}

QVariantList FooPipeApplication::search(const QString& serviceId, const QString& query, const QUrl& endpointOverride)
{
    if (query.trimmed().isEmpty() || !supportsSearch(serviceId)) {
        return {};
    }

    ServiceInterface* service = m_serviceRegistry.service(serviceId);
    if (!service) {
        return {};
    }

    if (serviceId == QStringLiteral("youtube") || serviceId == QStringLiteral("youtube_music")
        || (serviceId == QStringLiteral("soundcloud") && endpointOverride.isEmpty())) {
        QList<SearchResult> parsedResults;
        QString errorMessage;
        bool succeeded = false;
        if (serviceId == QStringLiteral("youtube")) {
            succeeded = m_youTubeService.search(query.trimmed(), parsedResults, &errorMessage);
        } else if (serviceId == QStringLiteral("soundcloud")) {
            succeeded = m_soundCloudService.search(query.trimmed(), parsedResults, &errorMessage);
        } else {
            m_status = QStringLiteral("YouTube Music live feed is not implemented yet");
            emit statusChanged();
            return {};
        }

        if (!succeeded) {
            m_status = serviceId + QStringLiteral(" search failed: ") + errorMessage;
            emit statusChanged();
            return {};
        }

        QVariantList results;
        for (const SearchResult& result : parsedResults) {
            QVariantMap map;
            map.insert(QStringLiteral("id"), result.id);
            map.insert(QStringLiteral("title"), result.title);
            map.insert(QStringLiteral("author"), result.author);
            map.insert(QStringLiteral("type"), result.type);
            map.insert(QStringLiteral("url"), result.url.toString());
            map.insert(QStringLiteral("thumbnailUrl"), result.thumbnailUrl.toString());
            map.insert(QStringLiteral("durationSeconds"), result.durationSeconds);
            map.insert(QStringLiteral("channelId"), result.channelId);
            map.insert(QStringLiteral("channelName"), result.channelName);
            map.insert(QStringLiteral("channelUrl"), result.channelUrl);
            results.append(map);
        }
        if (!results.isEmpty()) {
            saveSearch(query.trimmed(), serviceId);
        }
        return results;
    }

    const QUrl requestUrl = serviceSearchUrl(serviceId, query.trimmed(), endpointOverride);
    if (requestUrl.isEmpty()) {
        return {};
    }

    HttpClient client;
    HttpRequestResult response = client.fetch(requestUrl);

    QList<SearchResult> parsedResults;
    if (!response.ok || !service->parseSearch(response.body, parsedResults)) {
        m_status = QStringLiteral("Search failed: %1").arg(response.errorString.isEmpty() ? QStringLiteral("network error") : response.errorString);
        emit statusChanged();
        return {};
    }

    QVariantList results;
    for (const SearchResult& result : parsedResults) {
        QVariantMap map;
        map.insert(QStringLiteral("id"), result.id);
        map.insert(QStringLiteral("title"), result.title);
        map.insert(QStringLiteral("author"), result.author);
        map.insert(QStringLiteral("type"), result.type);
        map.insert(QStringLiteral("url"), result.url.toString());
        map.insert(QStringLiteral("thumbnailUrl"), result.thumbnailUrl.toString());
        map.insert(QStringLiteral("durationSeconds"), result.durationSeconds);
        map.insert(QStringLiteral("channelId"), result.channelId);
        map.insert(QStringLiteral("channelName"), result.channelName);
        map.insert(QStringLiteral("channelUrl"), result.channelUrl);
        results.append(map);
    }

    if (!results.isEmpty()) {
        saveSearch(query.trimmed(), serviceId);
    }

    return results;
}

QVariantMap FooPipeApplication::extractVideo(const QString& serviceId, const QString& mediaId, const QUrl& endpointOverride)
{
    QVariantMap result;
    if (mediaId.isEmpty()) {
        return result;
    }

    if (serviceId == QStringLiteral("bandcamp")) {
        QUrl detailsUrl = endpointOverride.isEmpty()
            ? BandcampService::albumDetailsUrl(mediaId) : endpointOverride;
        // An artist: play the newest release.
        const QUrl artistUrl = BandcampService::artistDetailsUrl(mediaId);
        if (detailsUrl.isEmpty() && !artistUrl.isEmpty()) {
            HttpClient client;
            const HttpRequestResult response = client.fetch(artistUrl);
            QList<SearchResult> releases;
            if (!response.ok) {
                result.insert(QStringLiteral("error"), foopipe::net::friendlyError(response.errorString));
                return result;
            }
            if (!foopipe::subs::parseBandcampDiscography(response.body, releases)) {
                result.insert(QStringLiteral("error"), QStringLiteral("This Bandcamp artist has no releases"));
                return result;
            }
            detailsUrl = BandcampService::albumDetailsUrl(releases.first().id);
        }
        if (!detailsUrl.isEmpty()) {
            HttpClient client;
            const HttpRequestResult response = client.fetch(detailsUrl);
            Video video;
            if (!response.ok) {
                result.insert(QStringLiteral("error"), foopipe::net::friendlyError(response.errorString));
                return result;
            }
            if (!m_bandcampService.parseAlbum(response.body, video)) {
                result.insert(QStringLiteral("error"), QStringLiteral("Bandcamp has no playable tracks for this release"));
                return result;
            }
            result.insert(QStringLiteral("id"), mediaId);
            result.insert(QStringLiteral("title"), video.title);
            result.insert(QStringLiteral("author"), video.author);
            result.insert(QStringLiteral("channelId"), video.channelId);
            result.insert(QStringLiteral("durationSeconds"), video.durationSeconds);
            result.insert(QStringLiteral("thumbnailUrl"), video.thumbnailUrl.toString());
            QVariantList audioStreams;
            for (const AudioStream& stream : video.audioStreams) {
                QVariantMap map;
                map.insert(QStringLiteral("id"), stream.id);
                map.insert(QStringLiteral("title"), stream.title);
                map.insert(QStringLiteral("mimeType"), stream.mimeType);
                map.insert(QStringLiteral("extension"), stream.extension);
                map.insert(QStringLiteral("url"), stream.url);
                map.insert(QStringLiteral("bitrate"), stream.bitrate);
                map.insert(QStringLiteral("durationSeconds"), stream.durationSeconds);
                audioStreams.append(map);
            }
            result.insert(QStringLiteral("audioStreams"), audioStreams);
            // An album: the player goes through all tracks, in order.
            if (audioStreams.size() > 1) {
                result.insert(QStringLiteral("tracks"), audioStreams);
            }
            return result;
        }
    }

    const bool isMediaUrl = mediaId.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)
        || mediaId.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive);
    if (serviceId == QStringLiteral("youtube") || isMediaUrl) {
        Video video;
        QString errorMessage;
        const QString mediaUrl = isMediaUrl
            ? mediaId
            : QStringLiteral("https://www.youtube.com/watch?v=") + mediaId;
        m_youTubeService.extractMediaUrl(mediaUrl, video, &errorMessage);
        if (video.id.isEmpty()) {
            if (!errorMessage.isEmpty()) {
                result.insert(QStringLiteral("error"), errorMessage);
            }
            return result;
        }

        result.insert(QStringLiteral("id"), video.id);
        result.insert(QStringLiteral("title"), video.title);
        result.insert(QStringLiteral("author"), video.author);
        result.insert(QStringLiteral("channelId"), video.channelId);
        result.insert(QStringLiteral("durationSeconds"), video.durationSeconds);
        result.insert(QStringLiteral("thumbnailUrl"), video.thumbnailUrl.toString());

        QVariantList audioStreams;
        for (const AudioStream& stream : video.audioStreams) {
            QVariantMap map;
            map.insert(QStringLiteral("id"), stream.id);
            map.insert(QStringLiteral("title"), stream.title);
            map.insert(QStringLiteral("mimeType"), stream.mimeType);
            map.insert(QStringLiteral("codec"), stream.codec);
            map.insert(QStringLiteral("extension"), stream.extension);
            map.insert(QStringLiteral("protocol"), stream.protocol);
            map.insert(QStringLiteral("url"), stream.url);
            map.insert(QStringLiteral("bitrate"), stream.bitrate);
            map.insert(QStringLiteral("sizeBytes"), stream.sizeBytes);
            map.insert(QStringLiteral("sizeIsApproximate"), stream.sizeIsApproximate);
            map.insert(QStringLiteral("durationSeconds"), stream.durationSeconds);
            audioStreams.append(map);
        }
        result.insert(QStringLiteral("audioStreams"), audioStreams);

        QVariantList videoStreams;
        for (const VideoStream& stream : video.videoStreams) {
            QVariantMap map;
            map.insert(QStringLiteral("id"), stream.id);
            map.insert(QStringLiteral("title"), stream.title);
            map.insert(QStringLiteral("mimeType"), stream.mimeType);
            map.insert(QStringLiteral("videoCodec"), stream.videoCodec);
            map.insert(QStringLiteral("audioCodec"), stream.audioCodec);
            map.insert(QStringLiteral("extension"), stream.extension);
            map.insert(QStringLiteral("protocol"), stream.protocol);
            map.insert(QStringLiteral("url"), stream.url);
            map.insert(QStringLiteral("width"), stream.width);
            map.insert(QStringLiteral("height"), stream.height);
            map.insert(QStringLiteral("bitrate"), stream.bitrate);
            map.insert(QStringLiteral("fps"), stream.fps);
            map.insert(QStringLiteral("sizeBytes"), stream.sizeBytes);
            map.insert(QStringLiteral("sizeIsApproximate"), stream.sizeIsApproximate);
            map.insert(QStringLiteral("hasAudio"), stream.hasAudio);
            videoStreams.append(map);
        }
        result.insert(QStringLiteral("videoStreams"), videoStreams);
        return result;
    }

    if (serviceId != QStringLiteral("soundcloud") || mediaId.isEmpty()) {
        return result;
    }

    QByteArray payload;
    QUrl requestUrl = endpointOverride;
    if (requestUrl.isEmpty()) {
        requestUrl = QUrl(QString(QStringLiteral("https://api.soundcloud.com/tracks/%1")).arg(mediaId));
    }

    if (!requestUrl.isEmpty()) {
        HttpClient client;
        HttpRequestResult response = client.fetch(requestUrl);
        if (response.ok) {
            payload = response.body;
        }
    }

    if (endpointOverride.isEmpty() && payload.isEmpty()) {
        const QString soundcloudUrl = QStringLiteral("https://api.soundcloud.com/tracks/") + mediaId;
        requestUrl = QUrl(soundcloudUrl);
        HttpClient client;
        HttpRequestResult response = client.fetch(requestUrl);
        if (response.ok) {
            payload = response.body;
        }
    }

    if (payload.isEmpty()) {
        return result;
    }

    SoundCloudService service;
    Video video;
    if (!service.parseTrack(payload, video)) {
        return result;
    }

    result.insert(QStringLiteral("id"), video.id);
    result.insert(QStringLiteral("title"), video.title);
    result.insert(QStringLiteral("author"), video.author);
    result.insert(QStringLiteral("durationSeconds"), video.durationSeconds);
    result.insert(QStringLiteral("thumbnailUrl"), video.thumbnailUrl.toString());

    QVariantList audioStreams;
    for (const AudioStream& stream : video.audioStreams) {
        QVariantMap map;
        map.insert(QStringLiteral("id"), stream.id);
        map.insert(QStringLiteral("title"), stream.title);
        map.insert(QStringLiteral("mimeType"), stream.mimeType);
        map.insert(QStringLiteral("url"), stream.url);
        map.insert(QStringLiteral("bitrate"), stream.bitrate);
        map.insert(QStringLiteral("durationSeconds"), stream.durationSeconds);
        audioStreams.append(map);
    }
    result.insert(QStringLiteral("audioStreams"), audioStreams);
    return result;
}

bool FooPipeApplication::playMedia(const QString& serviceId, const QString& mediaId, const QUrl& endpointOverride)
{
    const QVariantMap video = extractVideo(serviceId, mediaId, endpointOverride);
    const QVariantList streams = video.value(QStringLiteral("audioStreams")).toList();
    if (streams.isEmpty()) {
        return false;
    }

    const QVariantMap firstStream = streams.first().toMap();
    const QString sourceUrl = firstStream.value(QStringLiteral("url")).toString();
    if (sourceUrl.isEmpty()) {
        return false;
    }

    m_playbackEngine.setSource(sourceUrl);
    m_playbackEngine.play();
    emit playbackSourceChanged();
    emit playbackStateChanged();
    return true;
}

bool FooPipeApplication::downloadMedia(const QString& serviceId, const QString& mediaId, const QString& fileName, const QUrl& endpointOverride)
{
    const QVariantMap video = extractVideo(serviceId, mediaId, endpointOverride);
    const QVariantList streams = video.value(QStringLiteral("audioStreams")).toList();
    if (streams.isEmpty()) {
        return false;
    }

    const QVariantMap firstStream = streams.first().toMap();
    const QString sourceUrl = firstStream.value(QStringLiteral("url")).toString();
    if (sourceUrl.isEmpty()) {
        return false;
    }

    m_downloadManager.enqueue(sourceUrl, fileName);
    emit pendingDownloadCountChanged();
    return true;
}

void FooPipeApplication::pausePlayback()
{
    m_playbackEngine.pause();
    emit playbackStateChanged();
}

QVariantList FooPipeApplication::downloadedFiles() const
{
    QVariantList files;
    const QDir folder(DownloadManager::defaultDirectory());
    const QFileInfoList entries = folder.entryInfoList(QDir::Files | QDir::NoDotAndDotDot, QDir::Time);
    for (const QFileInfo& entry : entries) {
        // Skip files still being written by an active download.
        bool inProgress = false;
        for (const QVariant& task : m_downloadManager.taskList()) {
            const QVariantMap map = task.toMap();
            if (map.value(QStringLiteral("savePath")).toString() == entry.absoluteFilePath()
                && map.value(QStringLiteral("state")).toString() != QStringLiteral("finished")) {
                inProgress = true;
                break;
            }
        }
        if (inProgress) {
            continue;
        }
        QVariantMap item;
        item.insert(QStringLiteral("name"), entry.fileName());
        item.insert(QStringLiteral("path"), entry.absoluteFilePath());
        item.insert(QStringLiteral("sizeBytes"), entry.size());
        item.insert(QStringLiteral("modified"), entry.lastModified());
        files.append(item);
    }
    return files;
}

bool FooPipeApplication::playLocalFile(const QString& path)
{
    if (!QFileInfo::exists(path)) {
        m_status = QStringLiteral("File not found");
        emit statusChanged();
        return false;
    }
    cancelPendingPlayback();
    m_playingTracks.clear();
    m_currentTrack = 0;
    emit playingTracksChanged();
    m_playbackEngine.stop();
    m_playbackEngine.setSource(QUrl::fromLocalFile(path).toString());
    m_playbackEngine.play();
    m_status = QStringLiteral("Playing ") + QFileInfo(path).fileName();
    emit statusChanged();
    emit playbackSourceChanged();
    emit playbackStateChanged();
    return true;
}

bool FooPipeApplication::deleteDownloadedFile(const QString& path)
{
    const QString folder = QDir(DownloadManager::defaultDirectory()).canonicalPath();
    const QFileInfo file(path);
    if (folder.isEmpty() || file.canonicalPath() != folder || !file.isFile()) {
        return false;
    }
    return QFile::remove(file.canonicalFilePath());
}

void FooPipeApplication::cancelPendingPlayback()
{
    ++m_playRequestId;
    if (m_workInProgress) {
        m_workInProgress = false;
        emit workInProgressChanged();
        m_status = QStringLiteral("Stopped");
        emit statusChanged();
    }
}

void FooPipeApplication::stopPlayback()
{
    m_playbackEngine.stop();
    emit playbackSourceChanged();
    emit playbackStateChanged();
}

bool FooPipeApplication::workInProgress() const
{
    return m_workInProgress.load();
}

QVariantMap FooPipeApplication::extractedVideo() const
{
    return m_extractedVideo;
}

QVariantList FooPipeApplication::feedResults() const
{
    return m_feedResults;
}

QVariantList FooPipeApplication::subscriptions() const
{
    return m_database.subscriptions();
}

QVariantList FooPipeApplication::subscriptionFeed() const
{
    return m_subscriptionFeed;
}

int FooPipeApplication::newSubscriptionCount() const
{
    return m_newSubscriptionCount;
}

bool FooPipeApplication::subscriptionsRefreshing() const
{
    return m_subscriptionsRefreshing;
}

double FooPipeApplication::subscriptionsCheckedAt() const
{
    return getSetting(QStringLiteral("subscriptionsCheckedAt"), 0).toDouble();
}

bool FooPipeApplication::supportsSubscriptions(const QString& serviceId) const
{
    return foopipe::subs::supportsSubscriptions(serviceId);
}

bool FooPipeApplication::subscribe(const QString& serviceId, const QString& channelId, const QString& name,
                                   const QString& channelUrl, const QString& thumbnailUrl)
{
    if (!foopipe::subs::supportsSubscriptions(serviceId) || channelId.isEmpty()) {
        return false;
    }
    const bool saved = m_database.addSubscription(serviceId, channelId,
        name.isEmpty() ? channelId : name, channelUrl, thumbnailUrl);
    if (saved) {
        emit subscriptionsChanged();
        refreshSubscriptions(true);
    }
    return saved;
}

bool FooPipeApplication::unsubscribe(const QString& serviceId, const QString& channelId)
{
    const bool removed = m_database.removeSubscription(serviceId, channelId);
    if (removed) {
        emit subscriptionsChanged();
        reloadSubscriptionFeed();
    }
    return removed;
}

bool FooPipeApplication::isSubscribed(const QString& serviceId, const QString& channelId) const
{
    return m_database.isSubscribed(serviceId, channelId);
}

void FooPipeApplication::markSubscriptionsSeen()
{
    setSetting(QStringLiteral("subscriptionsSeenAt"), QDateTime::currentSecsSinceEpoch());
    reloadSubscriptionFeed();
}

void FooPipeApplication::reloadSubscriptionFeed()
{
    const qint64 seenAt = getSetting(QStringLiteral("subscriptionsSeenAt"), 0).toLongLong();
    QVariantList items = m_database.subscriptionItems(200);
    int newCount = 0;
    for (QVariant& value : items) {
        QVariantMap item = value.toMap();
        // New: published after the last visit and after subscribing (a fresh
        // subscription doesn't flood the badge with the channel's backlog).
        const qint64 since = qMax(seenAt, item.value(QStringLiteral("subscribedAt")).toLongLong());
        const bool isNew = item.value(QStringLiteral("publishedAt")).toLongLong() > since;
        item.insert(QStringLiteral("isNew"), isNew);
        if (isNew) {
            ++newCount;
        }
        value = item;
    }
    m_subscriptionFeed = items;
    m_newSubscriptionCount = newCount;
    emit subscriptionFeedChanged();
}

void FooPipeApplication::refreshSubscriptions(bool force)
{
    if (m_subscriptionsRefreshing) {
        return;
    }
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    if (!force && now - static_cast<qint64>(subscriptionsCheckedAt()) < 15 * 60) {
        return;
    }
    const QVariantList channels = m_database.subscriptions();
    if (channels.isEmpty()) {
        return;
    }
    m_subscriptionsRefreshing = true;
    emit subscriptionsRefreshingChanged();

    // Network in a worker thread; the database is written on this thread
    // (SQLite connections are not shared between threads).
    std::thread([this, channels]() {
        QVariantList results;
        for (const QVariant& value : channels) {
            const QVariantMap channel = value.toMap();
            const QString serviceId = channel.value(QStringLiteral("serviceId")).toString();
            const QString channelId = channel.value(QStringLiteral("channelId")).toString();
            QVariantMap outcome;
            outcome.insert(QStringLiteral("serviceId"), serviceId);
            outcome.insert(QStringLiteral("channelId"), channelId);

            const QUrl url = foopipe::subs::feedUrl(serviceId, channelId);
            QString error;
            QVariantList items;
            if (url.isEmpty()) {
                error = QStringLiteral("Not supported");
            } else {
                HttpClient client;
                const HttpRequestResult response = client.fetch(url, {}, 10000);
                QList<SearchResult> parsed;
                bool undated = false;
                if (!response.ok) {
                    error = response.errorString.isEmpty()
                        ? QStringLiteral("HTTP %1").arg(response.statusCode) : response.errorString;
                } else if (!foopipe::subs::parseFeed(serviceId, channelId, response.body, parsed)) {
                    error = QStringLiteral("Could not read the feed");
                }
                // YouTube's RSS server answers some networks with 503 for
                // every channel: read the channel's videos tab with yt-dlp.
                if (!error.isEmpty() && serviceId == QStringLiteral("youtube")) {
                    const YtDlpResult tab = YtDlpRunner::run(foopipe::subs::youTubeChannelTabArguments(channelId),
                        45000, QStringLiteral("yt-dlp timed out while reading the channel"));
                    if (tab.ok && foopipe::subs::parseYouTubeChannelTab(tab.output, channelId, parsed)) {
                        error.clear();
                        undated = true;
                    }
                }
                if (error.isEmpty()) {
                    for (const SearchResult& result : parsed) {
                        QVariantMap item;
                        item.insert(QStringLiteral("mediaId"), result.id);
                        item.insert(QStringLiteral("title"), result.title);
                        item.insert(QStringLiteral("author"), result.author);
                        item.insert(QStringLiteral("url"), result.url.toString());
                        item.insert(QStringLiteral("thumbnailUrl"), result.thumbnailUrl.toString());
                        item.insert(QStringLiteral("durationSeconds"), result.durationSeconds);
                        item.insert(QStringLiteral("publishedAt"), result.publishedAt);
                        item.insert(QStringLiteral("undated"), undated);
                        items.append(item);
                    }
                }
            }
            outcome.insert(QStringLiteral("error"), error);
            outcome.insert(QStringLiteral("items"), items);
            results.append(outcome);
        }

        QMetaObject::invokeMethod(this, [this, results]() {
            const qint64 checkedAt = QDateTime::currentSecsSinceEpoch();
            int failed = 0;
            for (const QVariant& value : results) {
                const QVariantMap outcome = value.toMap();
                const QString serviceId = outcome.value(QStringLiteral("serviceId")).toString();
                const QString channelId = outcome.value(QStringLiteral("channelId")).toString();
                const QString error = outcome.value(QStringLiteral("error")).toString();
                if (error.isEmpty()) {
                    m_database.storeSubscriptionItems(serviceId, channelId,
                        outcome.value(QStringLiteral("items")).toList());
                } else {
                    ++failed;
                }
                m_database.setSubscriptionChecked(serviceId, channelId, checkedAt, foopipe::net::friendlyError(error));
            }
            setSetting(QStringLiteral("subscriptionsCheckedAt"), checkedAt);
            m_subscriptionsRefreshing = false;
            emit subscriptionsRefreshingChanged();
            emit subscriptionsChanged();
            reloadSubscriptionFeed();
            if (failed > 0) {
                setStatus(QStringLiteral("%1 of %2 subscriptions could not be updated").arg(failed).arg(results.size()));
            }
        }, Qt::QueuedConnection);
    }).detach();
}

QVariantList FooPipeApplication::playlists() const
{
    return m_database.playlists();
}

bool FooPipeApplication::addSubscription(const QString& serviceId, const QString& channelId, const QString& name)
{
    const bool saved = m_database.addSubscription(serviceId, channelId, name);
    if (saved) {
        emit subscriptionsChanged();
    }
    return saved;
}

bool FooPipeApplication::removeSubscription(const QString& serviceId, const QString& channelId)
{
    const bool removed = m_database.removeSubscription(serviceId, channelId);
    if (removed) {
        emit subscriptionsChanged();
    }
    return removed;
}

QVariantList FooPipeApplication::watchHistory() const
{
    return m_database.watchHistory();
}

int FooPipeApplication::playbackPosition() const
{
    return m_playbackPosition;
}

bool FooPipeApplication::removeWatchHistoryItem(const QString& serviceId, const QString& mediaId)
{
    const bool removed = m_database.removeWatchHistory(serviceId, mediaId);
    if (removed) {
        emit watchHistoryChanged();
    }
    return removed;
}

bool FooPipeApplication::clearWatchHistory()
{
    const bool cleared = m_database.clearWatchHistory();
    emit watchHistoryChanged();
    return cleared;
}

bool FooPipeApplication::removeRecentSearch(const QString& query)
{
    const bool removed = m_database.removeSearchHistory(query);
    refreshRecentSearches();
    return removed;
}

bool FooPipeApplication::clearSearchHistory()
{
    const bool cleared = m_database.clearSearchHistory();
    refreshRecentSearches();
    return cleared;
}

bool FooPipeApplication::saveWatchPosition(const QString& serviceId, const QString& mediaId, const QString& title, int positionSeconds)
{
    m_playbackPosition = positionSeconds;
    emit playbackPositionChanged();
    if (!getSetting(QStringLiteral("saveWatchHistory"), true).toBool()) {
        return false;
    }
    const bool saved = m_database.saveWatchHistory(serviceId, mediaId, title, positionSeconds);
    if (saved) {
        emit watchHistoryChanged();
    }
    return saved;
}

bool FooPipeApplication::deletePlaylist(int playlistId)
{
    const bool deleted = m_database.deletePlaylist(playlistId);
    if (deleted) {
        emit playlistsChanged();
        emit playlistItemsChanged(playlistId);
    }
    return deleted;
}

QString FooPipeApplication::addToPlaylist(int playlistId, const QVariantMap& media, const QString& newPlaylistName)
{
    int targetId = playlistId;
    if (targetId < 0) {
        if (newPlaylistName.trimmed().isEmpty()) {
            return QStringLiteral("failed");
        }
        m_database.createPlaylist(newPlaylistName);
        targetId = m_database.playlistIdByName(newPlaylistName);
        emit playlistsChanged();
        if (targetId < 0) {
            return QStringLiteral("failed");
        }
    }

    QVariantMap item;
    item.insert(QStringLiteral("serviceId"), media.value(QStringLiteral("serviceId")));
    item.insert(QStringLiteral("mediaId"), media.value(QStringLiteral("id")));
    item.insert(QStringLiteral("title"), media.value(QStringLiteral("title")));
    item.insert(QStringLiteral("author"), media.value(QStringLiteral("author")));
    item.insert(QStringLiteral("url"), media.value(QStringLiteral("url")));
    item.insert(QStringLiteral("thumbnailUrl"), media.value(QStringLiteral("thumbnailUrl")));
    item.insert(QStringLiteral("durationSeconds"), media.value(QStringLiteral("durationSeconds")));

    if (!m_database.addPlaylistItem(targetId, item)) {
        const QVariantList existingItems = m_database.playlistItems(targetId);
        const bool duplicate = std::any_of(existingItems.cbegin(), existingItems.cend(),
                [&](const QVariant& existing) {
                    const QVariantMap map = existing.toMap();
                    return map.value(QStringLiteral("id")) == item.value(QStringLiteral("mediaId"))
                        && map.value(QStringLiteral("serviceId")) == item.value(QStringLiteral("serviceId"));
                });
        return duplicate ? QStringLiteral("duplicate") : QStringLiteral("failed");
    }
    emit playlistsChanged();
    emit playlistItemsChanged(targetId);
    return QStringLiteral("added");
}

QVariantList FooPipeApplication::playlistItems(int playlistId) const
{
    return m_database.playlistItems(playlistId);
}

bool FooPipeApplication::removePlaylistItem(int playlistId, int itemId)
{
    const bool removed = m_database.removePlaylistItem(itemId);
    if (removed) {
        emit playlistsChanged();
        emit playlistItemsChanged(playlistId);
    }
    return removed;
}

bool FooPipeApplication::movePlaylistItem(int playlistId, int itemId, int delta)
{
    const bool moved = m_database.movePlaylistItem(itemId, delta);
    if (moved) {
        emit playlistItemsChanged(playlistId);
    }
    return moved;
}

bool FooPipeApplication::createPlaylist(const QString& name)
{
    const bool created = m_database.createPlaylist(name);
    if (created) {
        emit playlistsChanged();
    }
    return created;
}

void FooPipeApplication::searchAsync(const QString& serviceId, const QString& query, int page)
{
    if (serviceId == QStringLiteral("youtube_music")) {
        m_feedResults.clear();
        m_workInProgress = false;
        m_status = QStringLiteral("YouTube Music live feed is not implemented yet");
        emit feedResultsChanged();
        emit workInProgressChanged();
        emit statusChanged();
        return;
    }

    if (query.trimmed().isEmpty() || !supportsSearch(serviceId)) {
        m_status = QStringLiteral("Search unavailable for ") + serviceId;
        emit statusChanged();
        return;
    }

    m_workInProgress = true;
    emit workInProgressChanged();
    m_status = page > 1 ? QStringLiteral("Loading more results...")
                        : QStringLiteral("Loading ") + serviceId + QStringLiteral(" feed...");
    emit statusChanged();

    const int request = ++m_searchRequestId;
    std::thread([this, serviceId, query, request, page]() {
        QVariantList results;
        QString resultStatus;

        if (serviceId == QStringLiteral("youtube") || serviceId == QStringLiteral("soundcloud")) {
            QList<SearchResult> parsedResults;
            const bool succeeded = serviceId == QStringLiteral("youtube")
                ? m_youTubeService.search(query.trimmed(), parsedResults, &resultStatus, page)
                : m_soundCloudService.search(query.trimmed(), parsedResults, &resultStatus, page);
            if (succeeded) {
                for (const SearchResult& result : parsedResults) {
                    QVariantMap map;
                    map.insert(QStringLiteral("id"), result.id);
                    map.insert(QStringLiteral("title"), result.title);
                    map.insert(QStringLiteral("author"), result.author);
                    map.insert(QStringLiteral("type"), result.type);
                    map.insert(QStringLiteral("url"), result.url.toString());
                    map.insert(QStringLiteral("thumbnailUrl"), result.thumbnailUrl.toString());
                    map.insert(QStringLiteral("durationSeconds"), result.durationSeconds);
                    map.insert(QStringLiteral("channelId"), result.channelId);
                    map.insert(QStringLiteral("channelName"), result.channelName);
                    map.insert(QStringLiteral("channelUrl"), result.channelUrl);
                    results.append(map);
                }
            }
        } else {
            ServiceInterface* service = m_serviceRegistry.service(serviceId);
            if (service) {
                const QUrl requestUrl = serviceSearchUrl(serviceId, query.trimmed(), QUrl(), page);
                if (!requestUrl.isEmpty()) {
                    HttpClient client;
                    HttpRequestResult response = client.fetch(requestUrl);
                    QList<SearchResult> parsedResults;
                    if (response.ok && service->parseSearch(response.body, parsedResults)) {
                        for (const SearchResult& result : parsedResults) {
                            QVariantMap map;
                            map.insert(QStringLiteral("id"), result.id);
                            map.insert(QStringLiteral("title"), result.title);
                            map.insert(QStringLiteral("author"), result.author);
                            map.insert(QStringLiteral("type"), result.type);
                            map.insert(QStringLiteral("url"), result.url.toString());
                            map.insert(QStringLiteral("thumbnailUrl"), result.thumbnailUrl.toString());
                            map.insert(QStringLiteral("durationSeconds"), result.durationSeconds);
                            map.insert(QStringLiteral("channelId"), result.channelId);
                            map.insert(QStringLiteral("channelName"), result.channelName);
                            map.insert(QStringLiteral("channelUrl"), result.channelUrl);
                            results.append(map);
                        }
                    } else if (!response.ok) {
                        resultStatus = QStringLiteral("%1 feed failed: %2").arg(service->serviceName(), response.errorString);
                    } else {
                        resultStatus = QStringLiteral("%1 returned no parseable feed results").arg(service->serviceName());
                    }
                } else {
                    resultStatus = QStringLiteral("No feed endpoint configured for ") + serviceId;
                }
            } else {
                resultStatus = QStringLiteral("Service unavailable: ") + serviceId;
            }
        }

        // Readable for people: "No internet connection…" instead of a
        // Python traceback line from yt-dlp.
        resultStatus = foopipe::net::friendlyError(resultStatus);
        QMetaObject::invokeMethod(this, [this, serviceId, query, results, resultStatus, request, page]() {
            if (request != m_searchRequestId) {
                return; // a newer search replaced this one
            }
            if (page > 1) {
                QSet<QString> known;
                for (const QVariant& existing : qAsConst(m_feedResults)) {
                    known.insert(existing.toMap().value(QStringLiteral("id")).toString());
                }
                int added = 0;
                for (const QVariant& result : results) {
                    if (!known.contains(result.toMap().value(QStringLiteral("id")).toString())) {
                        m_feedResults.append(result);
                        ++added;
                    }
                }
                m_workInProgress = false;
                emit feedResultsChanged();
                emit workInProgressChanged();
                m_status = added > 0 ? QStringLiteral("Loaded %1 more results").arg(added)
                                     : (resultStatus.isEmpty() ? QStringLiteral("No more results") : resultStatus);
                emit statusChanged();
                emit feedPageLoaded(page, added);
                return;
            }
            m_feedResults = results;
            m_workInProgress = false;
            emit feedResultsChanged();
            emit workInProgressChanged();
            m_status = results.isEmpty()
                ? (resultStatus.isEmpty() ? QStringLiteral("No live results for ") + serviceId : resultStatus)
                : QStringLiteral("Loaded ") + QString::number(results.size()) + QStringLiteral(" results");
            emit statusChanged();
            if (!results.isEmpty()) {
                saveSearch(query.trimmed(), serviceId);
            }
            emit feedPageLoaded(1, results.size());
        }, Qt::QueuedConnection);
    }).detach();
}

void FooPipeApplication::extractVideoAsync(const QString& serviceId, const QString& mediaId, const QString& mediaUrl)
{
    m_workInProgress = true;
    emit workInProgressChanged();
    m_status = QStringLiteral("Extracting media formats...");
    emit statusChanged();

    const QString extractionTarget = ::extractionTarget(serviceId, mediaId, mediaUrl);
    const int request = ++m_extractRequestId;
    std::thread([this, serviceId, extractionTarget, request]() {
        QVariantMap video = extractVideo(serviceId, extractionTarget);
        QMetaObject::invokeMethod(this, [this, video, request]() {
            if (request != m_extractRequestId) {
                return; // formats of a media the user no longer has selected
            }
            m_extractedVideo = video;
            m_workInProgress = false;
            emit extractedVideoChanged();
            emit workInProgressChanged();
            m_status = video.isEmpty() || !video.value(QStringLiteral("error")).toString().isEmpty()
                ? (video.value(QStringLiteral("error")).toString().isEmpty()
                    ? QStringLiteral("Media extraction failed")
                    : foopipe::net::friendlyError(video.value(QStringLiteral("error")).toString()))
                : QStringLiteral("Formats ready");
            emit statusChanged();
        }, Qt::QueuedConnection);
    }).detach();
}

void FooPipeApplication::playMediaAsync(const QString& serviceId, const QString& mediaId, const QString& mediaUrl)
{
    m_playbackEngine.stop();
    emit playbackStateChanged();
    m_workInProgress = true;
    emit workInProgressChanged();
    m_status = QStringLiteral("Loading player...");
    emit statusChanged();

    const QString extractionTarget = ::extractionTarget(serviceId, mediaId, mediaUrl);
    const int request = ++m_playRequestId;
    ++m_extractRequestId; // this extraction also provides the download formats

    // Prefetched when the video was selected (#54): use it, or wait for the
    // extraction that is already running instead of starting a second one.
    const QString key = serviceId + QLatin1Char('|') + extractionTarget;
    if (key == m_prefetchKey) {
        const bool fresh = QDateTime::currentSecsSinceEpoch() - m_prefetchedAt < 10 * 60;
        if (m_prefetchInFlight) {
            m_prefetchWaitingRequest = request;
            m_prefetchWaitingMedia = QStringList{serviceId, mediaId, mediaUrl};
            return;
        }
        if (fresh && !m_prefetchedVideo.isEmpty()
            && m_prefetchedVideo.value(QStringLiteral("error")).toString().isEmpty()) {
            const QVariantMap video = m_prefetchedVideo;
            QMetaObject::invokeMethod(this, [this, video, serviceId, mediaId, mediaUrl, request]() {
                continuePlayback(video, serviceId, mediaId, mediaUrl, request);
            }, Qt::QueuedConnection);
            return;
        }
    }

    std::thread([this, serviceId, mediaId, mediaUrl, extractionTarget, request]() {
        QVariantMap video = extractVideo(serviceId, extractionTarget);
        QMetaObject::invokeMethod(this, [this, video, serviceId, mediaId, mediaUrl, request]() {
            continuePlayback(video, serviceId, mediaId, mediaUrl, request);
        }, Qt::QueuedConnection);
    }).detach();
}

QVariantMap FooPipeApplication::mediaForUrl(const QString& link) const
{
    QVariantMap media;
    const QUrl url(link.trimmed());
    if (!url.isValid() || (url.scheme() != QStringLiteral("https") && url.scheme() != QStringLiteral("http"))) {
        return media;
    }
    const QString text = url.toString();
    const QString host = url.host().toLower();
    QString serviceId;
    QString id = text;
    if (m_youTubeService.canHandleUrl(text)) {
        serviceId = QStringLiteral("youtube");
        const QUrlQuery query(url);
        QStringList parts = url.path().split(QLatin1Char('/'));
        parts.removeAll(QString()); // (Qt::SkipEmptyParts is missing in the click image's Qt)
        if (host.endsWith(QStringLiteral("youtu.be")) && !parts.isEmpty()) {
            id = parts.first();
        } else if (query.hasQueryItem(QStringLiteral("v"))) {
            id = query.queryItemValue(QStringLiteral("v"));
        } else if (parts.size() >= 2 && (parts.first() == QStringLiteral("shorts")
                   || parts.first() == QStringLiteral("embed") || parts.first() == QStringLiteral("live"))) {
            id = parts.at(1);
        } else {
            return media; // channel or playlist pages are not single videos
        }
    } else if (m_mediaCccService.canHandleUrl(text)) {
        serviceId = QStringLiteral("mediaccc");
    } else if (m_soundCloudService.canHandleUrl(text)) {
        serviceId = QStringLiteral("soundcloud");
    } else if (m_bandcampService.canHandleUrl(text)) {
        serviceId = QStringLiteral("bandcamp");
    } else if (url.path().startsWith(QStringLiteral("/w/")) || url.path().startsWith(QStringLiteral("/videos/watch/"))) {
        serviceId = QStringLiteral("peertube");
    } else {
        return media;
    }
    media.insert(QStringLiteral("id"), id);
    media.insert(QStringLiteral("url"), text);
    media.insert(QStringLiteral("serviceId"), serviceId);
    media.insert(QStringLiteral("type"), QStringLiteral("video"));
    media.insert(QStringLiteral("title"), QString());
    return media;
}

void FooPipeApplication::prefetchMedia(const QString& serviceId, const QString& mediaId, const QString& mediaUrl)
{
    const QString extractionTarget = ::extractionTarget(serviceId, mediaId, mediaUrl);
    if (serviceId.isEmpty() || extractionTarget.isEmpty()) {
        return;
    }
    const QString key = serviceId + QLatin1Char('|') + extractionTarget;
    const bool fresh = QDateTime::currentSecsSinceEpoch() - m_prefetchedAt < 10 * 60;
    if (key == m_prefetchKey && (m_prefetchInFlight || (fresh && !m_prefetchedVideo.isEmpty()))) {
        return; // already fetching or fetched
    }
    m_prefetchKey = key;
    m_prefetchInFlight = true;
    m_prefetchedVideo.clear();
    m_prefetchWaitingRequest = 0;
    std::thread([this, serviceId, extractionTarget, key]() {
        QVariantMap video = extractVideo(serviceId, extractionTarget);
        QMetaObject::invokeMethod(this, [this, video, key]() {
            if (key != m_prefetchKey) {
                return; // another video was selected meanwhile
            }
            m_prefetchInFlight = false;
            m_prefetchedVideo = video;
            m_prefetchedAt = QDateTime::currentSecsSinceEpoch();
            if (m_prefetchWaitingRequest != 0) {
                const int request = m_prefetchWaitingRequest;
                const QStringList media = m_prefetchWaitingMedia;
                m_prefetchWaitingRequest = 0;
                continuePlayback(video, media.value(0), media.value(1), media.value(2), request);
            }
        }, Qt::QueuedConnection);
    }).detach();
}

void FooPipeApplication::continuePlayback(const QVariantMap& video, const QString& serviceId,
    const QString& mediaId, const QString& mediaUrl, int request)
{
    if (request != m_playRequestId) {
        return; // the user picked another media or pressed Stop meanwhile
    }
    m_extractedVideo = video;
    m_workInProgress = false;
    emit extractedVideoChanged();
    emit workInProgressChanged();

    // "Audio only" (Settings, or offered when video doesn't work on a
    // device): play the audio stream and never touch the video decoder.
    const bool audioOnly = getSetting(QStringLiteral("audioOnly"), QStringLiteral("false")).toString() == QStringLiteral("true");
    QString sourceUrl = audioOnly
        ? foopipe::streams::chooseAudioUrl(video.value(QStringLiteral("audioStreams")).toList())
        : QString();
    if (sourceUrl.isEmpty()) {
        sourceUrl = foopipe::streams::choosePlaybackUrl(
            video.value(QStringLiteral("videoStreams")).toList(),
            video.value(QStringLiteral("audioStreams")).toList(),
            getSetting(QStringLiteral("videoQuality"), foopipe::streams::defaultVideoQuality()).toString());
    }

    // media.ccc's CDN redirects to a random mirror that sometimes
    // doesn't answer (#58): check it first, off the GUI thread.
    if (foopipe::net::needsMirrorCheck(sourceUrl)) {
        m_workInProgress = true;
        emit workInProgressChanged();
        m_status = QStringLiteral("Finding a working mirror...");
        emit statusChanged();
        std::thread([this, sourceUrl, video, serviceId, mediaId, mediaUrl, request]() {
            const QString resolved = foopipe::net::resolveWorkingMirror(sourceUrl);
            QMetaObject::invokeMethod(this, [this, resolved, video, serviceId, mediaId, mediaUrl, request]() {
                if (request != m_playRequestId) {
                    return;
                }
                m_workInProgress = false;
                emit workInProgressChanged();
                beginPlayback(resolved, video, serviceId, mediaId, mediaUrl);
            }, Qt::QueuedConnection);
        }).detach();
        return;
    }
    beginPlayback(sourceUrl, video, serviceId, mediaId, mediaUrl);
}

void FooPipeApplication::beginPlayback(const QString& chosenUrl, const QVariantMap& video,
    const QString& serviceId, const QString& mediaId, const QString& mediaUrl)
{
    QString sourceUrl = chosenUrl;
    m_playingTracks = video.value(QStringLiteral("tracks")).toList();
    m_currentTrack = 0;
    if (!m_playingTracks.isEmpty()) {
        sourceUrl = m_playingTracks.first().toMap().value(QStringLiteral("url")).toString();
    }
    emit playingTracksChanged();
    if (!sourceUrl.isEmpty()) {
        m_playbackEngine.setSource(sourceUrl);
        m_playbackEngine.play();
        if (getSetting(QStringLiteral("saveWatchHistory"), QStringLiteral("true")).toString() == QStringLiteral("true")) {
            saveWatchPosition(serviceId, mediaId, video.value(QStringLiteral("title")).toString(), 0);
            m_database.saveWatchDetails(serviceId, mediaId, mediaUrl,
                video.value(QStringLiteral("author")).toString(),
                video.value(QStringLiteral("thumbnailUrl")).toString(),
                video.value(QStringLiteral("durationSeconds")).toInt());
            emit watchHistoryChanged();
        }
        emit playbackSourceChanged();
        emit playbackStateChanged();
    }
    m_status = sourceUrl.isEmpty()
        ? (video.value(QStringLiteral("error")).toString().isEmpty()
            ? QStringLiteral("No playable stream found")
            : foopipe::net::friendlyError(video.value(QStringLiteral("error")).toString()))
        : QStringLiteral("Player ready");
    emit statusChanged();
}

bool FooPipeApplication::playTrack(int index)
{
    if (index < 0 || index >= m_playingTracks.size()) {
        return false;
    }
    const QString url = m_playingTracks.at(index).toMap().value(QStringLiteral("url")).toString();
    if (url.isEmpty()) {
        return false;
    }
    m_currentTrack = index;
    emit playingTracksChanged();
    m_playbackEngine.stop();
    m_playbackEngine.setSource(url);
    m_playbackEngine.play();
    emit playbackSourceChanged();
    emit playbackStateChanged();
    return true;
}

bool FooPipeApplication::playAudioOnly()
{
    const QString url = foopipe::streams::chooseAudioUrl(
        m_extractedVideo.value(QStringLiteral("audioStreams")).toList());
    if (url.isEmpty()) {
        m_status = QStringLiteral("This media has no separate audio stream");
        emit statusChanged();
        return false;
    }
    const int request = m_playRequestId;
    auto start = [this, request](const QString& source) {
        if (request != m_playRequestId) {
            return;
        }
        m_playbackEngine.stop();
        m_playbackEngine.setSource(source);
        m_playbackEngine.play();
        emit playbackSourceChanged();
        emit playbackStateChanged();
        m_status = QStringLiteral("Playing audio only");
        emit statusChanged();
    };
    if (foopipe::net::needsMirrorCheck(url)) {
        m_status = QStringLiteral("Finding a working mirror...");
        emit statusChanged();
        std::thread([this, url, start]() {
            const QString resolved = foopipe::net::resolveWorkingMirror(url);
            QMetaObject::invokeMethod(this, [start, resolved]() { start(resolved); }, Qt::QueuedConnection);
        }).detach();
        return true;
    }
    start(url);
    return true;
}

void FooPipeApplication::resumePlayback()
{
    m_playbackEngine.play();
    emit playbackStateChanged();
}

bool FooPipeApplication::downloadUrl(const QString& url, const QString& fileName)
{
    if (url.isEmpty() || fileName.isEmpty()) {
        return false;
    }
    m_downloadManager.enqueue(url, fileName);
    emit pendingDownloadCountChanged();
    return true;
}

int FooPipeApplication::pendingDownloadCount() const
{
    return m_downloadManager.taskCount();
}

QVariantList FooPipeApplication::downloadTasks() const
{
    return m_downloadManager.taskList();
}

bool FooPipeApplication::cancelDownload(const QString& taskId)
{
    const bool changed = m_downloadManager.cancelTask(taskId);
    if (changed) {
        emit pendingDownloadCountChanged();
    }
    return changed;
}

bool FooPipeApplication::pauseDownload(const QString& taskId)
{
    const bool changed = m_downloadManager.pauseTask(taskId);
    if (changed) {
        emit pendingDownloadCountChanged();
    }
    return changed;
}

bool FooPipeApplication::resumeDownload(const QString& taskId)
{
    const bool changed = m_downloadManager.resumeTask(taskId);
    if (changed) {
        emit pendingDownloadCountChanged();
    }
    return changed;
}

void FooPipeApplication::clearCompletedDownloads()
{
    m_downloadManager.clearCompleted();
    emit pendingDownloadCountChanged();
}

void FooPipeApplication::setStatus(const QString& status)
{
    if (m_status == status) {
        return;
    }

    m_status = status;
    emit statusChanged();
}

void FooPipeApplication::initializeServices()
{
    m_serviceRegistry.registerService(&m_soundCloudService);
    m_serviceRegistry.registerService(&m_peerTubeService);
    m_serviceRegistry.registerService(&m_bandcampService);
    m_serviceRegistry.registerService(&m_mediaCccService);
    m_serviceRegistry.registerService(&m_youTubeService);
    m_serviceRegistry.registerService(&m_youTubeMusicService);
    emit serviceCatalogChanged();
}

void FooPipeApplication::refreshRecentSearches()
{
    if (!m_database.isOpen()) {
        m_recentSearches.clear();
        emit recentSearchesChanged();
        return;
    }

    const QStringList searches = m_database.searchHistory();
    if (m_recentSearches == searches) {
        return;
    }

    m_recentSearches = searches;
    emit recentSearchesChanged();
}
