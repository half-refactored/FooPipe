#pragma once

#include <QJsonObject>
#include <QString>

namespace foopipe::parse
{
int toInt(const QString& value, int fallback = 0);
QString normalizeUrl(const QString& url);
QString trimmedText(const QString& value);
// yt-dlp entries carry "thumbnail" for full extraction but only a "thumbnails"
// list in --flat-playlist search results; return the best usable URL.
QString ytDlpThumbnail(const QJsonObject& entry);
}
