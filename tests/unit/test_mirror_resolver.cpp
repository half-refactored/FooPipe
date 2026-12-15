#include <QCoreApplication>
#include <QElapsedTimer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

#include <atomic>
#include <thread>

#include "core/networking/MirrorResolver.h"

using foopipe::net::needsMirrorCheck;
using foopipe::net::resolveWorkingMirror;

namespace
{
// A tiny stand-in for cdn.media.ccc.de and its mirrors:
//   /cdn  -> 302 to the dead mirror the first `deadAnswers` times, then to /ok
//   /ok   -> 206 Partial Content (a working mirror)
//   /file -> 200 (served directly, no redirect)
// The dead mirror is a local port nobody listens on.
class FakeCdn : public QObject
{
public:
    explicit FakeCdn(int deadAnswers)
        : m_deadAnswers(deadAnswers)
    {
        QVERIFY(m_server.listen(QHostAddress::LocalHost));
        QVERIFY(m_dead.listen(QHostAddress::LocalHost));
        m_deadUrl = QStringLiteral("http://127.0.0.1:%1/dead").arg(m_dead.serverPort());
        m_dead.close(); // connections to this port are now refused
        connect(&m_server, &QTcpServer::newConnection, this, [this]() {
            while (QTcpSocket* socket = m_server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, socket, [this, socket]() {
                    const QByteArray request = socket->readAll();
                    const QByteArray path = request.split(' ').value(1);
                    QByteArray response;
                    if (path == "/cdn") {
                        const QByteArray target = m_cdnCalls++ < m_deadAnswers
                            ? m_deadUrl.toUtf8()
                            : base().toUtf8() + "/ok";
                        response = "HTTP/1.1 302 Found\r\nLocation: " + target + "\r\nContent-Length: 0\r\n\r\n";
                    } else if (path == "/ok") {
                        response = "HTTP/1.1 206 Partial Content\r\nContent-Range: bytes 0-0/100\r\nContent-Length: 1\r\n\r\nx";
                    } else if (path == "/file") {
                        response = "HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n";
                    } else {
                        response = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n";
                    }
                    socket->write(response);
                    socket->disconnectFromHost();
                });
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
    }

    QString base() const { return QStringLiteral("http://127.0.0.1:%1").arg(m_server.serverPort()); }
    int cdnCalls() const { return m_cdnCalls; }

private:
    QTcpServer m_server;
    QTcpServer m_dead;
    QString m_deadUrl;
    int m_deadAnswers = 0;
    int m_cdnCalls = 0;
};

// Runs the blocking resolver in a worker thread while the test thread keeps
// serving the fake CDN.
QString resolveInBackground(const QString& url, int attempts)
{
    std::atomic<bool> done {false};
    QString result;
    std::thread worker([&]() {
        result = resolveWorkingMirror(url, attempts, 3000);
        done = true;
    });
    QElapsedTimer waited;
    waited.start();
    while (!done.load() && waited.elapsed() < 20000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    }
    worker.join();
    return result;
}
}

class MirrorResolverTest : public QObject
{
    Q_OBJECT

private slots:
    void onlyMediaCccCdnIsChecked();
    void skipsDeadMirrorAndAsksAgain();
    void keepsOriginalUrlWhenNothingWorks();
    void keepsUrlThatIsServedDirectly();
};

void MirrorResolverTest::onlyMediaCccCdnIsChecked()
{
    QVERIFY(needsMirrorCheck(QStringLiteral("https://cdn.media.ccc.de/events/x/talk_hd.mp4")));
    QVERIFY(!needsMirrorCheck(QStringLiteral("https://rr1---sn-x.googlevideo.com/videoplayback?id=1")));
    QVERIFY(!needsMirrorCheck(QStringLiteral("https://ftp.fau.de/cdn.media.ccc.de/events/x/talk_hd.mp4")));
}

void MirrorResolverTest::skipsDeadMirrorAndAsksAgain()
{
    FakeCdn cdn(1); // first answer: dead mirror, second: working mirror
    const QString resolved = resolveInBackground(cdn.base() + QStringLiteral("/cdn"), 4);
    QCOMPARE(resolved, cdn.base() + QStringLiteral("/ok"));
    QCOMPARE(cdn.cdnCalls(), 2);
}

void MirrorResolverTest::keepsOriginalUrlWhenNothingWorks()
{
    FakeCdn cdn(100); // always the dead mirror
    const QString original = cdn.base() + QStringLiteral("/cdn");
    QCOMPARE(resolveInBackground(original, 3), original);
    QCOMPARE(cdn.cdnCalls(), 3);
}

void MirrorResolverTest::keepsUrlThatIsServedDirectly()
{
    FakeCdn cdn(0);
    const QString direct = cdn.base() + QStringLiteral("/file");
    QCOMPARE(resolveInBackground(direct, 4), direct);
}

QTEST_MAIN(MirrorResolverTest)
#include "test_mirror_resolver.moc"
