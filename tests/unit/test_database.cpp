#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlQuery>

#include "app/Application.h"
#include "core/database/DatabaseManager.h"

class DatabaseManagerTest : public QObject
{
    Q_OBJECT

private slots:
    void settingsAndHistoryRoundTrip();
    void appSettingsAndSearchHistoryIntegration();
    void appHonorsHistoryPreferences();
    void appServiceCatalogIntegration();
    void appRecognisesLinks();
    void appSearchPipelineIntegration();
    void appSearchFailsClearlyWhenNetworkFails();
    void appVideoExtractionIntegration();
    void appBandcampAlbumExtraction();
    void appYouTubeExtractionIntegration();
    void appPlaybackAndDownloadIntegration();
    void subscriptionAndPlaylistRoundTrip();
    void watchHistoryRoundTrip();
    void playlistItemsAddMoveRemove();
    void historyDetailsRemoveAndClear();
};

void DatabaseManagerTest::settingsAndHistoryRoundTrip()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    const QString dbPath = tempDir.path() + QStringLiteral("/foopipe.db");
    DatabaseManager db;
    QVERIFY(db.open(dbPath));

    QVERIFY(db.setSetting(QStringLiteral("theme"), QStringLiteral("light")));
    QCOMPARE(db.getSetting(QStringLiteral("theme")), QStringLiteral("light"));
    QVERIFY(db.setSetting(QStringLiteral("theme"), QStringLiteral("true_black")));
    QCOMPARE(db.getSetting(QStringLiteral("theme")), QStringLiteral("true_black"));

    QVERIFY(db.addSearchHistory(QStringLiteral("cats"), QStringLiteral("soundcloud")));
    QStringList history = db.searchHistory();
    QVERIFY(history.contains(QStringLiteral("cats")));

    QVERIFY(db.addSearchHistory(QStringLiteral("cats"), QStringLiteral("soundcloud")));
    QCOMPARE(db.searchHistory().size(), 1);
}

void DatabaseManagerTest::appSettingsAndSearchHistoryIntegration()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    FooPipeApplication app;
    QVERIFY(app.openDatabase(tempDir.path() + QStringLiteral("/foopipe.db")));
    QVERIFY(app.setSetting(QStringLiteral("theme"), QStringLiteral("light")));
    QCOMPARE(app.getSetting(QStringLiteral("theme")).toString(), QStringLiteral("light"));
    QVERIFY(app.setSetting(QStringLiteral("theme"), QStringLiteral("true_black")));
    QCOMPARE(app.getSetting(QStringLiteral("theme")).toString(), QStringLiteral("true_black"));

    QVERIFY(app.saveSearch(QStringLiteral("cats"), QStringLiteral("soundcloud")));
    QVERIFY(app.recentSearches().contains(QStringLiteral("cats")));
}

void DatabaseManagerTest::appHonorsHistoryPreferences()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    FooPipeApplication app;
    QVERIFY(app.openDatabase(tempDir.path() + QStringLiteral("/foopipe.db")));
    QVERIFY(app.setSetting(QStringLiteral("saveSearchHistory"), QStringLiteral("false")));
    QVERIFY(app.setSetting(QStringLiteral("saveWatchHistory"), QStringLiteral("false")));

    QVERIFY(!app.saveSearch(QStringLiteral("private query"), QStringLiteral("youtube")));
    QVERIFY(app.recentSearches().isEmpty());
    QVERIFY(!app.saveWatchPosition(QStringLiteral("youtube"), QStringLiteral("video-1"), QStringLiteral("Private video"), 37));
    QVERIFY(app.watchHistory().isEmpty());
    QCOMPARE(app.playbackPosition(), 37);

    QVERIFY(app.setSetting(QStringLiteral("saveSearchHistory"), QStringLiteral("true")));
    QVERIFY(app.setSetting(QStringLiteral("saveWatchHistory"), QStringLiteral("true")));
    QVERIFY(app.saveSearch(QStringLiteral("saved query"), QStringLiteral("youtube")));
    QVERIFY(app.saveWatchPosition(QStringLiteral("youtube"), QStringLiteral("video-2"), QStringLiteral("Saved video"), 42));
    QCOMPARE(app.recentSearches().size(), 1);
    QCOMPARE(app.watchHistory().size(), 1);
}

