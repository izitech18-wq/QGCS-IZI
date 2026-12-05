#include "CustomPluginTest.h"

#include <QtCore/QPointer>
#include <QtGui/QImage>
#include <QtGui/QPainter>

#include "CompanyPayloadInterface.h"
#include "CustomPlugin.h"
#include "Fixtures/RAIIFixtures.h"
#include "GremsyPayloadAdapter.h"
#include "OfflineGremsySdkSession.h"
#include "SimulatedPayloadAdapter.h"
#include "VideoManager.h"

namespace {

class PayloadInstanceFixture
{
public:
    PayloadInstanceFixture() : _previous(CompanyPayloadInterface::instance()) {}

    ~PayloadInstanceFixture() { CompanyPayloadInterface::setInstance(_previous.data()); }

private:
    QPointer<CompanyPayloadInterface> _previous;
};

QList<PayloadVideoStream> makeStreams()
{
    return {
        {.sensor = PayloadVideoStream::Sensor::EO,
         .transport = PayloadVideoStream::Transport::Rtsp,
         .source = PayloadVideoStream::Source::Test,
         .streamId = QStringLiteral("eo"),
         .uri = QUrl(QStringLiteral("rtsp://127.0.0.1:8554/eo-test")),
         .available = true},
        {.sensor = PayloadVideoStream::Sensor::IR,
         .transport = PayloadVideoStream::Transport::Rtsp,
         .source = PayloadVideoStream::Source::Test,
         .streamId = QStringLiteral("ir"),
         .uri = QUrl(QStringLiteral("rtsp://127.0.0.1:8555/ir-test")),
         .available = true},
    };
}

}  // namespace

void CustomPluginTest::_startupSelection_data()
{
    QTest::addColumn<QByteArray>("mode");
    QTest::addColumn<bool>("gremsy");
    QTest::newRow("default") << QByteArray() << false;
    QTest::newRow("simulation") << QByteArray("simulation") << false;
    QTest::newRow("unknown-defaults-to-simulation") << QByteArray("unknown") << false;
    QTest::newRow("gremsy-offline") << QByteArray("gremsy-offline") << true;
    QTest::newRow("normalized-gremsy-offline") << QByteArray(" GREMSY-OFFLINE ") << true;
}

void CustomPluginTest::_startupSelection()
{
    QFETCH(QByteArray, mode);
    QFETCH(bool, gremsy);
    PayloadInstanceFixture instance;
    TestFixtures::EnvVarFixture modeEnv("IZI_PAYLOAD_MODE");
    TestFixtures::EnvVarFixture eoEnv("IZI_OFFLINE_EO_URL");
    TestFixtures::EnvVarFixture irEnv("IZI_OFFLINE_IR_URL");
    if (mode.isEmpty()) {
        qunsetenv("IZI_PAYLOAD_MODE");
    } else {
        qputenv("IZI_PAYLOAD_MODE", mode);
    }
    qunsetenv("IZI_OFFLINE_EO_URL");
    qunsetenv("IZI_OFFLINE_IR_URL");

    VideoManager manager;
    CustomPlugin plugin;
    QCOMPARE(plugin.payloadMode() == CustomPlugin::PayloadMode::GremsyOffline, gremsy);
    QCOMPARE(qobject_cast<GremsyPayloadAdapter*>(plugin.payloadAdapter()) != nullptr, gremsy);
    QCOMPARE(qobject_cast<SimulatedPayloadAdapter*>(plugin.payloadAdapter()) != nullptr, !gremsy);
    QCOMPARE(CompanyPayloadInterface::instance(), plugin.payloadAdapter());
    QCOMPARE(plugin.payloadAdapter()->parent(), &plugin);
    plugin._initializePayloadVideo(&manager);
    QCOMPARE(manager.hasExternalVideoSources(), gremsy);
    if (gremsy) {
        auto* adapter = qobject_cast<GremsyPayloadAdapter*>(plugin.payloadAdapter());
        QTRY_VERIFY_WITH_TIMEOUT(adapter->connected(), TestTimeout::shortMs());
        QVERIFY(adapter->streams().isEmpty());
        QVERIFY(!manager.hasVideo());
    }
}

