#include "SubscriptionFeeds.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrlQuery>
#include <QXmlStreamReader>

namespace foopipe::subs
{
bool supportsSubscriptions(const QString& serviceId)
{
    return serviceId == QStringLiteral("youtube")
        || serviceId == QStringLiteral("peertube")
        || serviceId == QStringLiteral("mediaccc");
}

QUrl feedUrl(const QString& serviceId, const QString& channelId)
{
    if (channelId.isEmpty()) {
        return QUrl();
    }
    if (serviceId == QStringLiteral("youtube")) {
        QUrl url(QStringLiteral("https://www.youtube.com/feeds/videos.xml"));
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("channel_id"), channelId);
        url.setQuery(query);
        return url;
    }
    if (serviceId == QStringLiteral("peertube")) {
        const int at = channelId.lastIndexOf(QLatin1Char('@'));
        if (at <= 0 || at + 1 >= channelId.size()) {
            return QUrl();
        }
        const QString name = channelId.left(at);
        const QString host = channelId.mid(at + 1);
        QUrl url;
        url.setScheme(QStringLiteral("https"));
        url.setHost(host);
        url.setPath(QStringLiteral("/api/v1/video-channels/") + name + QStringLiteral("/videos"));
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("sort"), QStringLiteral("-publishedAt"));
        query.addQueryItem(QStringLiteral("count"), QStringLiteral("15"));
        url.setQuery(query);
        return url.isValid() && !url.host().isEmpty() ? url : QUrl();
    }
    if (serviceId == QStringLiteral("mediaccc")) {
        return QUrl(QStringLiteral("https://api.media.ccc.de/public/conferences/") + channelId);
    }
    return QUrl();
}

qint64 parseTimestamp(const QString& text)
{
    QDateTime time = QDateTime::fromString(text, Qt::ISODateWithMs);
    if (!time.isValid()) {
        time = QDateTime::fromString(text, Qt::ISODate);
    }
    return time.isValid() ? time.toSecsSinceEpoch() : 0;
}

bool parseYouTubeAtom(const QByteArray& xml, QList<SearchResult>& items)
{
    items.clear();
    QXmlStreamReader reader(xml);
    QString channelName;
    QString channelId;
    SearchResult entry;
    bool inEntry = false;
    bool inAuthor = false;

    while (!reader.atEnd()) {
        reader.readNext();
        if (reader.isStartElement()) {
            const QStringRef name = reader.name();
            const QStringRef prefix = reader.prefix();
            if (name == QLatin1String("entry")) {
                inEntry = true;
                entry = SearchResult();
            } else if (name == QLatin1String("author")) {
                inAuthor = true;
            } else if (prefix == QLatin1String("yt") && name == QLatin1String("videoId") && inEntry) {
                entry.id = reader.readElementText();
            } else if (prefix == QLatin1String("yt") && name == QLatin1String("channelId")) {
                const QString id = reader.readElementText();
                if (inEntry) {
                    entry.channelId = id;
                } else if (channelId.isEmpty()) {
                    channelId = id;
                }
            } else if (prefix.isEmpty() && name == QLatin1String("title")) {
                const QString title = reader.readElementText();
                if (inEntry) {
                    entry.title = title;
                } else if (channelName.isEmpty()) {
                    channelName = title;
                }
            } else if (name == QLatin1String("name") && inAuthor) {
                const QString author = reader.readElementText();
                if (inEntry) {
                    entry.author = author;
                }
            } else if (name == QLatin1String("link") && inEntry
                       && reader.attributes().value(QStringLiteral("rel")) == QLatin1String("alternate")) {
                entry.url = QUrl(reader.attributes().value(QStringLiteral("href")).toString());
            } else if (name == QLatin1String("published") && inEntry) {
                entry.publishedAt = parseTimestamp(reader.readElementText());
            } else if (prefix == QLatin1String("media") && name == QLatin1String("thumbnail") && inEntry) {
                entry.thumbnailUrl = QUrl(reader.attributes().value(QStringLiteral("url")).toString());
            }
        } else if (reader.isEndElement()) {
            if (reader.name() == QLatin1String("author")) {
                inAuthor = false;
            } else if (reader.name() == QLatin1String("entry")) {
                inEntry = false;
                if (!entry.id.isEmpty() && !entry.title.isEmpty()) {
                    entry.type = QStringLiteral("video");
                    if (entry.url.isEmpty()) {
                        entry.url = QUrl(QStringLiteral("https://www.youtube.com/watch?v=") + entry.id);
                    }
                    if (entry.author.isEmpty()) {
                        entry.author = channelName;
                    }
                    entry.channelName = entry.author;
                    if (entry.channelId.isEmpty()) {
                        entry.channelId = channelId;
                    }
                    entry.channelUrl = QStringLiteral("https://www.youtube.com/channel/") + entry.channelId;
                    items.append(entry);
                }
            }
        }
    }
    return !reader.hasError() || !items.isEmpty();
}