void DatabaseManagerTest::appRecognisesLinks()
{
    QTemporaryDir tempDir;
    FooPipeApplication app;
    QVERIFY(app.openDatabase(tempDir.filePath(QStringLiteral("links.db"))));

    QVariantMap media = app.mediaForUrl(QStringLiteral("https://www.youtube.com/watch?v=dQw4w9WgXcQ&t=42"));
    QCOMPARE(media.value(QStringLiteral("serviceId")).toString(), QStringLiteral("youtube"));
    QCOMPARE(media.value(QStringLiteral("id")).toString(), QStringLiteral("dQw4w9WgXcQ"));
    QCOMPARE(app.mediaForUrl(QStringLiteral("https://youtu.be/dQw4w9WgXcQ")).value(QStringLiteral("id")).toString(),
             QStringLiteral("dQw4w9WgXcQ"));
    QCOMPARE(app.mediaForUrl(QStringLiteral("https://m.youtube.com/shorts/abcDEF12345")).value(QStringLiteral("id")).toString(),
             QStringLiteral("abcDEF12345"));
    QVERIFY(app.mediaForUrl(QStringLiteral("https://www.youtube.com/@somechannel")).isEmpty());

    media = app.mediaForUrl(QStringLiteral("https://media.ccc.de/v/40c3-3839-downward-facing-dialogue"));
    QCOMPARE(media.value(QStringLiteral("serviceId")).toString(), QStringLiteral("mediaccc"));
    QCOMPARE(media.value(QStringLiteral("url")).toString(), QStringLiteral("https://media.ccc.de/v/40c3-3839-downward-facing-dialogue"));
    QCOMPARE(app.mediaForUrl(QStringLiteral("https://spectra.video/w/abc123")).value(QStringLiteral("serviceId")).toString(),
             QStringLiteral("peertube"));
    QVERIFY(app.mediaForUrl(QStringLiteral("https://example.org/page")).isEmpty());
    QVERIFY(app.mediaForUrl(QStringLiteral("not a link")).isEmpty());
}

void DatabaseManagerTest::appServiceCatalogIntegration()
{
    FooPipeApplication app;

    const QStringList services = app.availableServices();
    QVERIFY(services.contains(QStringLiteral("soundcloud")));
    QVERIFY(services.contains(QStringLiteral("peertube")));
    QVERIFY(services.contains(QStringLiteral("youtube")));
    QVERIFY(services.contains(QStringLiteral("youtube_music")));
    QVERIFY(app.supportsSearch(QStringLiteral("soundcloud")));
    QVERIFY(app.supportsSearch(QStringLiteral("youtube")));
    QVERIFY(!app.supportsSearch(QStringLiteral("youtube_music")));
    QVERIFY(!app.supportsSearch(QStringLiteral("unknown")));
}

void DatabaseManagerTest::appSearchPipelineIntegration()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));

    const QUrl url(QStringLiteral("http://127.0.0.1:%1/tracks").arg(server.serverPort()));
    QObject::connect(&server, &QTcpServer::newConnection, [&server]() {
        QTcpSocket* socket = server.nextPendingConnection();
        if (!socket) {
            return;
        }

        QJsonObject user;
        user.insert(QStringLiteral("username"), QStringLiteral("Test Artist"));

        QJsonObject track;
        track.insert(QStringLiteral("id"), 1234);
        track.insert(QStringLiteral("title"), QStringLiteral("Example track"));
        track.insert(QStringLiteral("permalink_url"), QStringLiteral("https://soundcloud.com/testartist/example-track"));
        track.insert(QStringLiteral("artwork_url"), QStringLiteral("https://example.com/artwork.jpg"));
        track.insert(QStringLiteral("user"), user);

        QJsonArray collection;
        collection.append(track);

        QJsonObject payload;
        payload.insert(QStringLiteral("collection"), collection);

        const QByteArray response = QJsonDocument(payload).toJson(QJsonDocument::Compact);
        socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: " + QByteArray::number(response.size()) + "\r\nConnection: close\r\n\r\n" + response);
        socket->flush();
        socket->close();
        socket->deleteLater();
    });

    FooPipeApplication app;
    const QVariantList results = app.search(QStringLiteral("soundcloud"), QStringLiteral("cats"), url);
    QVERIFY(!results.isEmpty());
    QCOMPARE(results.first().toMap().value(QStringLiteral("title")).toString(), QStringLiteral("Example track"));
    QVERIFY(app.recentSearches().contains(QStringLiteral("cats")));
}

