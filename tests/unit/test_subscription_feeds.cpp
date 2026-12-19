#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include "core/database/DatabaseManager.h"
#include "core/subscriptions/SubscriptionFeeds.h"
#include "services/mediaccc/MediaCCCService.h"
#include "services/peertube/PeerTubeService.h"
#include "services/youtube/YouTubeService.h"

namespace
{
QByteArray fixture(const QString& name)
{
    QFile file(QStringLiteral(FooPipe_SOURCE_DIR) + QStringLiteral("/tests/fixtures/") + name);
    if (!file.open(QIODevice::ReadOnly)) {
        return QByteArray();
    }
    return file.readAll();
}
}

class SubscriptionFeedsTest : public QObject
{
    Q_OBJECT

private slots:
    void feedUrls();
    void parsesYouTubeAtomFeed();
    void parsesPeerTubeChannelVideos();
    void parsesMediaCccConference();
    void searchResultsCarryTheChannel();
    void storesItemsAndTrimsPerChannel();
    void unsubscribeRemovesItems();
};

void SubscriptionFeedsTest::feedUrls()
{
    using namespace foopipe::subs;
    QCOMPARE(feedUrl(QStringLiteral("youtube"), QStringLiteral("UC_x5XG1OV2P6uZZ5FSM9Ttw")).toString(),
             QStringLiteral("https://www.youtube.com/feeds/videos.xml?channel_id=UC_x5XG1OV2P6uZZ5FSM9Ttw"));
    QCOMPARE(feedUrl(QStringLiteral("peertube"), QStringLiteral("game_gubbins@spectra.video")).toString(),
             QStringLiteral("https://spectra.video/api/v1/video-channels/game_gubbins/videos?sort=-publishedAt&count=15"));
    QCOMPARE(feedUrl(QStringLiteral("mediaccc"), QStringLiteral("nook26")).toString(),
             QStringLiteral("https://api.media.ccc.de/public/conferences/nook26"));
    QVERIFY(feedUrl(QStringLiteral("peertube"), QStringLiteral("no-host")).isEmpty());
    QVERIFY(feedUrl(QStringLiteral("soundcloud"), QStringLiteral("someone")).isEmpty());
    QVERIFY(feedUrl(QStringLiteral("youtube"), QString()).isEmpty());
    QVERIFY(supportsSubscriptions(QStringLiteral("mediaccc")));
    QVERIFY(!supportsSubscriptions(QStringLiteral("bandcamp")));
}

void SubscriptionFeedsTest::parsesYouTubeAtomFeed()
{
    QList<SearchResult> items;
    QVERIFY(foopipe::subs::parseYouTubeAtom(fixture(QStringLiteral("youtube_channel_feed_fixture.xml")), items));
    QCOMPARE(items.size(), 2);
    const SearchResult& first = items.first();
    QVERIFY(!first.id.isEmpty());
    QVERIFY(!first.title.isEmpty());
    QCOMPARE(first.channelId, QStringLiteral("UC_x5XG1OV2P6uZZ5FSM9Ttw"));
    QCOMPARE(first.channelName, QStringLiteral("Google for Developers"));
    QCOMPARE(first.url.toString(), QStringLiteral("https://www.youtube.com/watch?v=") + first.id);
    QVERIFY(first.thumbnailUrl.toString().contains(first.id));
    QVERIFY(first.publishedAt > 1700000000);
    QVERIFY(items.at(0).publishedAt >= items.at(1).publishedAt);
}

void SubscriptionFeedsTest::parsesPeerTubeChannelVideos()
{
    QList<SearchResult> items;
    QVERIFY(foopipe::subs::parsePeerTubeChannelVideos(fixture(QStringLiteral("peertube_channel_videos_fixture.json")),
                                                      QStringLiteral("game_gubbins@spectra.video"), items));
    QCOMPARE(items.size(), 2);
    const SearchResult& first = items.first();
    QCOMPARE(first.channelId, QStringLiteral("game_gubbins@spectra.video"));
    QCOMPARE(first.channelName, QStringLiteral("Game Gubbins"));
    QCOMPARE(first.durationSeconds, 3168);
    QVERIFY(first.url.toString().startsWith(QStringLiteral("https://spectra.video/videos/watch/")));
    QVERIFY(first.thumbnailUrl.toString().startsWith(QStringLiteral("https://spectra.video/lazy-static/")));
    QCOMPARE(first.publishedAt, foopipe::subs::parseTimestamp(QStringLiteral("2026-12-12T16:18:43.706Z")));
}

void SubscriptionFeedsTest::parsesMediaCccConference()
{
    QList<SearchResult> items;
    QVERIFY(foopipe::subs::parseMediaCccConference(fixture(QStringLiteral("mediaccc_conference_fixture.json")), items));
    QCOMPARE(items.size(), 2);
    QCOMPARE(items.first().title, QStringLiteral("MakerFaire in Lübeck?!"));
    QCOMPARE(items.first().channelId, QStringLiteral("nook26"));
    QCOMPARE(items.first().channelName, QStringLiteral("NooK 2026"));
    QCOMPARE(items.first().durationSeconds, 570);
    QCOMPARE(items.first().publishedAt, foopipe::subs::parseTimestamp(QStringLiteral("2026-12-13T00:00:00.000+01:00")));
    QVERIFY(items.first().publishedAt > 0);
}

