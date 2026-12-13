#include <QFile>
#include <QTest>

#include "models/MediaModels.h"
#include "services/mediaccc/MediaCCCService.h"

class MediaCCCServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void parseVideoFixture();
    void parseSearchFixture();
    void parseRecentEventsResponse();
};

void MediaCCCServiceTest::parseVideoFixture()
{
    const QString fixturePath = QStringLiteral(FooPipe_SOURCE_DIR) + QStringLiteral("/tests/fixtures/mediaccc_video_fixture.json");
    QFile fixture(fixturePath);
    QVERIFY(fixture.exists());
    QVERIFY(fixture.open(QIODevice::ReadOnly));

    const QByteArray payload = fixture.readAll();
    MediaCCCService service;
    Video video;

    QVERIFY(service.parseVideo(payload, video));
    QCOMPARE(video.title, QStringLiteral("Chaos Computer Club example talk"));
    QCOMPARE(video.author, QStringLiteral("23c3"));
    QVERIFY(!video.videoStreams.isEmpty());
    QCOMPARE(video.videoStreams.first().height, 720);
}

void MediaCCCServiceTest::parseSearchFixture()
{
    const QString fixturePath = QStringLiteral(FooPipe_SOURCE_DIR) + QStringLiteral("/tests/fixtures/mediaccc_search_fixture.json");
    QFile fixture(fixturePath);
    QVERIFY(fixture.exists());
    QVERIFY(fixture.open(QIODevice::ReadOnly));

    const QByteArray payload = fixture.readAll();
    MediaCCCService service;
    QList<SearchResult> results;

    QVERIFY(service.parseSearch(payload, results));
    QCOMPARE(results.size(), 1);
    QCOMPARE(results.first().title, QStringLiteral("Example CCC talk"));
    QCOMPARE(results.first().type, QStringLiteral("video"));
}

void MediaCCCServiceTest::parseRecentEventsResponse()
{
    MediaCCCService service;
    QList<SearchResult> results;
    const QByteArray payload = R"({"events":[{"guid":"talk-1","title":"Recent talk","conference_title":"Example event","frontend_link":"https://media.ccc.de/v/talk-1","thumb_url":"https://media.ccc.de/thumb.jpg"}]})";

    QVERIFY(service.parseSearch(payload, results));
    QCOMPARE(results.size(), 1);
    QCOMPARE(results.first().id, QStringLiteral("talk-1"));
    QCOMPARE(results.first().author, QStringLiteral("Example event"));
    QCOMPARE(results.first().thumbnailUrl.toString(), QStringLiteral("https://media.ccc.de/thumb.jpg"));
}

QTEST_MAIN(MediaCCCServiceTest)
#include "test_mediaccc_service.moc"