void DatabaseManagerTest::appSearchFailsClearlyWhenNetworkFails()
{
    FooPipeApplication app;
    const QVariantList results = app.search(QStringLiteral("soundcloud"), QStringLiteral("cats"), QUrl(QStringLiteral("https://example.invalid/not-found")));
    QVERIFY(results.isEmpty());
    QVERIFY(app.status().startsWith(QStringLiteral("Search failed:")));
}

void DatabaseManagerTest::appVideoExtractionIntegration()
{
    FooPipeApplication app;
    const QVariantMap video = app.extractVideo(QStringLiteral("soundcloud"), QStringLiteral("1234"),
        QUrl::fromLocalFile(QStringLiteral(FooPipe_SOURCE_DIR) + QStringLiteral("/tests/fixtures/soundcloud_track_fixture.json")));
    QVERIFY(!video.isEmpty());
    QCOMPARE(video.value(QStringLiteral("title")).toString(), QStringLiteral("Example track"));
    QVERIFY(!video.value(QStringLiteral("audioStreams")).toList().isEmpty());
}

void DatabaseManagerTest::appBandcampAlbumExtraction()
{
    FooPipeApplication app;
    const QVariantMap video = app.extractVideo(QStringLiteral("bandcamp"),
        QStringLiteral("bandcamp:a:203035041:3962118479"),
        QUrl::fromLocalFile(QStringLiteral(FooPipe_SOURCE_DIR) + QStringLiteral("/tests/fixtures/bandcamp_tralbum_fixture.json")));
    QCOMPARE(video.value(QStringLiteral("id")).toString(), QStringLiteral("bandcamp:a:203035041:3962118479"));
    QCOMPARE(video.value(QStringLiteral("title")).toString(), QStringLiteral("Worst Christmas Ever!"));
    QCOMPARE(video.value(QStringLiteral("channelId")).toString(), QStringLiteral("203035041"));
    // All tracks, in album order, for the player to go through.
    const QVariantList tracks = video.value(QStringLiteral("tracks")).toList();
    QCOMPARE(tracks.size(), 2);
    QCOMPARE(tracks.first().toMap().value(QStringLiteral("title")).toString(), QStringLiteral("Silent Night"));
    // Nothing plays yet: no track to switch to.
    QVERIFY(app.playingTracks().isEmpty());
    QVERIFY(!app.playTrack(1));
}

void DatabaseManagerTest::appYouTubeExtractionIntegration()
{
    FooPipeApplication app;
    const QVariantMap video = app.extractVideo(
        QStringLiteral("youtube"),
        QStringLiteral("dQw4w9WgXcQ"));

    if (video.value(QStringLiteral("id")).toString().isEmpty()) {
        QSKIP("Live YouTube extraction unavailable (needs network and yt-dlp)");
    }
    QCOMPARE(video.value(QStringLiteral("id")).toString(), QStringLiteral("dQw4w9WgXcQ"));
    QVERIFY(!video.value(QStringLiteral("title")).toString().isEmpty());
    QVERIFY(!video.value(QStringLiteral("audioStreams")).toList().isEmpty()
        || !video.value(QStringLiteral("videoStreams")).toList().isEmpty());
}

void DatabaseManagerTest::subscriptionAndPlaylistRoundTrip()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    DatabaseManager db;
    QVERIFY(db.open(tempDir.path() + QStringLiteral("/library.db")));
    QVERIFY(db.addSubscription(QStringLiteral("youtube"), QStringLiteral("channel-1"), QStringLiteral("Example Channel")));
    QCOMPARE(db.subscriptions().size(), 1);
    QVERIFY(db.createPlaylist(QStringLiteral("Favorites")));
    QCOMPARE(db.playlists().size(), 1);
}