void CustomPluginTest::_offlineStartupRendersStatusGlyph()
{
#if defined(Q_OS_MACOS)
    PayloadInstanceFixture instance;
    VideoManager manager;
    CustomPlugin plugin(CustomPlugin::PayloadMode::GremsyOffline, {});
    plugin._initializePayloadVideo(&manager);
    auto* adapter = qobject_cast<GremsyPayloadAdapter*>(plugin.payloadAdapter());
    QVERIFY(adapter);
    QTRY_VERIFY_WITH_TIMEOUT(adapter->connected(), TestTimeout::shortMs());
    QVERIFY(adapter->streams().isEmpty());
    QVERIFY(!manager.hasVideo());

    // The top bar's moon glyph exercises CoreText -> ImageIO PNG decoding even with no video sources.
    QImage image(64, 64, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    const QImage blank = image;
    QPainter painter(&image);
    QFont font(QStringLiteral("Apple Color Emoji"));
    font.setPixelSize(24);
    painter.setFont(font);
    painter.drawText(image.rect(), Qt::AlignCenter, QString::fromUcs4(U"\U0001f319"));
    painter.end();
    QVERIFY(image != blank);
#else
    QSKIP("Regression for macOS CoreText/ImageIO library resolution.");
#endif
}

void CustomPluginTest::_offlineUrlsAreExplicit()
{
    PayloadInstanceFixture instance;
    TestFixtures::EnvVarFixture modeEnv("IZI_PAYLOAD_MODE");
    TestFixtures::EnvVarFixture eoEnv("IZI_OFFLINE_EO_URL");
    TestFixtures::EnvVarFixture irEnv("IZI_OFFLINE_IR_URL");
    qputenv("IZI_PAYLOAD_MODE", "gremsy-offline");
    qputenv("IZI_OFFLINE_EO_URL", "rtsp://127.0.0.1:8554/eo-test");
    qputenv("IZI_OFFLINE_IR_URL", "http://localhost/not-a-video-source");

    VideoManager manager;
    CustomPlugin plugin;
    plugin._initializePayloadVideo(&manager);
    QTRY_COMPARE_WITH_TIMEOUT(manager.externalPrimaryVideoUri(), makeStreams()[0].uri.toString(),
                              TestTimeout::shortMs());
    QVERIFY(manager.externalThermalVideoUri().isEmpty());
    plugin._initializePayloadVideo(&manager);
    QCOMPARE(manager.externalPrimaryVideoUri(), makeStreams()[0].uri.toString());
}

void CustomPluginTest::_routesUpdatesAndUnavailableStreams()
{
    PayloadInstanceFixture instance;
    VideoManager manager;
    {
        CustomPlugin plugin(CustomPlugin::PayloadMode::GremsyOffline, makeStreams());
        auto* adapter = qobject_cast<GremsyPayloadAdapter*>(plugin.payloadAdapter());
        auto* offline = qobject_cast<OfflineGremsySdkSession*>(adapter->_session.get());
        QVERIFY(offline);
        plugin._initializePayloadVideo(&manager);
        QTRY_COMPARE_WITH_TIMEOUT(adapter->streams().size(), 2, TestTimeout::shortMs());
        QCOMPARE(manager.externalPrimaryVideoUri(), makeStreams()[0].uri.toString());
        QCOMPARE(manager.externalThermalVideoUri(), makeStreams()[1].uri.toString());

        auto changed = makeStreams()[0];
        changed.uri = QUrl(QStringLiteral("rtsp://127.0.0.1:8554/eo-new"));
        offline->updateStream(changed);
        QTRY_COMPARE_WITH_TIMEOUT(manager.externalPrimaryVideoUri(), changed.uri.toString(), TestTimeout::shortMs());
        QCOMPARE(manager.externalThermalVideoUri(), makeStreams()[1].uri.toString());

        PayloadVideoStream unavailable{.streamId = QStringLiteral("ir"), .available = false};
        offline->updateStream(unavailable);
        QTRY_VERIFY_WITH_TIMEOUT(manager.externalThermalVideoUri().isEmpty(), TestTimeout::shortMs());
        QCOMPARE(manager.externalPrimaryVideoUri(), changed.uri.toString());
        adapter->stop();
        QVERIFY(manager.externalPrimaryVideoUri().isEmpty());
        QVERIFY(manager.externalThermalVideoUri().isEmpty());
    }
    QVERIFY(manager.hasExternalVideoSources());
    QVERIFY(manager.externalPrimaryVideoUri().isEmpty());
}

void CustomPluginTest::_ambiguousSensorDoesNotSelectArbitrarily()
{
    PayloadInstanceFixture instance;
    auto streams = makeStreams();
    auto otherEo = streams[0];
    otherEo.streamId = QStringLiteral("eo-profile-2");
    otherEo.uri = QUrl(QStringLiteral("rtsp://127.0.0.1:8554/eo-profile-2"));
    streams.append(otherEo);
    VideoManager manager;
    CustomPlugin plugin(CustomPlugin::PayloadMode::GremsyOffline, streams);
    plugin._initializePayloadVideo(&manager);
    auto* adapter = qobject_cast<GremsyPayloadAdapter*>(plugin.payloadAdapter());
    QTRY_COMPARE_WITH_TIMEOUT(adapter->streams().size(), 3, TestTimeout::shortMs());
    QVERIFY(manager.externalPrimaryVideoUri().isEmpty());
    QCOMPARE(manager.externalThermalVideoUri(), streams[1].uri.toString());
}

UT_REGISTER_TEST(CustomPluginTest, TestLabel::Unit)