bool parsePeerTubeChannelVideos(const QByteArray& json, const QString& channelId, QList<SearchResult>& items)
{
    items.clear();
    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (!document.isObject()) {
        return false;
    }
    const QJsonArray data = document.object().value(QStringLiteral("data")).toArray();
    for (const QJsonValue& value : data) {
        const QJsonObject video = value.toObject();
        SearchResult item;
        item.id = video.value(QStringLiteral("uuid")).toString();
        item.title = video.value(QStringLiteral("name")).toString();
        if (item.id.isEmpty() || item.title.isEmpty()) {
            continue;
        }
        item.type = QStringLiteral("video");
        item.url = QUrl(video.value(QStringLiteral("url")).toString());
        item.durationSeconds = video.value(QStringLiteral("duration")).toInt();
        item.publishedAt = parseTimestamp(video.value(QStringLiteral("publishedAt")).toString());

        const QJsonObject channel = video.value(QStringLiteral("channel")).toObject();
        item.channelId = channelId;
        item.channelName = channel.value(QStringLiteral("displayName")).toString();
        item.channelUrl = channel.value(QStringLiteral("url")).toString();
        item.author = item.channelName;

        QUrl thumbnail(video.value(QStringLiteral("thumbnailPath")).toString());
        if (thumbnail.isRelative() && item.url.isValid()) {
            QUrl instance = item.url;
            instance.setPath(QStringLiteral("/"));
            instance.setQuery(QString());
            thumbnail = instance.resolved(thumbnail);
        }
        item.thumbnailUrl = thumbnail;
        items.append(item);
    }
    return true;
}

bool parseMediaCccConference(const QByteArray& json, QList<SearchResult>& items)
{
    items.clear();
    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (!document.isObject()) {
        return false;
    }
    const QJsonObject conference = document.object();
    const QString slug = conference.value(QStringLiteral("acronym")).toString();
    const QString title = conference.value(QStringLiteral("title")).toString();
    const QJsonArray events = conference.value(QStringLiteral("events")).toArray();
    for (const QJsonValue& value : events) {
        const QJsonObject event = value.toObject();
        SearchResult item;
        item.id = event.value(QStringLiteral("guid")).toString();
        item.title = event.value(QStringLiteral("title")).toString();
        if (item.id.isEmpty() || item.title.isEmpty()) {
            continue;
        }
        item.type = QStringLiteral("video");
        item.url = QUrl(event.value(QStringLiteral("frontend_link")).toString());
        item.thumbnailUrl = QUrl(event.value(QStringLiteral("thumb_url")).toString());
        item.durationSeconds = event.value(QStringLiteral("duration")).toInt();
        item.publishedAt = parseTimestamp(event.value(QStringLiteral("release_date")).toString());
        if (item.publishedAt == 0) {
            item.publishedAt = parseTimestamp(event.value(QStringLiteral("date")).toString());
        }
        item.author = title;
        item.channelId = slug;
        item.channelName = title;
        item.channelUrl = QStringLiteral("https://media.ccc.de/c/") + slug;
        items.append(item);
    }
    return true;
}

bool parseFeed(const QString& serviceId, const QString& channelId,
               const QByteArray& payload, QList<SearchResult>& items)
{
    if (serviceId == QStringLiteral("youtube")) {
        return parseYouTubeAtom(payload, items);
    }
    if (serviceId == QStringLiteral("peertube")) {
        return parsePeerTubeChannelVideos(payload, channelId, items);
    }
    if (serviceId == QStringLiteral("mediaccc")) {
        return parseMediaCccConference(payload, items);
    }
    items.clear();
    return false;
}
}