void DatabaseManagerTest::playlistItemsAddMoveRemove()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    DatabaseManager db;
    QVERIFY(db.open(tempDir.path() + QStringLiteral("/playlists.db")));
    QVERIFY(db.createPlaylist(QStringLiteral("Mix")));
    const int playlistId = db.playlistIdByName(QStringLiteral("Mix"));
    QVERIFY(playlistId >= 0);

    auto media = [](const QString& id) {
        QVariantMap item;
        item.insert(QStringLiteral("serviceId"), QStringLiteral("youtube"));
        item.insert(QStringLiteral("mediaId"), id);
        item.insert(QStringLiteral("title"), QStringLiteral("Title ") + id);
        item.insert(QStringLiteral("durationSeconds"), 61);
        return item;
    };
    QVERIFY(db.addPlaylistItem(playlistId, media(QStringLiteral("a"))));
    QVERIFY(db.addPlaylistItem(playlistId, media(QStringLiteral("b"))));
    QVERIFY(db.addPlaylistItem(playlistId, media(QStringLiteral("c"))));
    QVERIFY(!db.addPlaylistItem(playlistId, media(QStringLiteral("b")))); // duplicate

    auto ids = [&]() {
        QStringList result;
        for (const QVariant& item : db.playlistItems(playlistId)) {
            result.append(item.toMap().value(QStringLiteral("id")).toString());
        }
        return result;
    };
    QCOMPARE(ids(), (QStringList{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")}));
    QCOMPARE(db.playlists().first().toMap().value(QStringLiteral("itemCount")).toInt(), 3);
    QCOMPARE(db.playlistItems(playlistId).first().toMap().value(QStringLiteral("durationSeconds")).toInt(), 61);

    const int itemC = db.playlistItems(playlistId).at(2).toMap().value(QStringLiteral("itemId")).toInt();
    QVERIFY(db.movePlaylistItem(itemC, -1));
    QCOMPARE(ids(), (QStringList{QStringLiteral("a"), QStringLiteral("c"), QStringLiteral("b")}));
    QVERIFY(db.movePlaylistItem(itemC, -1));
    QVERIFY(!db.movePlaylistItem(itemC, -1)); // already first
    QCOMPARE(ids(), (QStringList{QStringLiteral("c"), QStringLiteral("a"), QStringLiteral("b")}));

    const int itemA = db.playlistItems(playlistId).at(1).toMap().value(QStringLiteral("itemId")).toInt();
    QVERIFY(db.removePlaylistItem(itemA));
    QCOMPARE(ids(), (QStringList{QStringLiteral("c"), QStringLiteral("b")}));
    const int itemB = db.playlistItems(playlistId).at(1).toMap().value(QStringLiteral("itemId")).toInt();
    QVERIFY(db.movePlaylistItem(itemB, -1)); // positions stay contiguous after removal
    QCOMPARE(ids(), (QStringList{QStringLiteral("b"), QStringLiteral("c")}));

    QVERIFY(db.deletePlaylist(playlistId));
    QVERIFY(db.playlists().isEmpty());
    QVERIFY(db.playlistItems(playlistId).isEmpty());
}

void DatabaseManagerTest::historyDetailsRemoveAndClear()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    const QString path = tempDir.path() + QStringLiteral("/old.db");

    // A database from before 0.1.21, without the detail columns.
    {
        QSqlDatabase old = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("old"));
        old.setDatabaseName(path);
        QVERIFY(old.open());
        QSqlQuery query(old);
        QVERIFY(query.exec(QStringLiteral("CREATE TABLE watch_history (id INTEGER PRIMARY KEY AUTOINCREMENT, service_id TEXT NOT NULL, media_id TEXT NOT NULL, title TEXT NOT NULL, position_seconds INTEGER NOT NULL DEFAULT 0, updated_at INTEGER NOT NULL, UNIQUE(service_id, media_id))")));
        QVERIFY(query.exec(QStringLiteral("INSERT INTO watch_history(service_id, media_id, title, position_seconds, updated_at) VALUES('youtube', 'old', 'Old entry', 42, 1)")));
        old.close();
    }
    QSqlDatabase::removeDatabase(QStringLiteral("old"));

    DatabaseManager db;
    QVERIFY(db.open(path));
    QCOMPARE(db.watchHistory().size(), 1);
    QCOMPARE(db.watchHistory().first().toMap().value(QStringLiteral("positionSeconds")).toInt(), 42);

    QVERIFY(db.saveWatchHistory(QStringLiteral("soundcloud"), QStringLiteral("track"), QStringLiteral("Track"), 0));
    QVERIFY(db.saveWatchDetails(QStringLiteral("soundcloud"), QStringLiteral("track"),
                                QStringLiteral("https://soundcloud.com/a/track"), QStringLiteral("Artist"),
                                QStringLiteral("https://example.org/t.jpg"), 185));
    QVERIFY(db.saveWatchHistory(QStringLiteral("soundcloud"), QStringLiteral("track"), QStringLiteral("Track"), 30));
    QVariantMap track;
    for (const QVariant& entry : db.watchHistory()) {
        if (entry.toMap().value(QStringLiteral("mediaId")) == QStringLiteral("track")) {
            track = entry.toMap();
        }
    }
    QCOMPARE(track.value(QStringLiteral("url")).toString(), QStringLiteral("https://soundcloud.com/a/track"));
    QCOMPARE(track.value(QStringLiteral("author")).toString(), QStringLiteral("Artist"));
    QCOMPARE(track.value(QStringLiteral("durationSeconds")).toInt(), 185);
    QCOMPARE(track.value(QStringLiteral("positionSeconds")).toInt(), 30); // position updates keep the details

    QVERIFY(db.removeWatchHistory(QStringLiteral("youtube"), QStringLiteral("old")));
    QCOMPARE(db.watchHistory().size(), 1);
    QVERIFY(db.clearWatchHistory());
    QVERIFY(db.watchHistory().isEmpty());

    QVERIFY(db.addSearchHistory(QStringLiteral("cats"), QStringLiteral("youtube")));
    QVERIFY(db.addSearchHistory(QStringLiteral("dogs"), QStringLiteral("youtube")));
    QVERIFY(db.removeSearchHistory(QStringLiteral("cats")));
    QCOMPARE(db.searchHistory(), QStringList{QStringLiteral("dogs")});
    QVERIFY(db.clearSearchHistory());
    QVERIFY(db.searchHistory().isEmpty());
}

