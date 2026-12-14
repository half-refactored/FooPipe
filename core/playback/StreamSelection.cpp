#include "core/playback/StreamSelection.h"

#include <QVariantMap>
#include <limits>

namespace
{
int heightLimit(const QString& quality)
{
    bool ok = false;
    const int limit = quality.toInt(&ok);
    return ok && limit > 0 ? limit : std::numeric_limits<int>::max();
}
}

QString foopipe::streams::defaultVideoQuality()
{
    return QStringLiteral("720");
}

QString foopipe::streams::choosePlaybackUrl(const QVariantList& videoStreams,
                                            const QVariantList& audioStreams,
                                            const QString& quality)
{
    QList<QVariantMap> candidates;
    for (const QVariant& value : videoStreams) {
        const QVariantMap stream = value.toMap();
        if (stream.value(QStringLiteral("hasAudio")).toBool()
            && !stream.value(QStringLiteral("url")).toString().isEmpty()) {
            candidates.append(stream);
        }
    }

    if (candidates.isEmpty()) {
        if (!audioStreams.isEmpty()) {
            return audioStreams.first().toMap().value(QStringLiteral("url")).toString();
        }
        return videoStreams.isEmpty()
            ? QString()
            : videoStreams.first().toMap().value(QStringLiteral("url")).toString();
    }

    // Ties keep the list order, so a service can put its preferred format
    // (e.g. hardware-decoded MP4 before WebM) first.
    const bool lowest = quality == QStringLiteral("low");
    const int limit = heightLimit(quality);
    int bestIndex = -1;
    int smallestIndex = 0;
    for (int i = 0; i < candidates.size(); ++i) {
        const int height = candidates.at(i).value(QStringLiteral("height")).toInt();
        if (height < candidates.at(smallestIndex).value(QStringLiteral("height")).toInt()) {
            smallestIndex = i;
        }
        if (height <= limit
            && (bestIndex < 0 || height > candidates.at(bestIndex).value(QStringLiteral("height")).toInt())) {
            bestIndex = i;
        }
    }

    // Nothing small enough: the lowest resolution is the closest match.
    const int chosen = lowest || bestIndex < 0 ? smallestIndex : bestIndex;
    return candidates.at(chosen).value(QStringLiteral("url")).toString();
}

QString foopipe::streams::chooseAudioUrl(const QVariantList& audioStreams)
{
    auto score = [](const QVariantMap& stream) {
        const QString protocol = stream.value(QStringLiteral("protocol")).toString();
        const QString mime = stream.value(QStringLiteral("mimeType")).toString();
        const QString extension = stream.value(QStringLiteral("extension")).toString();
        int value = 0;
        if (!protocol.startsWith(QStringLiteral("m3u8")) && !protocol.contains(QStringLiteral("dash")))
            value += 2; // one file, not a playlist
        if (mime == QStringLiteral("audio/mp4") || mime == QStringLiteral("audio/mpeg")
            || extension == QStringLiteral("m4a") || extension == QStringLiteral("mp3"))
            value += 1;
        return value;
    };

    QVariantMap best;
    for (const QVariant& value : audioStreams) {
        const QVariantMap stream = value.toMap();
        if (stream.value(QStringLiteral("url")).toString().isEmpty())
            continue;
        if (best.isEmpty()
            || score(stream) > score(best)
            || (score(stream) == score(best)
                && stream.value(QStringLiteral("bitrate")).toInt() > best.value(QStringLiteral("bitrate")).toInt())) {
            best = stream;
        }
    }
    return best.value(QStringLiteral("url")).toString();
}
