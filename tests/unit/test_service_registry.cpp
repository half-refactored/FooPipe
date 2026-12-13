#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <QTest>

#include "core/extraction/ServiceRegistry.h"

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

class ServiceRegistryTest : public QObject
{
    Q_OBJECT

private slots:
    void registerAndLookup();
    void fixtureJsonLoads();
};

void ServiceRegistryTest::registerAndLookup()
{
    ServiceRegistry registry;
    StubService service;

    registry.registerService(&service);
    QVERIFY(registry.contains("stub"));
    QVERIFY(registry.service("stub") != nullptr);
    QCOMPARE(registry.serviceIds().size(), 1);
}

void ServiceRegistryTest::fixtureJsonLoads()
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

QTEST_MAIN(ServiceRegistryTest)
#include "test_service_registry.moc"
