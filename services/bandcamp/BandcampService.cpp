#include "services/bandcamp/BandcampService.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

#include "core/extraction/ParsingUtils.h"

namespace
{
QString firstAvailableTrackUrl(const QJsonObject& fileObject)
{
    static const QStringList preferredKeys = {
        QStringLiteral("mp3-320"),
        QStringLiteral("mp3-128"),
        QStringLiteral("mp3-v0"),
        QStringLiteral("mp3-64")
    };

    for (const QString& key : preferredKeys) {
        const QString url = fileObject.value(key).toString();
        if (!url.isEmpty()) {
            return url;
        }
    }

    for (auto it = fileObject.constBegin(); it != fileObject.constEnd(); ++it) {
        const QString value = it.value().toString();
        if (!value.isEmpty()) {
            return value;
        }
    }
    return QString();
}
}

QString BandcampService::serviceName() const
{
    return QStringLiteral("Bandcamp");
}

QString BandcampService::serviceId() const
{
    return QStringLiteral("bandcamp");
}

bool BandcampService::supportsSearch() const
{
    return true;
}

bool BandcampService::supportsVideoDetails() const
{
    return false;
}

bool BandcampService::supportsStreamExtraction() const
{
    return true;
}

bool BandcampService::canHandleUrl(const QString& url) const
{
    const QString lower = url.toLower();
    return lower.contains(QStringLiteral("bandcamp.com"));
}

bool BandcampService::parseAlbum(const QByteArray& payload, Video& video) const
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
    if (video.id.isEmpty()) {
        video.id = QStringLiteral("bandcamp-album");
    }
    video.title = title;
    video.author = root.value(QStringLiteral("artist")).toString();
    if (video.author.isEmpty()) {
        video.author = QStringLiteral("Unknown artist");
    }

    const QJsonArray tracks = root.value(QStringLiteral("tracks")).toArray();
    for (const QJsonValue& item : tracks) {
        if (!item.isObject()) {
            continue;
        }

        const QJsonObject track = item.toObject();
        const QJsonObject fileObject = track.value(QStringLiteral("file")).toObject();
        const QString streamUrl = firstAvailableTrackUrl(fileObject);
        if (streamUrl.isEmpty()) {
            continue;
        }

        AudioStream stream;
        stream.id = track.value(QStringLiteral("title")).toString();
        stream.title = track.value(QStringLiteral("title")).toString();
        stream.mimeType = QStringLiteral("audio/mpeg");
        stream.url = foopipe::parse::normalizeUrl(streamUrl);
        stream.durationSeconds = foopipe::parse::toInt(track.value(QStringLiteral("duration")).toString());
        video.audioStreams.append(stream);
    }

    if (video.audioStreams.isEmpty()) {
        return false;
    }

    return true;
}

bool BandcampService::parseSearch(const QByteArray& payload, QList<SearchResult>& results) const
{
    const QJsonDocument document = QJsonDocument::fromJson(payload);
    if (!document.isObject()) {
        return false;
    }

    const QJsonArray items = document.object().value(QStringLiteral("results")).toArray();
    results.clear();
    for (const QJsonValue& item : items) {
        if (!item.isObject()) {
            continue;
        }

        const QJsonObject object = item.toObject();
        SearchResult result;
        result.id = object.value(QStringLiteral("id")).toString();
        result.title = object.value(QStringLiteral("title")).toString();
        result.author = object.value(QStringLiteral("artist")).toString();
        result.type = QStringLiteral("album");
        result.url = QUrl(object.value(QStringLiteral("url")).toString());
        result.thumbnailUrl = QUrl(object.value(QStringLiteral("art_url")).toString());
        results.append(result);
    }

    return !results.isEmpty();
}
