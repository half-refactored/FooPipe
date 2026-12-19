#pragma once

#include <QList>
#include <QUrl>
#include <QString>

struct StreamFormat
{
    QString id;
    QString codec;
    QString mimeType;
    QString url;
    int bitrate = 0;
    int width = 0;
    int height = 0;
    bool adaptive = false;
};

struct AudioStream
{
    QString id;
    QString title;
    QString mimeType;
    QString codec;
    QString extension;
    QString url;
    // yt-dlp protocol, e.g. "https" (one file) or "m3u8_native" (HLS playlist).
    QString protocol;
    int bitrate = 0;
    qint64 sizeBytes = 0;
    bool sizeIsApproximate = false;
    int durationSeconds = 0;
};

struct VideoStream
{
    QString id;
    QString title;
    QString mimeType;
    QString videoCodec;
    QString audioCodec;
    QString extension;
    QString url;
    // yt-dlp protocol, e.g. "https" (one file) or "m3u8_native" (HLS playlist).
    QString protocol;
    int width = 0;
    int height = 0;
    int bitrate = 0;
    int fps = 0;
    qint64 sizeBytes = 0;
    bool sizeIsApproximate = false;
    bool hasAudio = false;
};

struct Video
{
    QString id;
    QString title;
    QString author;
    QString description;
    QString channelId;
    QUrl thumbnailUrl;
    QStringList tags;
    QList<AudioStream> audioStreams;
    QList<VideoStream> videoStreams;
    int durationSeconds = 0;
};

struct SearchResult
{
    QString id;
    QString title;
    QString author;
    QString type;
    QUrl url;
    QUrl thumbnailUrl;
    int durationSeconds = 0;
    // Who published it, for subscriptions (docs/SUBSCRIPTIONS.md):
    // YouTube channel ID, PeerTube "name@host", media.ccc conference slug.
    QString channelId;
    QString channelName;
    QString channelUrl;
    // Unix time in seconds, 0 if unknown (subscription feeds).
    qint64 publishedAt = 0;
};

struct Channel
{
    QString id;
    QString name;
    QString description;
    QUrl avatarUrl;
    int subscriberCount = 0;
};

struct Playlist
{
    QString id;
    QString title;
    QString author;
    QUrl thumbnailUrl;
    int itemCount = 0;
};

struct DownloadTask
{
    QString id;
    QString title;
    QString url;
    QString fileName;
    QString savePath;
    int progress = 0;
    bool active = false;
    bool paused = false;
    qint64 totalBytes = 0;
    qint64 downloadedBytes = 0;
    // "downloading", "paused", "finished" or "failed".
    QString state;
    QString error;
};
