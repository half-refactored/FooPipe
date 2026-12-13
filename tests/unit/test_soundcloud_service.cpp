#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

#include "core/extraction/ServiceRegistry.h"
#include "models/MediaModels.h"
#include "services/soundcloud/SoundCloudService.h"

class StubService : public ServiceInterface
{
public:
    QString serviceName() const override { return QStringLiteral("Stub"); }
    QString serviceId() const override { return QStringLiteral("stub"); }
    bool supportsSearch() const override { return true; }
    bool supportsVideoDetails() const override { return true; }
    bool supportsStreamExtraction() const override { return true; }
    bool canHandleUrl(const QString& url) const override
    {
        return url.contains(QStringLiteral("example.com"));
    }
    bool parseSearch(const QByteArray& payload, QList<SearchResult>& results) const override
    {
        Q_UNUSED(payload);
        results.clear();
        return true;
    }
};

class FoopipeCoreTests : public QObject
{
    Q_OBJECT

private slots:
    void registerAndLookup();
    void fixtureJsonLoads();
    void parseTrackFixture();
    void parseYtDlpSearchResults();
};

void FoopipeCoreTests::registerAndLookup()
{
    ServiceRegistry registry;
    StubService service;

    registry.registerService(&service);
    QVERIFY(registry.contains("stub"));
    QVERIFY(registry.service("stub") != nullptr);
    QCOMPARE(registry.serviceIds().size(), 1);
}

void FoopipeCoreTests::fixtureJsonLoads()
{
    const QString fixturePath = QStringLiteral(FooPipe_SOURCE_DIR) + QStringLiteral("/tests/fixtures/search_result_fixture.json");
    QFile fixture(fixturePath);
    QVERIFY(fixture.exists());
    QVERIFY(fixture.open(QIODevice::ReadOnly));

    const QByteArray data = fixture.readAll();
    const QJsonDocument document = QJsonDocument::fromJson(data);
    QVERIFY(document.isObject());

    const QJsonObject object = document.object();
    QCOMPARE(object["title"].toString(), QStringLiteral("Example video"));
    QCOMPARE(object["type"].toString(), QStringLiteral("video"));
}

void FoopipeCoreTests::parseTrackFixture()
{
    const QString fixturePath = QStringLiteral(FooPipe_SOURCE_DIR) + QStringLiteral("/tests/fixtures/soundcloud_track_fixture.json");
    QFile fixture(fixturePath);
    QVERIFY(fixture.exists());
    QVERIFY(fixture.open(QIODevice::ReadOnly));

    QByteArray payload = fixture.readAll();
    SoundCloudService service;
    Video video;

    QVERIFY(service.parseTrack(payload, video));
    QCOMPARE(video.title, QStringLiteral("Example track"));
    QCOMPARE(video.author, QStringLiteral("Test Artist"));
    QVERIFY(!video.audioStreams.isEmpty());
    QCOMPARE(video.audioStreams.first().url, QStringLiteral("https://api.soundcloud.com/tracks/1234/stream?client_id=demo"));
    QCOMPARE(video.durationSeconds, 210);
}

void FoopipeCoreTests::parseYtDlpSearchResults()
{
    SoundCloudService service;
    QList<SearchResult> results;
    const QByteArray payload = R"({"entries":[{"id":"1528525069","title":"Popular track","uploader":"Test artist","webpage_url":"https://soundcloud.com/test/popular-track","thumbnail":"https://soundcloud.com/thumb.jpg"}]})";

    QVERIFY(service.parseSearch(payload, results));
    QCOMPARE(results.size(), 1);
    QCOMPARE(results.first().id, QStringLiteral("1528525069"));
    QCOMPARE(results.first().author, QStringLiteral("Test artist"));
    QCOMPARE(results.first().url.toString(), QStringLiteral("https://soundcloud.com/test/popular-track"));
}

QTEST_MAIN(FoopipeCoreTests)
#include "test_soundcloud_service.moc"
