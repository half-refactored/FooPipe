#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QUrl>

#include "models/MediaModels.h"
#include "services/ServiceInterface.h"

class BandcampService : public ServiceInterface
{
public:
    QString serviceName() const override;
    QString serviceId() const override;
    bool supportsSearch() const override;
    bool supportsVideoDetails() const override;
    bool supportsStreamExtraction() const override;
    bool canHandleUrl(const QString& url) const override;

    // Albums and tracks from Bandcamp's app API. Accepts the
    // mobile/24/tralbum_details format and the older {artist, tracks[].file}.
    bool parseAlbum(const QByteArray& payload, Video& video) const;
    // fuzzysearch app_autocomplete results (albums and tracks; artists are
    // skipped because they can't be played).
    bool parseSearch(const QByteArray& payload, QList<SearchResult>& results) const;

    // FooPipe's ID for a Bandcamp release: "bandcamp:<a|t>:<band_id>:<item_id>".
    // It carries what the app API needs, because Bandcamp's web pages show
    // a bot check to scripts and yt-dlp can't read them either.
    static QString mediaId(const QString& type, const QString& bandId, const QString& itemId);
    // The tralbum_details request for such an ID, or an empty URL.
    static QUrl albumDetailsUrl(const QString& mediaId);
    // An artist from search, "bandcamp:b:<band_id>:<band_id>": playing it
    // plays the newest release. band_details request, or an empty URL.
    static QUrl artistDetailsUrl(const QString& mediaId);
    // Any of these IDs (album, track or artist).
    static bool isMediaId(const QString& mediaId);
    // The search request for a query.
    static QUrl searchUrl(const QString& query);
    // Cover picture for an art_id ("a<id>_2.jpg", 350 px), or an empty URL.
    static QUrl artUrl(qint64 artId);
};
