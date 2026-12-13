#include <QFile>
#include <QJsonDocument>
#include <QTest>

#include "models/MediaModels.h"
#include "services/peertube/PeerTubeService.h"

class PeerTubeServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void parseVideoFixture();
    void parseSearchFixture();
    void parseLiveSearchIdentifiers();
};

void PeerTubeServiceTest::parseVideoFixture()
{
    const QString fixturePath = QStringLiteral(FooPipe_SOURCE_DIR) + QStringLiteral("/tests/fixtures/peertube_video_fixture.json");
    QFile fixture(fixturePath);
    QVERIFY(fixture.exists());
    QVERIFY(fixture.open(QIODevice::ReadOnly));

    const QByteArray payload = fixture.readAll();
    PeerTubeService service;
    Video video;

    QVERIFY(service.parseVideo(payload, video));
    QCOMPARE(video.title, QStringLiteral("Example PeerTube video"));
    QCOMPARE(video.author, QStringLiteral("Example account"));
    QVERIFY(!video.videoStreams.isEmpty());
    QCOMPARE(video.videoStreams.first().height, 720);
    QCOMPARE(video.durationSeconds, 240);
}

void PeerTubeServiceTest::parseSearchFixture()
{
    const QString fixturePath = QStringLiteral(FooPipe_SOURCE_DIR) + QStringLiteral("/tests/fixtures/peertube_search_fixture.json");
    QFile fixture(fixturePath);
    QVERIFY(fixture.exists());
    QVERIFY(fixture.open(QIODevice::ReadOnly));

    const QByteArray payload = fixture.readAll();
    PeerTubeService service;
    QList<SearchResult> results;

    QVERIFY(service.parseSearch(payload, results));
    QCOMPARE(results.size(), 1);
    QCOMPARE(results.first().title, QStringLiteral("Search result example"));
    QCOMPARE(results.first().type, QStringLiteral("video"));
}

void PeerTubeServiceTest::parseLiveSearchIdentifiers()
{
    PeerTubeService service;
    QList<SearchResult> results;
    const QByteArray payload = R"({"data":[{"id":135548,"uuid":"video-uuid","name":"Live result","url":"https://peertube.tv/videos/watch/video-uuid","thumbnailPath":"/lazy-static/thumbnails/sample.jpg"}]})";

    QVERIFY(service.parseSearch(payload, results));
    QCOMPARE(results.size(), 1);
    QCOMPARE(results.first().id, QStringLiteral("video-uuid"));
    QCOMPARE(results.first().thumbnailUrl.toString(), QStringLiteral("https://peertube.tv/lazy-static/thumbnails/sample.jpg"));
}

QTEST_MAIN(PeerTubeServiceTest)
#include "test_peertube_service.moc"
