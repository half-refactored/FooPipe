#include <QDateTime>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include "core/database/DatabaseManager.h"
#include "core/subscriptions/SubscriptionFeeds.h"
#include "services/bandcamp/BandcampService.h"
#include "services/mediaccc/MediaCCCService.h"
#include "services/peertube/PeerTubeService.h"
#include "services/soundcloud/SoundCloudService.h"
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
    void parsesSoundCloudUserFeed();
    void parsesBandcampDiscography();
    void parsesYouTubeChannelTab();
    void undatedItemsCountAsNewOnlyLater();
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
    QCOMPARE(feedUrl(QStringLiteral("soundcloud"), QStringLiteral("1647047558")).toString(),
             QStringLiteral("https://feeds.soundcloud.com/users/soundcloud:users:1647047558/sounds.rss"));
    QCOMPARE(feedUrl(QStringLiteral("bandcamp"), QStringLiteral("203035041")).toString(),
             QStringLiteral("https://bandcamp.com/api/mobile/24/band_details?band_id=203035041"));
    // Only numeric IDs: a user name or page would give a wrong feed.
    QVERIFY(feedUrl(QStringLiteral("soundcloud"), QStringLiteral("someone")).isEmpty());
    QVERIFY(feedUrl(QStringLiteral("bandcamp"), QStringLiteral("music.example.com")).isEmpty());
    QVERIFY(feedUrl(QStringLiteral("youtube"), QString()).isEmpty());
    for (const char* service : {"youtube", "peertube", "mediaccc", "soundcloud", "bandcamp"}) {
        QVERIFY2(supportsSubscriptions(QString::fromLatin1(service)), service);
    }
    QVERIFY(!supportsSubscriptions(QStringLiteral("youtube_music")));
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

void SubscriptionFeedsTest::parsesSoundCloudUserFeed()
{
    QList<SearchResult> items;
    QVERIFY(foopipe::subs::parseFeed(QStringLiteral("soundcloud"), QStringLiteral("1647047558"),
                                     fixture(QStringLiteral("soundcloud_user_feed_fixture.xml")), items));
    QCOMPARE(items.size(), 2);
    const SearchResult& first = items.first();
    QCOMPARE(first.id, QStringLiteral("2447986227"));
    QCOMPARE(first.type, QStringLiteral("track"));
    QCOMPARE(first.author, QStringLiteral("ngnguyenanh"));
    QCOMPARE(first.channelId, QStringLiteral("1647047558"));
    QCOMPARE(first.channelName, QStringLiteral("ngnguyenanh"));
    QCOMPARE(first.channelUrl, QStringLiteral("https://soundcloud.com/ngnguyenanh"));
    QVERIFY(first.url.toString().startsWith(QStringLiteral("https://soundcloud.com/ngnguyenanh/")));
    QCOMPARE(first.durationSeconds, 20 * 60 + 1);
    QVERIFY(first.thumbnailUrl.toString().startsWith(QStringLiteral("https://i1.sndcdn.com/")));
    // Tue, 01 Dec 2026 08:50:31 +0000
    QCOMPARE(first.publishedAt, foopipe::subs::parseTimestamp(QStringLiteral("2026-12-01T08:50:31Z")));
    QCOMPARE(items.at(1).durationSeconds, 4 * 60 + 47);
}

void SubscriptionFeedsTest::parsesBandcampDiscography()
{
    QList<SearchResult> items;
    QVERIFY(foopipe::subs::parseFeed(QStringLiteral("bandcamp"), QStringLiteral("203035041"),
                                     fixture(QStringLiteral("bandcamp_band_details_fixture.json")), items));
    QCOMPARE(items.size(), 3);
    // Newest first, although the API listed "Javelin" (2023) first.
    QCOMPARE(items.at(0).title, QStringLiteral("Worst Christmas Ever!"));
    QCOMPARE(items.at(2).title, QStringLiteral("Javelin"));
    const SearchResult& first = items.first();
    QCOMPARE(first.id, QStringLiteral("bandcamp:a:203035041:3962118479"));
    QCOMPARE(first.type, QStringLiteral("album"));
    QCOMPARE(first.author, QStringLiteral("Sufjan Stevens"));
    QCOMPARE(first.channelId, QStringLiteral("203035041"));
    QCOMPARE(first.channelName, QStringLiteral("Sufjan Stevens"));
    QCOMPARE(first.url.toString(), QStringLiteral("https://music.sufjan.com"));
    QCOMPARE(first.thumbnailUrl.toString(), QStringLiteral("https://f4.bcbits.com/img/a3187633425_2.jpg"));
    QCOMPARE(first.publishedAt, foopipe::subs::parseTimestamp(QStringLiteral("2026-11-06T00:00:00Z")));
    // The ID is enough to play it.
    QCOMPARE(BandcampService::albumDetailsUrl(first.id).toString(),
             QStringLiteral("https://bandcamp.com/api/mobile/24/tralbum_details?band_id=203035041&tralbum_id=3962118479&tralbum_type=a"));
}

