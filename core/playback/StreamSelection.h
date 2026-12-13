#pragma once

#include <QString>
#include <QVariantList>

namespace foopipe::streams
{
// Values of the "videoQuality" setting.
//   "best"  highest resolution
//   "1080", "720", "480"  highest resolution up to that height
//   "low"   lowest resolution (data saver)
QString defaultVideoQuality();

// Picks the URL to play from the stream lists FooPipeApplication builds
// (QVariantMaps with "url", "height" and, for video, "hasAudio").
// Only video streams with sound are candidates; without any, the first
// audio stream is played, and failing that the first video stream.
QString choosePlaybackUrl(const QVariantList& videoStreams,
                          const QVariantList& audioStreams,
                          const QString& quality);
}
