#include "core/extraction/ParsingUtils.h"

#include <QJsonArray>

int foopipe::parse::toInt(const QString& value, int fallback)
{
    if (value.isEmpty()) {
        return fallback;
    }

    bool ok = false;
    const int parsed = value.toInt(&ok);
    return ok ? parsed : fallback;
}

QString foopipe::parse::normalizeUrl(const QString& url)
{
    if (url.trimmed().isEmpty()) {
        return QString();
    }

    return url.trimmed();
}

QString foopipe::parse::trimmedText(const QString& value)
{
    return value.trimmed();
}

QString foopipe::parse::ytDlpThumbnail(const QJsonObject& entry)
{
    const QString single = entry.value(QStringLiteral("thumbnail")).toString();
    if (!single.isEmpty()) {
        return single;
    }

    // Prefer a mid-sized image (list cards are small), else the last one listed.
    QString best;
    int bestWidth = 0;
    const QJsonArray thumbnails = entry.value(QStringLiteral("thumbnails")).toArray();
    for (const QJsonValue& value : thumbnails) {
        const QJsonObject thumbnail = value.toObject();
        const QString url = thumbnail.value(QStringLiteral("url")).toString();
        if (url.isEmpty()) {
            continue;
        }
        const int width = thumbnail.value(QStringLiteral("width")).toInt();
        if (best.isEmpty() || (width > bestWidth && width <= 480)) {
            best = url;
            bestWidth = width;
        }
    }
    return best;
}