void DatabaseManagerTest::watchHistoryRoundTrip()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    DatabaseManager db;
    QVERIFY(db.open(tempDir.path() + QStringLiteral("/history.db")));
    QVERIFY(db.saveWatchHistory(QStringLiteral("youtube"), QStringLiteral("video-1"), QStringLiteral("Example Video"), 42));

    const QVariantList history = db.watchHistory();
    QCOMPARE(history.size(), 1);
    QCOMPARE(history.first().toMap().value(QStringLiteral("positionSeconds")).toInt(), 42);
}

void DatabaseManagerTest::appPlaybackAndDownloadIntegration()
{
    FooPipeApplication app;
    const QUrl fixture = QUrl::fromLocalFile(QStringLiteral(FooPipe_SOURCE_DIR) + QStringLiteral("/tests/fixtures/soundcloud_track_fixture.json"));
    QVERIFY(app.playMedia(QStringLiteral("soundcloud"), QStringLiteral("1234"), fixture));
    QCOMPARE(app.playbackSource(), QStringLiteral("https://api.soundcloud.com/tracks/1234/stream?client_id=demo"));
    QCOMPARE(app.playbackState(), static_cast<int>(PlaybackState::Playing));

    QVERIFY(app.downloadMedia(QStringLiteral("soundcloud"), QStringLiteral("1234"), QStringLiteral("example-track.mp3"), fixture));
    QCOMPARE(app.pendingDownloadCount(), 1);
}

QTEST_MAIN(DatabaseManagerTest)
#include "test_database.moc"
