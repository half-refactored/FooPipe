#include "SubscriptionFeeds.h"

#include <QDateTime>
#include <QLocale>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrlQuery>
#include <QVariant>
#include <QXmlStreamReader>
#include <algorithm>

#include "services/bandcamp/BandcampService.h"

namespace foopipe::subs
{
bool supportsSubscriptions(const QString& serviceId)
{
    return serviceId == QStringLiteral("youtube")
        || serviceId == QStringLiteral("peertube")
        || serviceId == QStringLiteral("mediaccc")
        || serviceId == QStringLiteral("soundcloud")
        || serviceId == QStringLiteral("bandcamp");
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
    bool numeric = false;
    channelId.toLongLong(&numeric);
    if (serviceId == QStringLiteral("soundcloud") && numeric) {
        return QUrl(QStringLiteral("https://feeds.soundcloud.com/users/soundcloud:users:%1/sounds.rss").arg(channelId));
    }
    if (serviceId == QStringLiteral("bandcamp") && numeric) {
        return QUrl(QStringLiteral("https://bandcamp.com/api/mobile/24/band_details?band_id=") + channelId);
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
    if (serviceId == QStringLiteral("soundcloud")) {
        return parseSoundCloudRss(payload, channelId, items);
    }
    if (serviceId == QStringLiteral("bandcamp")) {
        return parseBandcampDiscography(payload, items);
    }
    items.clear();
    return false;
}
namespace
{
// "Tue, 01 Dec 2026 08:50:31 +0000" (RSS) and "06 Nov 2026 00:00:00 GMT" (Bandcamp).
qint64 parseEnglishDate(const QString& text)
{
    QString value = text.trimmed();
    const int comma = value.indexOf(QLatin1Char(','));
    if (comma >= 0 && comma < 5) {
        value = value.mid(comma + 1).trimmed();
    }
    const QString dateTime = value.left(20); // "06 Nov 2026 00:00:00"
    QDateTime time = QLocale::c().toDateTime(dateTime, QStringLiteral("dd MMM yyyy HH:mm:ss"));
    if (!time.isValid()) {
        time = QLocale::c().toDateTime(dateTime, QStringLiteral("d MMM yyyy HH:mm:ss"));
    }
    if (!time.isValid()) {
        return 0;
    }
    time.setTimeSpec(Qt::UTC);
    const QString zone = value.mid(20).trimmed();
    if (zone.size() == 5 && (zone.at(0) == QLatin1Char('+') || zone.at(0) == QLatin1Char('-'))) {
        const int minutes = zone.mid(1, 2).toInt() * 60 + zone.mid(3, 2).toInt();
        return time.toSecsSinceEpoch() - (zone.at(0) == QLatin1Char('+') ? 1 : -1) * minutes * 60;
    }
    return time.toSecsSinceEpoch();
}

// "00:20:01", "04:47" or "287" as seconds.
int parseClockDuration(const QString& text)
{
    int seconds = 0;
    for (const QString& part : text.trimmed().split(QLatin1Char(':'))) {
        seconds = seconds * 60 + part.toInt();
    }
    return seconds;
}
}

QStringList youTubeChannelTabArguments(const QString& channelId)
{
    return {
        QStringLiteral("--flat-playlist"),
        QStringLiteral("--dump-single-json"),
        QStringLiteral("--playlist-items"), QStringLiteral("1-15"),
        QStringLiteral("https://www.youtube.com/channel/") + channelId + QStringLiteral("/videos")
    };
}

bool parseYouTubeChannelTab(const QByteArray& json, const QString& channelId, QList<SearchResult>& items)
{
    items.clear();
    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (!document.isObject()) {
        return false;
    }
    const QJsonObject root = document.object();
    QString channelName = root.value(QStringLiteral("channel")).toString();
    if (channelName.isEmpty()) {
        channelName = root.value(QStringLiteral("uploader")).toString();
    }
    if (channelName.isEmpty()) {
        // "Google for Developers - Videos"
        channelName = root.value(QStringLiteral("title")).toString();
        const int dash = channelName.lastIndexOf(QStringLiteral(" - "));
        if (dash > 0) {
            channelName = channelName.left(dash);
        }
    }
    for (const QJsonValue& value : root.value(QStringLiteral("entries")).toArray()) {
        const QJsonObject entry = value.toObject();
        SearchResult item;
        item.id = entry.value(QStringLiteral("id")).toString();
        item.title = entry.value(QStringLiteral("title")).toString();
        if (item.id.isEmpty() || item.title.isEmpty()) {
            continue;
        }
        item.type = QStringLiteral("video");
        item.url = QUrl(QStringLiteral("https://www.youtube.com/watch?v=") + item.id);
        item.author = channelName;
        item.durationSeconds = static_cast<int>(entry.value(QStringLiteral("duration")).toDouble());
        const QJsonArray thumbnails = entry.value(QStringLiteral("thumbnails")).toArray();
        if (!thumbnails.isEmpty()) {
            item.thumbnailUrl = QUrl(thumbnails.last().toObject().value(QStringLiteral("url")).toString());
        }
        if (item.thumbnailUrl.isEmpty()) {
            item.thumbnailUrl = QUrl(QStringLiteral("https://i.ytimg.com/vi/%1/hqdefault.jpg").arg(item.id));
        }
        item.channelId = channelId;
        item.channelName = channelName;
        item.channelUrl = QStringLiteral("https://www.youtube.com/channel/") + channelId;
        items.append(item);
    }
    return !items.isEmpty();
}

bool parseSoundCloudRss(const QByteArray& xml, const QString& channelId, QList<SearchResult>& items)
{
    items.clear();
    QXmlStreamReader reader(xml);
    QString channelName;
    QString channelUrl;
    SearchResult entry;
    bool inItem = false;

    while (!reader.atEnd()) {
        reader.readNext();
        if (reader.isStartElement()) {
            const QStringRef name = reader.name();
            const QStringRef prefix = reader.prefix();
            if (name == QLatin1String("item")) {
                inItem = true;
                entry = SearchResult();
            } else if (prefix == QLatin1String("itunes") && name == QLatin1String("author")) {
                const QString author = reader.readElementText();
                if (inItem) {
                    entry.author = author;
                } else if (channelName.isEmpty()) {
                    channelName = author;
                }
            } else if (!inItem) {
                continue;
            } else if (name == QLatin1String("guid")) {
                // "tag:soundcloud,2010:tracks/2447986227"
                const QString guid = reader.readElementText();
                const int slash = guid.lastIndexOf(QLatin1Char('/'));
                if (guid.contains(QLatin1String(":tracks/")) && slash >= 0) {
                    entry.id = guid.mid(slash + 1);
                }
            } else if (prefix.isEmpty() && name == QLatin1String("title")) {
                entry.title = reader.readElementText();
            } else if (prefix.isEmpty() && name == QLatin1String("link")) {
                entry.url = QUrl(reader.readElementText().trimmed());
            } else if (name == QLatin1String("pubDate")) {
                entry.publishedAt = parseEnglishDate(reader.readElementText());
            } else if (prefix == QLatin1String("itunes") && name == QLatin1String("duration")) {
                entry.durationSeconds = parseClockDuration(reader.readElementText());
            } else if (prefix == QLatin1String("itunes") && name == QLatin1String("image")) {
                entry.thumbnailUrl = QUrl(reader.attributes().value(QStringLiteral("href")).toString());
            }
        } else if (reader.isEndElement() && reader.name() == QLatin1String("item")) {
            inItem = false;
            if (!entry.id.isEmpty() && !entry.title.isEmpty() && entry.url.isValid()) {
                entry.type = QStringLiteral("track");
                if (entry.author.isEmpty()) {
                    entry.author = channelName;
                }
                entry.channelId = channelId;
                entry.channelName = entry.author;
                // https://soundcloud.com/<user>/<track> -> the user's page
                const QString path = entry.url.path();
                const int second = path.indexOf(QLatin1Char('/'), 1);
                channelUrl = QStringLiteral("https://soundcloud.com") + (second > 0 ? path.left(second) : path);
                entry.channelUrl = channelUrl;
                items.append(entry);
            }
        }
    }
    return !reader.hasError() || !items.isEmpty();
}

bool parseBandcampDiscography(const QByteArray& json, QList<SearchResult>& items)
{
    items.clear();
    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (!document.isObject()) {
        return false;
    }
    const QJsonObject root = document.object();
    const QString bandId = root.value(QStringLiteral("id")).toVariant().toString();
    const QString bandName = root.value(QStringLiteral("name")).toString();
    const QString bandUrl = root.value(QStringLiteral("bandcamp_url")).toString();
    if (bandId.isEmpty()) {
        return false;
    }

    for (const QJsonValue& value : root.value(QStringLiteral("discography")).toArray()) {
        const QJsonObject release = value.toObject();
        const QString type = release.value(QStringLiteral("item_type")).toString();
        const QString itemId = release.value(QStringLiteral("item_id")).toVariant().toString();
        const QString title = release.value(QStringLiteral("title")).toString();
        if ((type != QLatin1String("album") && type != QLatin1String("track"))
            || itemId.isEmpty() || title.isEmpty()) {
            continue;
        }
        const QString releaseBand = release.value(QStringLiteral("band_id")).toVariant().toString();
        SearchResult item;
        item.id = BandcampService::mediaId(type.left(1), releaseBand.isEmpty() ? bandId : releaseBand, itemId);
        item.title = title;
        item.author = release.value(QStringLiteral("artist_name")).toString();
        if (item.author.isEmpty()) {
            item.author = release.value(QStringLiteral("band_name")).toString();
        }
        if (item.author.isEmpty()) {
            item.author = bandName;
        }
        item.type = type;
        // The API gives no page per release; the artist's page is the link.
        item.url = QUrl(bandUrl);
        item.thumbnailUrl = BandcampService::artUrl(release.value(QStringLiteral("art_id")).toVariant().toLongLong());
        item.publishedAt = parseEnglishDate(release.value(QStringLiteral("release_date")).toString());
        item.channelId = bandId;
        item.channelName = bandName;
        item.channelUrl = bandUrl;
        items.append(item);
    }
    std::stable_sort(items.begin(), items.end(), [](const SearchResult& a, const SearchResult& b) {
        return a.publishedAt > b.publishedAt;
    });
    if (items.size() > 15) {
        items = items.mid(0, 15);
    }
    return !items.isEmpty();
}
}
