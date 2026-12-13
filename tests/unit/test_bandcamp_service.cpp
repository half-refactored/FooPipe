#include <QFile>
#include <QTest>

#include "models/MediaModels.h"
#include "services/bandcamp/BandcampService.h"

class BandcampServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void parseAlbumFixture();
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

QTEST_MAIN(BandcampServiceTest)
#include "test_bandcamp_service.moc"
