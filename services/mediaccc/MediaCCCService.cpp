#include "services/mediaccc/MediaCCCService.h"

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

        VideoStream stream;
        stream.id = recording.value(QStringLiteral("id")).toString();
        stream.title = video.title;
        stream.mimeType = QStringLiteral("video/mp4");
        stream.url = foopipe::parse::normalizeUrl(fileUrl);
        stream.width = recording.value(QStringLiteral("width")).toInt();
        stream.height = recording.value(QStringLiteral("height")).toInt();
        video.videoStreams.append(stream);
    }

    return !video.videoStreams.isEmpty();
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
        results.append(result);
    }

    return !results.isEmpty();
}
