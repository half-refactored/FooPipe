#include "services/soundcloud/SoundCloudService.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include "core/extraction/ParsingUtils.h"
#include "core/extraction/YtDlpRunner.h"
#include <QUrl>
#include <QVariant>

namespace
{
QString normalizedStreamUrl(const QString& streamUrl)
{
    if (streamUrl.isEmpty()) {
        return QString();
    }

    QString url = streamUrl;
    if (!url.contains(QStringLiteral("?"))) {
        url.append(QStringLiteral("?client_id=demo"));
    } else {
        url.append(QStringLiteral("&client_id=demo"));
    }
    return url;
}
}

QString SoundCloudService::serviceName() const
{
    return QStringLiteral("SoundCloud");
}

QString SoundCloudService::serviceId() const
{
    return QStringLiteral("soundcloud");
}

bool SoundCloudService::supportsSearch() const
{
    return true;
}

bool SoundCloudService::supportsVideoDetails() const
{
    return false;
}

bool SoundCloudService::supportsStreamExtraction() const
{
    return true;
}

bool SoundCloudService::canHandleUrl(const QString& url) const
{
    const QString lower = url.toLower();
    return lower.contains(QStringLiteral("soundcloud.com")) || lower.contains(QStringLiteral("api.soundcloud.com"));
}

bool SoundCloudService::parseTrack(const QByteArray& payload, Video& video) const
{
    const QJsonDocument document = QJsonDocument::fromJson(payload);
    if (!document.isObject()) {
        return false;
    }

    const QJsonObject root = document.object();
    const QString title = root.value(QStringLiteral("title")).toString();
    if (title.isEmpty()) {
        return false;
    }

    video.id = QString::number(root.value(QStringLiteral("id")).toVariant().toLongLong());
    video.title = title;
    video.description.clear();

    const QJsonValue userValue = root.value(QStringLiteral("user"));
    if (userValue.isObject()) {
        video.author = userValue.toObject().value(QStringLiteral("username")).toString();
    }
    if (video.author.isEmpty()) {
        video.author = root.value(QStringLiteral("user_name")).toString();
    }

    const int durationMs = root.value(QStringLiteral("duration")).toInt();
    video.durationSeconds = std::max(0, durationMs / 1000);

    const QString artworkUrl = root.value(QStringLiteral("artwork_url")).toString();
    if (!artworkUrl.isEmpty()) {
        video.thumbnailUrl = QUrl(artworkUrl);
    }

    const QString streamUrl = root.value(QStringLiteral("stream_url")).toString();
    if (!streamUrl.isEmpty()) {
        AudioStream stream;
        stream.id = video.id;
        stream.title = video.title;
        stream.mimeType = QStringLiteral("audio/mpeg");
        stream.url = normalizedStreamUrl(streamUrl);
        stream.durationSeconds = video.durationSeconds;
        stream.bitrate = 128; // kbit/s, like yt-dlp's abr
        video.audioStreams.append(stream);
    }

    return !video.audioStreams.isEmpty();
}

bool SoundCloudService::parseSearch(const QByteArray& payload, QList<SearchResult>& results) const
{
    const QJsonDocument document = QJsonDocument::fromJson(payload);
    if (!document.isObject()) {
        return false;
    }

    const QJsonObject root = document.object();
    QJsonArray collection = root.value(QStringLiteral("collection")).toArray();
    const bool ytDlpResults = root.value(QStringLiteral("entries")).isArray();
    if (ytDlpResults) {
        collection = root.value(QStringLiteral("entries")).toArray();
    }
    if (collection.isEmpty()) {
        return false;
    }

    results.clear();
    for (const QJsonValue& item : collection) {
        if (!item.isObject()) {
            continue;
        }

        const QJsonObject object = item.toObject();
        SearchResult searchResult;
        searchResult.id = object.value(QStringLiteral("id")).toVariant().toString();
        searchResult.title = object.value(QStringLiteral("title")).toString();
        searchResult.author = ytDlpResults
            ? object.value(QStringLiteral("uploader")).toString()
            : object.value(QStringLiteral("user")).toObject().value(QStringLiteral("username")).toString();
        searchResult.type = QStringLiteral("track");
        searchResult.url = QUrl(ytDlpResults
            ? object.value(QStringLiteral("webpage_url")).toString()
            : object.value(QStringLiteral("permalink_url")).toString());
        searchResult.thumbnailUrl = QUrl(ytDlpResults
            ? foopipe::parse::ytDlpThumbnail(object)
            : object.value(QStringLiteral("artwork_url")).toString());
        // yt-dlp gives seconds, the SoundCloud API milliseconds.
        searchResult.durationSeconds = ytDlpResults
            ? static_cast<int>(object.value(QStringLiteral("duration")).toDouble())
            : object.value(QStringLiteral("duration")).toInt() / 1000;
        // Subscriptions: the uploader's numeric user ID (RSS feed per user).
        const QJsonObject user = object.value(QStringLiteral("user")).toObject();
        searchResult.channelId = ytDlpResults
            ? object.value(QStringLiteral("uploader_id")).toVariant().toString()
            : user.value(QStringLiteral("id")).toVariant().toString();
        searchResult.channelName = searchResult.author;
        searchResult.channelUrl = ytDlpResults
            ? object.value(QStringLiteral("uploader_url")).toString()
            : user.value(QStringLiteral("permalink_url")).toString();
        results.append(searchResult);
    }

    return !results.isEmpty();
}

bool SoundCloudService::search(const QString& query, QList<SearchResult>& results, QString* errorMessage, int page) const
{
    if (errorMessage) {
        errorMessage->clear();
    }

    const YtDlpResult result = YtDlpRunner::run({
        QStringLiteral("--dump-single-json"),
        QStringLiteral("--flat-playlist"),
        QStringLiteral("--skip-download"),
        QStringLiteral("--playlist-items"),
        QStringLiteral("%1-%2").arg((qMax(1, page) - 1) * 10 + 1).arg(qMax(1, page) * 10),
        QStringLiteral("scsearch%1:").arg(qMax(1, page) * 10) + query
    }, 45000, QStringLiteral("yt-dlp timed out while fetching SoundCloud results"));

    if (!result.ok) {
        results.clear();
        if (errorMessage) {
            *errorMessage = result.errorMessage;
        }
        return false;
    }
    if (!parseSearch(result.output, results)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("yt-dlp returned no parseable SoundCloud results");
        }
        return false;
    }
    return true;
}
