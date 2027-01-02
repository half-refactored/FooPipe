#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

#include "core/extraction/YtDlpRunner.h"
#include "services/youtube/YouTubeService.h"

class YouTubeServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void parsesFixtureSearch();
    void rejectsEmptyPlaylistWrapper();
    void parsesFixtureVideo();
    void parsesMuxedFormatMetadata();
    void unknownAudioCodecCountsAsSound();
    void decimalBitratesAreKept();
    void extractsArbitraryMediaUrl();
    void prunesOldCachedPlayers();
};

void YouTubeServiceTest::parsesFixtureSearch()
{
    QFile fixture(QStringLiteral(FooPipe_SOURCE_DIR) + QStringLiteral("/tests/fixtures/youtube_search_fixture.json"));
    QVERIFY(fixture.open(QIODevice::ReadOnly));

    YouTubeService service;
    QList<SearchResult> results;
    QVERIFY(service.parseSearch(fixture.readAll(), results));
    QCOMPARE(results.size(), 1);
    QCOMPARE(results.first().id, QStringLiteral("dQw4w9WgXcQ"));
    QCOMPARE(results.first().title, QStringLiteral("Example Video"));
    QCOMPARE(results.first().author, QStringLiteral("Example Artist"));
}

void YouTubeServiceTest::rejectsEmptyPlaylistWrapper()
{
    YouTubeService service;
    QList<SearchResult> results;
    const QByteArray payload = R"({"id":"test","title":"test","_type":"playlist","entries":[]})";
    QVERIFY(!service.parseSearch(payload, results));
    QVERIFY(results.isEmpty());
}

void YouTubeServiceTest::parsesFixtureVideo()
{
    QFile fixture(QStringLiteral(FooPipe_SOURCE_DIR) + QStringLiteral("/tests/fixtures/youtube_video_fixture.json"));
    QVERIFY(fixture.open(QIODevice::ReadOnly));

    YouTubeService service;
    Video video;
    QVERIFY(service.parseVideo(fixture.readAll(), video));
    QCOMPARE(video.id, QStringLiteral("dQw4w9WgXcQ"));
    QCOMPARE(video.title, QStringLiteral("Example Video"));
    QCOMPARE(video.durationSeconds, 213);
    QCOMPARE(video.audioStreams.size(), 1);
    QCOMPARE(video.audioStreams.first().codec, QStringLiteral("opus"));
    QCOMPARE(video.audioStreams.first().extension, QStringLiteral("webm"));
    QCOMPARE(video.audioStreams.first().sizeBytes, qint64(1234567));
    QVERIFY(video.audioStreams.first().sizeIsApproximate);
    QCOMPARE(video.videoStreams.size(), 1);
    QCOMPARE(video.videoStreams.first().videoCodec, QStringLiteral("avc1"));
    QCOMPARE(video.videoStreams.first().extension, QStringLiteral("mp4"));
    QCOMPARE(video.videoStreams.first().sizeBytes, qint64(45678901));
    QVERIFY(!video.videoStreams.first().sizeIsApproximate);
    QVERIFY(!video.videoStreams.first().hasAudio);
}

void YouTubeServiceTest::parsesMuxedFormatMetadata()
{
    YouTubeService service;
    Video video;
    const QByteArray payload = R"({"id":"muxed","title":"Muxed example","formats":[{"format_id":"18","ext":"mp4","url":"https://example.com/muxed.mp4","acodec":"mp4a.40.2","vcodec":"avc1.42001E","width":640,"height":360,"tbr":500,"filesize":123456}]})";

    QVERIFY(service.parseVideo(payload, video));
    QCOMPARE(video.videoStreams.size(), 1);
    QVERIFY(video.videoStreams.first().hasAudio);
    QCOMPARE(video.videoStreams.first().audioCodec, QStringLiteral("mp4a.40.2"));
    QCOMPARE(video.videoStreams.first().videoCodec, QStringLiteral("avc1.42001E"));
    QCOMPARE(video.videoStreams.first().sizeBytes, qint64(123456));
}

void YouTubeServiceTest::unknownAudioCodecCountsAsSound()
{
    // Shape of yt-dlp's output for a media.ccc talk: the video files have
    // "acodec": null although they contain the talk's sound.
    YouTubeService service;
    Video video;
    const QByteArray payload = R"({"id":"talk","title":"Talk","formats":[
        {"format_id":"eng-mp3","ext":"mp3","url":"https://cdn.example/talk.mp3","vcodec":"none","acodec":"mp3"},
        {"format_id":"eng-h264-sd","ext":"mp4","url":"https://cdn.example/talk_sd.mp4","vcodec":"h264","acodec":null,"height":576},
        {"format_id":"eng-h264-hd","ext":"mp4","url":"https://cdn.example/talk_hd.mp4","vcodec":"h264","height":1080}]})";

    QVERIFY(service.parseVideo(payload, video));
    QCOMPARE(video.audioStreams.size(), 1);
    QCOMPARE(video.videoStreams.size(), 2);
    for (const VideoStream& stream : video.videoStreams) {
        QVERIFY(stream.hasAudio);
    }
}

