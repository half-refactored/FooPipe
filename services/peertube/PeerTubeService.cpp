#include "services/peertube/PeerTubeService.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariant>
#include <QUrl>

#include "core/extraction/ParsingUtils.h"

namespace
{
VideoStream makeVideoStreamFromJson(const QJsonObject& streamObject)
{
    VideoStream stream;
    stream.id = streamObject.value(QStringLiteral("id")).toString();
    stream.title = streamObject.value(QStringLiteral("label")).toString();
    stream.mimeType = streamObject.value(QStringLiteral("mimeType")).toString();
    stream.url = foopipe::parse::normalizeUrl(streamObject.value(QStringLiteral("fileUrl")).toString());
    stream.width = streamObject.value(QStringLiteral("width")).toInt();
    stream.height = streamObject.value(QStringLiteral("height")).toInt();
    stream.bitrate = streamObject.value(QStringLiteral("size")).toInt();
    return stream;
}
}

QString PeerTubeService::serviceName() const
{
    return QStringLiteral("PeerTube");
}

QString PeerTubeService::serviceId() const
{
    return QStringLiteral("peertube");
}

bool PeerTubeService::supportsSearch() const
{
    return true;
}

bool PeerTubeService::supportsVideoDetails() const
{
    return true;
}

bool PeerTubeService::supportsStreamExtraction() const
{
    return true;
}

bool PeerTubeService::canHandleUrl(const QString& url) const
{
    const QString lower = url.toLower();
    return lower.contains(QStringLiteral("peertube")) || lower.contains(QStringLiteral("joinpeertube.org"));
}

bool PeerTubeService::parseVideo(const QByteArray& payload, Video& video) const
{
    const QJsonDocument document = QJsonDocument::fromJson(payload);
    if (!document.isObject()) {
        return false;
    }

    const QJsonObject root = document.object();
    const QString title = root.value(QStringLiteral("name")).toString();
    if (title.isEmpty()) {
        return false;
    }

    video.id = root.value(QStringLiteral("id")).toString();
    video.title = title;

    const QJsonObject account = root.value(QStringLiteral("account")).toObject();
    if (!account.isEmpty()) {
        video.author = account.value(QStringLiteral("displayName")).toString();
    }
    if (video.author.isEmpty()) {
        video.author = root.value(QStringLiteral("channel")).toObject().value(QStringLiteral("name")).toString();
    }

    const QString description = root.value(QStringLiteral("description")).toString();
    video.description = description;
    const QString thumbnail = root.value(QStringLiteral("thumbnailPath")).toString();
    if (!thumbnail.isEmpty()) {
        video.thumbnailUrl = QUrl(thumbnail);
    }

    const int duration = root.value(QStringLiteral("duration")).toInt();
    video.durationSeconds = duration;

    const QJsonArray files = root.value(QStringLiteral("files")).toArray();
    for (const QJsonValue& item : files) {
        if (!item.isObject()) {
            continue;
        }

        const QJsonObject file = item.toObject();
        VideoStream stream = makeVideoStreamFromJson(file);
        if (!stream.url.isEmpty()) {
            video.videoStreams.append(stream);
        }
    }

    return !video.videoStreams.isEmpty();
}

bool PeerTubeService::parseSearch(const QByteArray& payload, QList<SearchResult>& results) const
{
    const QJsonDocument document = QJsonDocument::fromJson(payload);
    if (!document.isObject()) {
        return false;
    }

    const QJsonArray data = document.object().value(QStringLiteral("data")).toArray();
    results.clear();
    for (const QJsonValue& item : data) {
        if (!item.isObject()) {
            continue;
        }

        const QJsonObject object = item.toObject();
        SearchResult result;
        result.id = object.value(QStringLiteral("uuid")).toString();
        if (result.id.isEmpty()) {
            result.id = object.value(QStringLiteral("id")).toVariant().toString();
        }
        result.title = object.value(QStringLiteral("name")).toString();
        result.author = object.value(QStringLiteral("account")).toObject().value(QStringLiteral("displayName")).toString();
        result.type = QStringLiteral("video");
        result.url = QUrl(object.value(QStringLiteral("url")).toString());
        result.thumbnailUrl = QUrl(object.value(QStringLiteral("thumbnailPath")).toString());
        if (result.thumbnailUrl.isRelative() && result.url.isValid()) {
            QUrl instanceUrl = result.url;
            instanceUrl.setPath(QStringLiteral("/"));
            instanceUrl.setQuery(QString());
            instanceUrl.setFragment(QString());
            result.thumbnailUrl = instanceUrl.resolved(result.thumbnailUrl);
        }
        // Subscriptions: the channel as "name@host", like PeerTube's API.
        const QJsonObject channel = object.value(QStringLiteral("channel")).toObject();
        const QString channelName = channel.value(QStringLiteral("name")).toString();
        const QString channelHost = channel.value(QStringLiteral("host")).toString();
        if (!channelName.isEmpty() && !channelHost.isEmpty()) {
            result.channelId = channelName + QLatin1Char('@') + channelHost;
            result.channelName = channel.value(QStringLiteral("displayName")).toString();
            if (result.channelName.isEmpty()) {
                result.channelName = channelName;
            }
            result.channelUrl = channel.value(QStringLiteral("url")).toString();
        }
        results.append(result);
    }

    return !results.isEmpty();
}