void SubscriptionFeedsTest::searchResultsCarryTheChannel()
{
    QList<SearchResult> results;
    MediaCCCService mediaCcc;
    QVERIFY(mediaCcc.parseSearch(fixture(QStringLiteral("mediaccc_search_fixture.json")), results));
    // Fixtures without conference_url simply have no channel.
    for (const SearchResult& result : results) {
        QVERIFY(result.channelId.isEmpty() || !result.channelName.isEmpty());
    }

    const QByteArray peerTubeJson =
        "{\"data\":[{\"uuid\":\"u1\",\"name\":\"Talk\",\"url\":\"https://spectra.video/videos/watch/u1\","
        "\"channel\":{\"name\":\"game_gubbins\",\"host\":\"spectra.video\",\"displayName\":\"Game Gubbins\","
        "\"url\":\"https://spectra.video/video-channels/game_gubbins\"}}]}";
    PeerTubeService peerTube;
    QVERIFY(peerTube.parseSearch(peerTubeJson, results));
    QCOMPARE(results.first().channelId, QStringLiteral("game_gubbins@spectra.video"));
    QCOMPARE(results.first().channelName, QStringLiteral("Game Gubbins"));

    const QByteArray youTubeJson =
        "{\"entries\":[{\"id\":\"abc\",\"title\":\"Video\",\"channel\":\"Chan\",\"channel_id\":\"UCxyz\","
        "\"channel_url\":\"https://www.youtube.com/channel/UCxyz\"}]}";
    YouTubeService youTube;
    QVERIFY(youTube.parseSearch(youTubeJson, results));
    QCOMPARE(results.first().channelId, QStringLiteral("UCxyz"));
    QCOMPARE(results.first().channelName, QStringLiteral("Chan"));

    const QByteArray mediaCccJson =
        "{\"events\":[{\"guid\":\"g1\",\"title\":\"Talk\",\"conference_title\":\"NooK 2026\","
        "\"conference_url\":\"https://api.media.ccc.de/public/conferences/nook26\"}]}";
    QVERIFY(mediaCcc.parseSearch(mediaCccJson, results));
    QCOMPARE(results.first().channelId, QStringLiteral("nook26"));
    QCOMPARE(results.first().channelName, QStringLiteral("NooK 2026"));
}

void SubscriptionFeedsTest::storesItemsAndTrimsPerChannel()
{
    QTemporaryDir dir;
    DatabaseManager db;
    QVERIFY(db.open(dir.filePath(QStringLiteral("subs.db"))));
    QVERIFY(db.addSubscription(QStringLiteral("mediaccc"), QStringLiteral("nook26"), QStringLiteral("NooK 2026"),
                               QStringLiteral("https://media.ccc.de/c/nook26"), QString()));
    QVERIFY(db.isSubscribed(QStringLiteral("mediaccc"), QStringLiteral("nook26")));
    QVERIFY(!db.isSubscribed(QStringLiteral("mediaccc"), QStringLiteral("39c3")));

    QVariantList items;
    for (int i = 0; i < 5; ++i) {
        QVariantMap item;
        item.insert(QStringLiteral("mediaId"), QStringLiteral("m%1").arg(i));
        item.insert(QStringLiteral("title"), QStringLiteral("Talk %1").arg(i));
        item.insert(QStringLiteral("publishedAt"), 1000 + i);
        items.append(item);
    }
    QVERIFY(db.storeSubscriptionItems(QStringLiteral("mediaccc"), QStringLiteral("nook26"), items, 3));
    // Storing again updates instead of duplicating.
    QVERIFY(db.storeSubscriptionItems(QStringLiteral("mediaccc"), QStringLiteral("nook26"), items, 3));

    const QVariantList stored = db.subscriptionItems();
    QCOMPARE(stored.size(), 3);
    QCOMPARE(stored.first().toMap().value(QStringLiteral("id")).toString(), QStringLiteral("m4"));
    QCOMPARE(stored.first().toMap().value(QStringLiteral("channelName")).toString(), QStringLiteral("NooK 2026"));
    QCOMPARE(stored.last().toMap().value(QStringLiteral("id")).toString(), QStringLiteral("m2"));

    QVERIFY(db.setSubscriptionChecked(QStringLiteral("mediaccc"), QStringLiteral("nook26"), 2000, QStringLiteral("timeout")));
    const QVariantMap channel = db.subscriptions().first().toMap();
    QCOMPARE(channel.value(QStringLiteral("lastCheckedAt")).toLongLong(), 2000);
    QCOMPARE(channel.value(QStringLiteral("lastError")).toString(), QStringLiteral("timeout"));
    QCOMPARE(channel.value(QStringLiteral("channelUrl")).toString(), QStringLiteral("https://media.ccc.de/c/nook26"));
    QVERIFY(channel.value(QStringLiteral("addedAt")).toLongLong() > 0);
}

void SubscriptionFeedsTest::unsubscribeRemovesItems()
{
    QTemporaryDir dir;
    DatabaseManager db;
    QVERIFY(db.open(dir.filePath(QStringLiteral("subs.db"))));
    QVERIFY(db.addSubscription(QStringLiteral("youtube"), QStringLiteral("UC1"), QStringLiteral("One")));
    QVariantMap item;
    item.insert(QStringLiteral("mediaId"), QStringLiteral("v1"));
    item.insert(QStringLiteral("title"), QStringLiteral("Video"));
    QVERIFY(db.storeSubscriptionItems(QStringLiteral("youtube"), QStringLiteral("UC1"), {item}));
    QCOMPARE(db.subscriptionItems().size(), 1);
    QVERIFY(db.removeSubscription(QStringLiteral("youtube"), QStringLiteral("UC1")));
    QCOMPARE(db.subscriptionItems().size(), 0);
    QVERIFY(db.subscriptions().isEmpty());
}

QTEST_MAIN(SubscriptionFeedsTest)
#include "test_subscription_feeds.moc"