void YouTubeServiceTest::decimalBitratesAreKept()
{
    // yt-dlp reports abr/tbr with decimals; toInt() on such a JSON double
    // returned 0, so every stream looked equally good.
    YouTubeService service;
    Video video;
    const QByteArray payload = R"({"id":"v","title":"V","formats":[
        {"format_id":"139","ext":"m4a","url":"https://x/139","vcodec":"none","acodec":"mp4a.40.5","abr":48.776},
        {"format_id":"140","ext":"m4a","url":"https://x/140","vcodec":"none","acodec":"mp4a.40.2","abr":129.477},
        {"format_id":"18","ext":"mp4","url":"https://x/18","vcodec":"avc1","acodec":"mp4a.40.2","height":360,"tbr":512.9}]})";

    QVERIFY(service.parseVideo(payload, video));
    QCOMPARE(video.audioStreams.size(), 2);
    QCOMPARE(video.audioStreams.at(0).bitrate, 49);
    QCOMPARE(video.audioStreams.at(1).bitrate, 129);
    QCOMPARE(video.videoStreams.first().bitrate, 513);
}

void YouTubeServiceTest::extractsArbitraryMediaUrl()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    const QString extractorPath = tempDir.filePath(QStringLiteral("yt-dlp"));
    QFile extractor(extractorPath);
    QVERIFY(extractor.open(QIODevice::WriteOnly | QIODevice::Text));
    extractor.write("#!/bin/sh\nprintf '%s\\n' \"$@\" > \"$FOOPIPE_TEST_URL_CAPTURE\"\nprintf '%s\\n' '{\"id\":\"provider-video\",\"title\":\"Provider video\",\"formats\":[{\"format_id\":\"audio\",\"ext\":\"m4a\",\"url\":\"https://media.example/audio.m4a\",\"acodec\":\"aac\",\"vcodec\":\"none\"}]}'\n");
    extractor.close();
    QVERIFY(extractor.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner
        | QFileDevice::ReadGroup | QFileDevice::ExeGroup | QFileDevice::ReadOther | QFileDevice::ExeOther));

    const QByteArray originalPath = qgetenv("PATH");
    const QByteArray originalCapture = qgetenv("FOOPIPE_TEST_URL_CAPTURE");
    const QString capturePath = tempDir.filePath(QStringLiteral("arguments.txt"));
    qputenv("PATH", tempDir.path().toLocal8Bit() + ":" + originalPath);
    qputenv("FOOPIPE_TEST_URL_CAPTURE", capturePath.toLocal8Bit());

    const QString mediaUrl = QStringLiteral("https://peertube.example/videos/watch/provider-video");
    YouTubeService service;
    Video video;
    QString errorMessage;
    const bool extracted = service.extractMediaUrl(mediaUrl, video, &errorMessage);

    qputenv("PATH", originalPath);
    if (originalCapture.isNull()) {
        qunsetenv("FOOPIPE_TEST_URL_CAPTURE");
    } else {
        qputenv("FOOPIPE_TEST_URL_CAPTURE", originalCapture);
    }

    QVERIFY2(extracted, qPrintable(errorMessage));
    QCOMPARE(video.id, QStringLiteral("provider-video"));
    QFile capturedArguments(capturePath);
    QVERIFY(capturedArguments.open(QIODevice::ReadOnly | QIODevice::Text));
    const QStringList arguments = QString::fromUtf8(capturedArguments.readAll()).trimmed().split(QLatin1Char('\n'));
    QVERIFY(!arguments.isEmpty());
    QCOMPARE(arguments.last(), mediaUrl);
}

void YouTubeServiceTest::prunesOldCachedPlayers()
{
    QTemporaryDir cache;
    QVERIFY(cache.isValid());
    QDir dir(cache.path());
    QVERIFY(dir.mkpath(QStringLiteral("challenge-solver")));
    const QString solver = cache.path() + QStringLiteral("/challenge-solver/");
    const QStringList names {
        QStringLiteral("player,old.json"), QStringLiteral("player,middle.json"),
        QStringLiteral("player,new.json"), QStringLiteral("lib.json"),
    };
    QDateTime time = QDateTime::currentDateTime().addDays(-3);
    for (const QString& name : names) {
        QFile file(solver + name);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{}");
        file.setFileTime(time, QFileDevice::FileModificationTime);
        file.close();
        time = time.addDays(1);
    }

    YtDlpRunner::pruneChallengeCache(cache.path(), 2);

    QVERIFY(!QFileInfo::exists(solver + QStringLiteral("player,old.json")));
    QVERIFY(QFileInfo::exists(solver + QStringLiteral("player,middle.json")));
    QVERIFY(QFileInfo::exists(solver + QStringLiteral("player,new.json")));
    QVERIFY(QFileInfo::exists(solver + QStringLiteral("lib.json")));
}

QTEST_APPLESS_MAIN(YouTubeServiceTest)
#include "test_youtube_service.moc"
