#include <QTest>
#include <QVariantMap>

#include "core/playback/StreamSelection.h"

using foopipe::streams::chooseAudioUrl;
using foopipe::streams::choosePlaybackUrl;

namespace
{
QVariantMap video(const QString& url, int height, bool hasAudio = true)
{
    return {{QStringLiteral("url"), url}, {QStringLiteral("height"), height}, {QStringLiteral("hasAudio"), hasAudio}};
}

QVariantMap audio(const QString& url)
{
    return {{QStringLiteral("url"), url}};
}
}

class StreamSelectionTest : public QObject
{
    Q_OBJECT

private slots:
    void picksByQuality_data();
    void picksByQuality();
    void tiesKeepServiceOrder();
    void ignoresVideoWithoutSound();
    void fallsBackToAudioThenFirstVideo();
    void audioPrefersPlainAacOverPlaylistAndOpus();
    void audioEmptyWithoutStreams();
};

void StreamSelectionTest::picksByQuality_data()
{
    QTest::addColumn<QString>("quality");
    QTest::addColumn<QString>("expected");
    QTest::newRow("best") << QStringLiteral("best") << QStringLiteral("1080");
    QTest::newRow("up to 1080p") << QStringLiteral("1080") << QStringLiteral("1080");
    QTest::newRow("up to 720p") << QStringLiteral("720") << QStringLiteral("720");
    QTest::newRow("up to 480p") << QStringLiteral("480") << QStringLiteral("360");
    QTest::newRow("lowest") << QStringLiteral("low") << QStringLiteral("360");
    QTest::newRow("unknown means best") << QStringLiteral("") << QStringLiteral("1080");
}

void StreamSelectionTest::picksByQuality()
{
    QFETCH(QString, quality);
    QFETCH(QString, expected);
    const QVariantList streams {video(QStringLiteral("720"), 720), video(QStringLiteral("360"), 360), video(QStringLiteral("1080"), 1080)};
    QCOMPARE(choosePlaybackUrl(streams, {}, quality), expected);
}

void StreamSelectionTest::tiesKeepServiceOrder()
{
    const QVariantList streams {video(QStringLiteral("hd.mp4"), 1080), video(QStringLiteral("hd.webm"), 1080)};
    QCOMPARE(choosePlaybackUrl(streams, {}, QStringLiteral("best")), QStringLiteral("hd.mp4"));
}

void StreamSelectionTest::ignoresVideoWithoutSound()
{
    const QVariantList streams {video(QStringLiteral("silent-1080"), 1080, false), video(QStringLiteral("360"), 360)};
    QCOMPARE(choosePlaybackUrl(streams, {}, QStringLiteral("best")), QStringLiteral("360"));
}

void StreamSelectionTest::fallsBackToAudioThenFirstVideo()
{
    const QVariantList silent {video(QStringLiteral("silent"), 720, false)};
    QCOMPARE(choosePlaybackUrl(silent, {audio(QStringLiteral("talk.mp3"))}, QStringLiteral("720")), QStringLiteral("talk.mp3"));
    QCOMPARE(choosePlaybackUrl(silent, {}, QStringLiteral("720")), QStringLiteral("silent"));
    QCOMPARE(choosePlaybackUrl({}, {}, QStringLiteral("720")), QString());
}

namespace
{
QVariantMap audioStream(const QString& url, const QString& mime, const QString& protocol, int bitrate)
{
    return {{QStringLiteral("url"), url}, {QStringLiteral("mimeType"), mime},
            {QStringLiteral("protocol"), protocol}, {QStringLiteral("bitrate"), bitrate}};
}
}

void StreamSelectionTest::audioPrefersPlainAacOverPlaylistAndOpus()
{
    const QVariantList streams {
        audioStream(QStringLiteral("hls.m3u8"), QStringLiteral("audio/mp4"), QStringLiteral("m3u8_native"), 256),
        audioStream(QStringLiteral("opus.webm"), QStringLiteral("audio/webm"), QStringLiteral("https"), 160),
        audioStream(QStringLiteral("aac-48.m4a"), QStringLiteral("audio/mp4"), QStringLiteral("https"), 48),
        audioStream(QStringLiteral("aac-128.m4a"), QStringLiteral("audio/mp4"), QStringLiteral("https"), 128),
    };
    QCOMPARE(chooseAudioUrl(streams), QStringLiteral("aac-128.m4a"));
}

void StreamSelectionTest::audioEmptyWithoutStreams()
{
    QCOMPARE(chooseAudioUrl({}), QString());
    // A playlist is still better than nothing.
    const QVariantList onlyHls {audioStream(QStringLiteral("hls.m3u8"), QStringLiteral("audio/mp4"), QStringLiteral("m3u8_native"), 96)};
    QCOMPARE(chooseAudioUrl(onlyHls), QStringLiteral("hls.m3u8"));
}

QTEST_MAIN(StreamSelectionTest)
#include "test_stream_selection.moc"
