#include <QFile>
#include <QTest>

#include "models/MediaModels.h"
#include "services/bandcamp/BandcampService.h"

class BandcampServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void parseAlbumFixture();
    void parseAppApiAlbum();
    void parseAppApiSearch();
    void mediaIds();
};

void BandcampServiceTest::parseAlbumFixture()
{
    const QString fixturePath = QStringLiteral(FooPipe_SOURCE_DIR) + QStringLiteral("/tests/fixtures/bandcamp_album_fixture.json");
    QFile fixture(fixturePath);
    QVERIFY(fixture.exists());
    QVERIFY(fixture.open(QIODevice::ReadOnly));

    const QByteArray payload = fixture.readAll();
    BandcampService service;
    Video video;

    QVERIFY(service.parseAlbum(payload, video));
    QCOMPARE(video.title, QStringLiteral("Example album"));
    QCOMPARE(video.author, QStringLiteral("Example artist"));
    QVERIFY(!video.audioStreams.isEmpty());
    QCOMPARE(video.audioStreams.first().title, QStringLiteral("Song A"));
    QCOMPARE(video.audioStreams.first().url, QStringLiteral("https://example.com/song-a.mp3"));
}

namespace
{
QByteArray fixture(const QString& name)
{
    QFile file(QStringLiteral(FooPipe_SOURCE_DIR) + QStringLiteral("/tests/fixtures/") + name);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}
}

void BandcampServiceTest::parseAppApiAlbum()
{
    BandcampService service;
    Video video;
    QVERIFY(service.parseAlbum(fixture(QStringLiteral("bandcamp_tralbum_fixture.json")), video));
    QCOMPARE(video.title, QStringLiteral("Worst Christmas Ever!"));
    QCOMPARE(video.author, QStringLiteral("Sufjan Stevens"));
    QCOMPARE(video.channelId, QStringLiteral("203035041"));
    QCOMPARE(video.thumbnailUrl.toString(), QStringLiteral("https://f4.bcbits.com/img/a3187633425_2.jpg"));
    QCOMPARE(video.audioStreams.size(), 2);
    QCOMPARE(video.audioStreams.first().title, QStringLiteral("Silent Night"));
    QCOMPARE(video.audioStreams.first().durationSeconds, 146);
    QVERIFY(video.audioStreams.first().url.startsWith(QStringLiteral("https://bandcamp.com/stream_redirect?enc=mp3-128")));
}

void BandcampServiceTest::parseAppApiSearch()
{
    BandcampService service;
    QList<SearchResult> results;
    QVERIFY(service.parseSearch(fixture(QStringLiteral("bandcamp_search_fixture.json")), results));
    // An artist, two albums and one track.
    QCOMPARE(results.size(), 4);
    const SearchResult& artist = results.at(0);
    QCOMPARE(artist.type, QStringLiteral("artist"));
    QCOMPARE(artist.id, QStringLiteral("bandcamp:b:203035041:203035041"));
    QCOMPARE(artist.title, QStringLiteral("Sufjan Stevens"));
    QCOMPARE(artist.channelId, QStringLiteral("203035041"));
    QCOMPARE(artist.thumbnailUrl.toString(), QStringLiteral("https://f4.bcbits.com/img/0048422734_23.jpg"));
    QCOMPARE(BandcampService::artistDetailsUrl(artist.id).toString(),
             QStringLiteral("https://bandcamp.com/api/mobile/24/band_details?band_id=203035041"));
    QVERIFY(BandcampService::isMediaId(artist.id));

    const SearchResult& album = results.at(1);
    QCOMPARE(album.id, QStringLiteral("bandcamp:a:203035041:670192006"));
    QCOMPARE(album.type, QStringLiteral("album"));
    QCOMPARE(album.title, QStringLiteral("All Delighted People EP"));
    QCOMPARE(album.author, QStringLiteral("Sufjan Stevens"));
    // Bandcamp's doubled custom domain is repaired.
    QCOMPARE(album.url.toString(), QStringLiteral("https://music.sufjan.com/album/all-delighted-people-ep"));
    // Cover from art_id: the "img" link of search results gives 404.
    QCOMPARE(album.thumbnailUrl.toString(), QStringLiteral("https://f4.bcbits.com/img/a2329702605_2.jpg"));
    QCOMPARE(results.at(3).type, QStringLiteral("track"));
    QVERIFY(results.at(3).id.startsWith(QStringLiteral("bandcamp:t:203035041:")));
}

void BandcampServiceTest::mediaIds()
{
    QCOMPARE(BandcampService::mediaId(QStringLiteral("t"), QStringLiteral("1"), QStringLiteral("2")),
             QStringLiteral("bandcamp:t:1:2"));
    QCOMPARE(BandcampService::albumDetailsUrl(QStringLiteral("bandcamp:t:1:2")).toString(),
             QStringLiteral("https://bandcamp.com/api/mobile/24/tralbum_details?band_id=1&tralbum_id=2&tralbum_type=t"));
    QVERIFY(BandcampService::albumDetailsUrl(QStringLiteral("https://x.bandcamp.com/album/y")).isEmpty());
    QVERIFY(BandcampService::albumDetailsUrl(QStringLiteral("bandcamp:b:1:2")).isEmpty());
    QVERIFY(BandcampService::albumDetailsUrl(QStringLiteral("bandcamp:a::2")).isEmpty());
    QVERIFY(BandcampService::artistDetailsUrl(QStringLiteral("bandcamp:a:1:2")).isEmpty());
    QVERIFY(!BandcampService::isMediaId(QStringLiteral("https://x.bandcamp.com/album/y")));
    QCOMPARE(BandcampService::searchUrl(QStringLiteral("sufjan stevens")).toString(),
             QStringLiteral("https://bandcamp.com/api/fuzzysearch/2/app_autocomplete?q=sufjan stevens"));
}

QTEST_MAIN(BandcampServiceTest)
#include "test_bandcamp_service.moc"
