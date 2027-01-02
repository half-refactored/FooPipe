#include "services/bandcamp/BandcampService.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <QUrlQuery>
#include <QVariant>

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

QString BandcampService::mediaId(const QString& type, const QString& bandId, const QString& itemId)
{
    return QStringLiteral("bandcamp:%1:%2:%3").arg(type, bandId, itemId);
}

QUrl BandcampService::albumDetailsUrl(const QString& mediaId)
{
    const QStringList parts = mediaId.split(QLatin1Char(':'));
    if (parts.size() != 4 || parts.at(0) != QLatin1String("bandcamp")
        || (parts.at(1) != QLatin1String("a") && parts.at(1) != QLatin1String("t"))
        || parts.at(2).isEmpty() || parts.at(3).isEmpty()) {
        return QUrl();
    }
    QUrl url(QStringLiteral("https://bandcamp.com/api/mobile/24/tralbum_details"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("band_id"), parts.at(2));
    query.addQueryItem(QStringLiteral("tralbum_id"), parts.at(3));
    query.addQueryItem(QStringLiteral("tralbum_type"), parts.at(1));
    url.setQuery(query);
    return url;
}

QUrl BandcampService::artistDetailsUrl(const QString& mediaId)
{
    const QStringList parts = mediaId.split(QLatin1Char(':'));
    bool numeric = false;
    if (parts.size() == 4) {
        parts.at(2).toLongLong(&numeric);
    }
    if (!numeric || parts.at(0) != QLatin1String("bandcamp") || parts.at(1) != QLatin1String("b")) {
        return QUrl();
    }
    return QUrl(QStringLiteral("https://bandcamp.com/api/mobile/24/band_details?band_id=") + parts.at(2));
}

bool BandcampService::isMediaId(const QString& mediaId)
{
    return !albumDetailsUrl(mediaId).isEmpty() || !artistDetailsUrl(mediaId).isEmpty();
}

QUrl BandcampService::searchUrl(const QString& query)
{
    QUrl url(QStringLiteral("https://bandcamp.com/api/fuzzysearch/2/app_autocomplete"));
    QUrlQuery items;
    items.addQueryItem(QStringLiteral("q"), query);
    url.setQuery(items);
    return url;
}

QUrl BandcampService::artUrl(qint64 artId)
{
    return artId > 0
        ? QUrl(QStringLiteral("https://f4.bcbits.com/img/a%1_2.jpg").arg(artId))
        : QUrl();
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

    video.id = root.value(QStringLiteral("id")).toVariant().toString();
    if (video.id.isEmpty()) {
        video.id = QStringLiteral("bandcamp-album");
    }
    video.title = title;
    video.author = root.value(QStringLiteral("tralbum_artist")).toString();
    if (video.author.isEmpty()) {
        video.author = root.value(QStringLiteral("artist")).toString();
    }
    if (video.author.isEmpty()) {
        video.author = QStringLiteral("Unknown artist");
    }
    const QJsonObject band = root.value(QStringLiteral("band")).toObject();
    const qint64 bandId = band.value(QStringLiteral("band_id")).toVariant().toLongLong();
    if (bandId > 0) {
        video.channelId = QString::number(bandId);
    }
    video.thumbnailUrl = artUrl(root.value(QStringLiteral("art_id")).toVariant().toLongLong());

    const QJsonArray tracks = root.value(QStringLiteral("tracks")).toArray();
    for (const QJsonValue& item : tracks) {
        if (!item.isObject()) {
            continue;
        }

        const QJsonObject track = item.toObject();
        QJsonObject fileObject = track.value(QStringLiteral("streaming_url")).toObject();
        if (fileObject.isEmpty()) {
            fileObject = track.value(QStringLiteral("file")).toObject();
        }
        const QString streamUrl = firstAvailableTrackUrl(fileObject);
        if (streamUrl.isEmpty()) {
            continue;
        }

        AudioStream stream;
        stream.id = track.value(QStringLiteral("title")).toString();
        stream.title = track.value(QStringLiteral("title")).toString();
        stream.mimeType = QStringLiteral("audio/mpeg");
        stream.extension = QStringLiteral("mp3");
        stream.url = foopipe::parse::normalizeUrl(streamUrl);
        stream.bitrate = 128; // kbit/s, like yt-dlp's abr
        const QJsonValue duration = track.value(QStringLiteral("duration"));
        stream.durationSeconds = duration.isDouble()
            ? static_cast<int>(duration.toDouble())
            : foopipe::parse::toInt(duration.toString());
        video.audioStreams.append(stream);
    }
    if (video.durationSeconds == 0 && video.audioStreams.size() == 1) {
        video.durationSeconds = video.audioStreams.first().durationSeconds;
    }

    return !video.audioStreams.isEmpty();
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
        const QString type = object.value(QStringLiteral("type")).toString();
        if (type != QLatin1String("a") && type != QLatin1String("t") && type != QLatin1String("b")) {
            continue;
        }
        const bool artist = type == QLatin1String("b"); // artist or label
        const QString itemId = object.value(QStringLiteral("id")).toVariant().toString();
        const QString bandId = artist ? itemId : object.value(QStringLiteral("band_id")).toVariant().toString();
        const QString title = object.value(QStringLiteral("name")).toString();
        if (itemId.isEmpty() || bandId.isEmpty() || title.isEmpty()) {
            continue;
        }

        SearchResult result;
        result.id = mediaId(type, bandId, itemId);
        result.title = title;
        result.author = artist ? title : object.value(QStringLiteral("band_name")).toString();
        result.type = artist ? QStringLiteral("artist")
            : (type == QLatin1String("a") ? QStringLiteral("album") : QStringLiteral("track"));
        // For artists with their own domain Bandcamp repeats the domain:
        // "https://music.example.comhttps://music.example.com/album/x".
        QString url = object.value(QStringLiteral("url")).toString();
        const int repeated = url.lastIndexOf(QStringLiteral("https://"));
        if (repeated > 0) {
            url = url.mid(repeated);
        }
        result.url = QUrl(url);
        // Album/track "img" links lack the "a" of cover pictures and give 404.
        const qint64 artId = object.value(QStringLiteral("art_id")).toVariant().toLongLong();
        result.thumbnailUrl = artId > 0 ? artUrl(artId) : QUrl(object.value(QStringLiteral("img")).toString());
        result.channelId = bandId;
        result.channelName = result.author;
        if (result.url.isValid() && !result.url.host().isEmpty()) {
            result.channelUrl = result.url.scheme() + QStringLiteral("://") + result.url.host();
        }
        results.append(result);
    }

    return !results.isEmpty();
}
