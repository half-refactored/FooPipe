#include "services/mediaccc/MediaCCCService.h"

#include <algorithm>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariant>
#include <QUrl>

#include "core/extraction/ParsingUtils.h"

QString MediaCCCService::serviceName() const
{
    return QStringLiteral("media.ccc.de");
}

QString MediaCCCService::serviceId() const
{
    return QStringLiteral("mediaccc");
}

bool MediaCCCService::supportsSearch() const
{
    return true;
}

bool MediaCCCService::supportsVideoDetails() const
{
    return true;
}

bool MediaCCCService::supportsStreamExtraction() const
{
    return true;
}

bool MediaCCCService::canHandleUrl(const QString& url) const
{
    const QString lower = url.toLower();
    return lower.contains(QStringLiteral("media.ccc.de"));
}

bool MediaCCCService::parseVideo(const QByteArray& payload, Video& video) const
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

    video.id = root.value(QStringLiteral("id")).toString();
    video.title = title;
    video.author = root.value(QStringLiteral("conference")).toString();
    if (video.author.isEmpty()) {
        video.author = root.value(QStringLiteral("speaker")).toString();
    }

    video.durationSeconds = root.value(QStringLiteral("length")).toInt();

    // media.ccc offers each talk as MP4 and WebM video (both with sound) plus
    // MP3 and Opus audio, sometimes subtitles. The order differs per talk, so
    // sort the files by their real type instead of trusting the first one.
    const QJsonArray recordings = root.value(QStringLiteral("recordings")).toArray();
    for (const QJsonValue& item : recordings) {
        if (!item.isObject()) {
            continue;
        }

        const QJsonObject recording = item.toObject();
        const QString fileUrl = recording.value(QStringLiteral("url")).toString();
        if (fileUrl.isEmpty()) {
            continue;
        }

        const QString mimeType = recording.value(QStringLiteral("mime_type")).toString().toLower();
        const QString folder = recording.value(QStringLiteral("folder")).toString();
        QString id = recording.value(QStringLiteral("id")).toVariant().toString();
        if (id.isEmpty()) {
            id = folder;
        }
        // "size" is given in megabytes.
        const qint64 sizeBytes = static_cast<qint64>(recording.value(QStringLiteral("size")).toDouble() * 1024 * 1024);

        if (mimeType.startsWith(QStringLiteral("audio/"))) {
            AudioStream stream;
            stream.id = id;
            stream.title = video.title;
            stream.mimeType = mimeType;
            stream.codec = folder;
            stream.extension = mimeType == QStringLiteral("audio/mpeg") ? QStringLiteral("mp3") : mimeType.section(QLatin1Char('/'), 1);
            stream.url = foopipe::parse::normalizeUrl(fileUrl);
            stream.sizeBytes = sizeBytes;
            stream.sizeIsApproximate = true;
            stream.durationSeconds = video.durationSeconds;
            video.audioStreams.append(stream);
            continue;
        }
        if (!mimeType.isEmpty() && !mimeType.startsWith(QStringLiteral("video/"))) {
            continue; // subtitles and other extras
        }

        VideoStream stream;
        stream.id = id;
        stream.title = video.title;
        stream.mimeType = mimeType.isEmpty() ? QStringLiteral("video/mp4") : mimeType;
        stream.extension = stream.mimeType.section(QLatin1Char('/'), 1);
        if (stream.extension == QStringLiteral("mp4")) {
            stream.videoCodec = QStringLiteral("H.264");
        }
        stream.url = foopipe::parse::normalizeUrl(fileUrl);
        stream.width = recording.value(QStringLiteral("width")).toInt();
        stream.height = recording.value(QStringLiteral("height")).toInt();
        stream.sizeBytes = sizeBytes;
        stream.sizeIsApproximate = sizeBytes > 0;
        stream.hasAudio = true; // media.ccc video files always contain the talk's sound
        video.videoStreams.append(stream);
    }

    // MP4 (H.264) first: phones decode it in hardware, WebM only in software.
    // Within a format, the highest resolution first.
    std::stable_sort(video.videoStreams.begin(), video.videoStreams.end(),
        [](const VideoStream& a, const VideoStream& b) {
            const bool aMp4 = a.extension == QStringLiteral("mp4");
            const bool bMp4 = b.extension == QStringLiteral("mp4");
            if (aMp4 != bMp4) {
                return aMp4;
            }
            return a.height > b.height;
        });
    // MP3 before Opus: it plays everywhere.
    std::stable_sort(video.audioStreams.begin(), video.audioStreams.end(),
        [](const AudioStream& a, const AudioStream& b) {
            return a.extension == QStringLiteral("mp3") && b.extension != QStringLiteral("mp3");
        });

    return !video.videoStreams.isEmpty() || !video.audioStreams.isEmpty();
}

bool MediaCCCService::parseSearch(const QByteArray& payload, QList<SearchResult>& results) const
{
    const QJsonDocument document = QJsonDocument::fromJson(payload);
    QJsonArray items;
    if (document.isArray()) {
        items = document.array();
    } else if (document.isObject()) {
        items = document.object().value(QStringLiteral("events")).toArray();
    } else {
        return false;
    }

    results.clear();
    for (const QJsonValue& item : items) {
        if (!item.isObject()) {
            continue;
        }

        const QJsonObject object = item.toObject();
        SearchResult result;
        result.id = object.value(QStringLiteral("guid")).toString();
        if (result.id.isEmpty()) {
            result.id = object.value(QStringLiteral("id")).toVariant().toString();
        }
        result.title = object.value(QStringLiteral("title")).toString();
        result.author = object.value(QStringLiteral("conference_title")).toString();
        if (result.author.isEmpty()) {
            result.author = object.value(QStringLiteral("conference")).toString();
        }
        result.type = QStringLiteral("video");
        result.url = QUrl(object.value(QStringLiteral("frontend_link")).toString());
        if (result.url.isEmpty()) {
            result.url = QUrl(object.value(QStringLiteral("url")).toString());
        }
        result.thumbnailUrl = QUrl(object.value(QStringLiteral("thumb_url")).toString());
        // Subscriptions follow a conference: its slug from conference_url.
        const QString conferenceUrl = object.value(QStringLiteral("conference_url")).toString();
        const int slash = conferenceUrl.lastIndexOf(QLatin1Char('/'));
        if (slash >= 0 && slash + 1 < conferenceUrl.size()) {
            result.channelId = conferenceUrl.mid(slash + 1);
            result.channelName = result.author;
            result.channelUrl = QStringLiteral("https://media.ccc.de/c/") + result.channelId;
        }
        results.append(result);
    }

    return !results.isEmpty();
}
