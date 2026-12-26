#include <QTest>

#include "core/networking/NetworkErrors.h"

class NetworkErrorsTest : public QObject
{
    Q_OBJECT

private slots:
    void connectionErrorsBecomeAHint();
    void otherErrorsAreShortened();
};

void NetworkErrorsTest::connectionErrorsBecomeAHint()
{
    using foopipe::net::friendlyError;
    const QString ytDlp = QStringLiteral(
        "ERROR: popular: Unable to download API page: HTTPSConnection(host='api-v2.soundcloud.com', port=443): "
        "Failed to resolve 'api-v2.soundcloud.com' ([Errno -3] Temporary failure in name resolution)");
    QVERIFY(friendlyError(ytDlp).startsWith(QStringLiteral("No internet connection")));
    QVERIFY(friendlyError(QStringLiteral("media.ccc.de feed failed: Host api.media.ccc.de not found"))
                .startsWith(QStringLiteral("No internet connection")));
    QVERIFY(friendlyError(QStringLiteral("Network is unreachable")).startsWith(QStringLiteral("No internet")));
    QVERIFY(foopipe::net::isConnectionError(QStringLiteral("Connection timed out")));
}

void NetworkErrorsTest::otherErrorsAreShortened()
{
    using foopipe::net::friendlyError;
    QCOMPARE(friendlyError(QStringLiteral("ERROR: Video unavailable\nmore details")), QStringLiteral("Video unavailable"));
    QCOMPARE(friendlyError(QString()), QString());
    const QString longText(300, QLatin1Char('x'));
    QCOMPARE(friendlyError(longText).size(), 158);
    QVERIFY(!foopipe::net::isConnectionError(QStringLiteral("HTTP Error 403: Forbidden")));
}

QTEST_MAIN(NetworkErrorsTest)
#include "test_network_errors.moc"