void SubscriptionFeedsTest::parsesYouTubeChannelTab()
{
    using namespace foopipe::subs;
    QVERIFY(youTubeChannelTabArguments(QStringLiteral("UC1")).last().endsWith(QStringLiteral("/channel/UC1/videos")));
    QList<SearchResult> items;
    QVERIFY(parseYouTubeChannelTab(fixture(QStringLiteral("youtube_channel_tab_fixture.json")),
                                   QStringLiteral("UC_x5XG1OV2P6uZZ5FSM9Ttw"), items));
    QCOMPARE(items.size(), 3);
    const SearchResult& first = items.first();
    QCOMPARE(first.id, QStringLiteral("2wvRG12xP1c"));
    QCOMPARE(first.url.toString(), QStringLiteral("https://www.youtube.com/watch?v=2wvRG12xP1c"));
    QCOMPARE(first.durationSeconds, 294);
    QCOMPARE(first.channelId, QStringLiteral("UC_x5XG1OV2P6uZZ5FSM9Ttw"));
    QCOMPARE(first.channelName, QStringLiteral("Google for Developers"));
    QVERIFY(first.thumbnailUrl.toString().startsWith(QStringLiteral("https://i.ytimg.com/vi/2wvRG12xP1c/")));
    QCOMPARE(first.publishedAt, qint64(0));
}

void SubscriptionFeedsTest::undatedItemsCountAsNewOnlyLater()
{
    QTemporaryDir dir;
    DatabaseManager db;
    QVERIFY(db.open(dir.filePath(QStringLiteral("subs.db"))));
    QVERIFY(db.addSubscription(QStringLiteral("youtube"), QStringLiteral("UC1"), QStringLiteral("One")));
    auto undated = [](const QString& id) {
        QVariantMap item;
        item.insert(QStringLiteral("mediaId"), id);
        item.insert(QStringLiteral("title"), id);
        item.insert(QStringLiteral("undated"), true);
        return QVariant(item);
    };
    // First fetch (newest first): no dates, channel order kept.
    QVERIFY(db.storeSubscriptionItems(QStringLiteral("youtube"), QStringLiteral("UC1"),
                                      {undated(QStringLiteral("v3")), undated(QStringLiteral("v2")), undated(QStringLiteral("v1"))}));
    QVariantList stored = db.subscriptionItems();
    QCOMPARE(stored.size(), 3);
    QCOMPARE(stored.at(0).toMap().value(QStringLiteral("id")).toString(), QStringLiteral("v3"));
    QCOMPARE(stored.at(2).toMap().value(QStringLiteral("id")).toString(), QStringLiteral("v1"));
    for (const QVariant& item : stored) {
        QCOMPARE(item.toMap().value(QStringLiteral("publishedAt")).toLongLong(), qint64(0));
    }
    // Later fetch: the unknown video is new (published now), known ones keep 0.
    const qint64 before = QDateTime::currentSecsSinceEpoch();
    QVERIFY(db.storeSubscriptionItems(QStringLiteral("youtube"), QStringLiteral("UC1"),
                                      {undated(QStringLiteral("v4")), undated(QStringLiteral("v3")), undated(QStringLiteral("v2"))}));
    stored = db.subscriptionItems();
    QCOMPARE(stored.size(), 4);
    QCOMPARE(stored.at(0).toMap().value(QStringLiteral("id")).toString(), QStringLiteral("v4"));
    QVERIFY(stored.at(0).toMap().value(QStringLiteral("publishedAt")).toLongLong() >= before);
    QCOMPARE(stored.at(1).toMap().value(QStringLiteral("id")).toString(), QStringLiteral("v3"));
    QCOMPARE(stored.at(1).toMap().value(QStringLiteral("publishedAt")).toLongLong(), qint64(0));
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

    const QByteArray soundCloudJson =
        "{\"entries\":[{\"id\":\"2444399448\",\"title\":\"Track\",\"uploader\":\"Someone\","
        "\"uploader_id\":\"1647047558\",\"uploader_url\":\"https://soundcloud.com/someone\","
        "\"webpage_url\":\"https://soundcloud.com/someone/track\"}]}";
    SoundCloudService soundCloud;
    QVERIFY(soundCloud.parseSearch(soundCloudJson, results));
    QCOMPARE(results.first().channelId, QStringLiteral("1647047558"));
    QCOMPARE(results.first().channelName, QStringLiteral("Someone"));
    QCOMPARE(results.first().channelUrl, QStringLiteral("https://soundcloud.com/someone"));

    BandcampService bandcamp;
    QVERIFY(bandcamp.parseSearch(fixture(QStringLiteral("bandcamp_search_fixture.json")), results));
    QCOMPARE(results.first().channelId, QStringLiteral("203035041"));
    QCOMPARE(results.first().channelName, QStringLiteral("Sufjan Stevens"));
    QCOMPARE(results.first().channelUrl, QStringLiteral("https://music.sufjan.com"));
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
