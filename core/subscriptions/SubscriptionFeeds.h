#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

#include "models/MediaModels.h"

// New videos of subscribed channels (docs/SUBSCRIPTIONS.md). Each service
// has a public feed that needs no account and no yt-dlp.
namespace foopipe::subs
{
// Services FooPipe can subscribe to: youtube, peertube, mediaccc,
// soundcloud, bandcamp.
bool supportsSubscriptions(const QString& serviceId);

// The feed with the latest videos of a channel, or an empty URL.
//   youtube:  channel ID ("UC...")        -> Atom feed
//   peertube: "name@host"                 -> channel videos API on that host
//   mediaccc: conference slug ("39c3")    -> conference API (its talks)
//   soundcloud: numeric user ID            -> the user's public RSS feed
//   bandcamp: numeric band ID              -> app API band_details (discography)
QUrl feedUrl(const QString& serviceId, const QString& channelId);

// Parse a feed into results with channelId/channelName and publishedAt set.
// "serviceId" picks the format; returns false if nothing could be read.
bool parseFeed(const QString& serviceId, const QString& channelId,
               const QByteArray& payload, QList<SearchResult>& items);

bool parseYouTubeAtom(const QByteArray& xml, QList<SearchResult>& items);
bool parsePeerTubeChannelVideos(const QByteArray& json, const QString& channelId,
                                QList<SearchResult>& items);
bool parseMediaCccConference(const QByteArray& json, QList<SearchResult>& items);
// Fallback when YouTube's RSS feed server fails (it answers some networks
// with 503): yt-dlp's flat list of the channel's videos tab. It has no
// dates; the items are newest first.
QStringList youTubeChannelTabArguments(const QString& channelId);
bool parseYouTubeChannelTab(const QByteArray& json, const QString& channelId, QList<SearchResult>& items);
bool parseSoundCloudRss(const QByteArray& xml, const QString& channelId, QList<SearchResult>& items);
// The newest releases first, at most 15.
bool parseBandcampDiscography(const QByteArray& json, QList<SearchResult>& items);

// ISO 8601 date/time ("2026-12-17T20:00:13+00:00") as Unix seconds, 0 if invalid.
qint64 parseTimestamp(const QString& text);
}
