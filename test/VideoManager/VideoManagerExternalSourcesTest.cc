#include "VideoManagerExternalSourcesTest.h"

#include "QGCVideoStreamInfo.h"
#include "SettingsManager.h"
#include "VideoManager.h"
#include "VideoReceiver.h"
#include "VideoSettings.h"

namespace {

const QString EO_URI = QStringLiteral("rtsp://127.0.0.1:8554/eo-test");
const QString IR_URI = QStringLiteral("rtsp://127.0.0.1:8555/ir-test");

class VideoSettingsFixture
{
public:
    VideoSettingsFixture()
        : settings(SettingsManager::instance()->videoSettings()),
          enabled(settings->streamEnabled()->rawValue()),
          source(settings->videoSource()->rawValue()),
          uri(settings->rtspUrl()->rawValue())
    {
        settings->streamEnabled()->setRawValue(true);
        settings->videoSource()->setRawValue(VideoSettings::videoSourceRTSP);
        settings->rtspUrl()->setRawValue(QStringLiteral("rtsp://localhost/legacy"));
    }

    ~VideoSettingsFixture()
    {
        settings->streamEnabled()->setRawValue(enabled);
        settings->videoSource()->setRawValue(source);
        settings->rtspUrl()->setRawValue(uri);
    }

    VideoSettings* settings;

private:
    QVariant enabled;
    QVariant source;
    QVariant uri;
};

class TestVideoReceiver final : public VideoReceiver
{
public:
    void start(uint32_t) override { ++startRequests; }

    void stop() override { ++stopRequests; }

    void startDecoding(VideoSinkHandle) override {}

    void stopDecoding() override {}

    void startRecording(const QString&, FILE_FORMAT) override {}

    void stopRecording() override {}

    void takeScreenshot(const QString&) override {}

    int startRequests = 0;
    int stopRequests = 0;
};

}  // namespace

void VideoManagerExternalSourcesTest::_addReceivers(VideoManager& manager, VideoReceiver& primary,
                                                    VideoReceiver& thermal)
{
    primary.setName(QStringLiteral("videoContent"));
    thermal.setName(QStringLiteral("thermalVideo"));
    manager._videoReceivers = {&primary, &thermal};
    manager._connectReceiverSignals(&primary);
    manager._connectReceiverSignals(&thermal);
}

void VideoManagerExternalSourcesTest::_sourceChangesAreIndependent()
{
    VideoSettingsFixture settings;
    VideoManager manager;
    TestVideoReceiver primary;
    TestVideoReceiver thermal;
    _addReceivers(manager, primary, thermal);
    QVERIFY(!manager.property("hasExternalVideoSources").toBool());
    manager.setExternalVideoSources(EO_URI, IR_URI);
    QVERIFY(manager.property("hasExternalVideoSources").toBool());
    QCOMPARE(manager.property("externalPrimaryVideoUri").toString(), EO_URI);
    QCOMPARE(manager.property("externalThermalVideoUri").toString(), IR_URI);
    QCOMPARE(primary.uri(), EO_URI);
    QCOMPARE(thermal.uri(), IR_URI);
    QCOMPARE(primary.startRequests, 0);
    QCOMPARE(thermal.startRequests, 0);

    manager._initialized = true;
    manager.startVideo();
    QCOMPARE(primary.startRequests, 1);
    QCOMPARE(thermal.startRequests, 1);
    emit primary.onStartComplete(VideoReceiver::STATUS_OK);
    emit thermal.onStartComplete(VideoReceiver::STATUS_OK);

    const auto updatedEo = EO_URI + QStringLiteral("-new");
    manager.setExternalVideoSources(updatedEo, IR_URI);
    QCOMPARE(primary.uri(), updatedEo);
    QCOMPARE(thermal.uri(), IR_URI);
    QCOMPARE(primary.stopRequests, 1);
    QCOMPARE(thermal.stopRequests, 0);

    const auto updatedIr = IR_URI + QStringLiteral("-new");
    manager.setExternalVideoSources(updatedEo, updatedIr);
    QCOMPARE(primary.stopRequests, 1);
    QCOMPARE(thermal.stopRequests, 1);
    QCOMPARE(primary.uri(), updatedEo);
    QCOMPARE(thermal.uri(), updatedIr);
    manager.setExternalVideoSources(updatedEo, updatedIr);
    QCOMPARE(primary.stopRequests, 1);
    QCOMPARE(thermal.stopRequests, 1);
    QCOMPARE(settings.settings->rtspUrl()->rawValue().toString(), QStringLiteral("rtsp://localhost/legacy"));
}

void VideoManagerExternalSourcesTest::_unavailableSources_data()
{
    QTest::addColumn<bool>("eoAvailable");
    QTest::addColumn<bool>("irAvailable");
    QTest::newRow("both") << true << true;
    QTest::newRow("eo-only") << true << false;
    QTest::newRow("ir-only") << false << true;
    QTest::newRow("neither") << false << false;
}

void VideoManagerExternalSourcesTest::_unavailableSources()
{
    QFETCH(bool, eoAvailable);
    QFETCH(bool, irAvailable);
    VideoSettingsFixture settings;
    VideoManager manager;
    TestVideoReceiver primary;
    TestVideoReceiver thermal;
    _addReceivers(manager, primary, thermal);
    manager.setExternalVideoSources(eoAvailable ? EO_URI : QString(), irAvailable ? IR_URI : QString());
    manager._initialized = true;
    manager.startVideo();
    QCOMPARE(primary.startRequests, eoAvailable ? 1 : 0);
    QCOMPARE(thermal.startRequests, irAvailable ? 1 : 0);
    QCOMPARE(manager.hasVideo(), eoAvailable || irAvailable);
    QCOMPARE(manager.hasThermal(), irAvailable);
    QVERIFY(manager.hasExternalVideoSources());
    QVERIFY(!manager.decoding());
    QVERIFY(!manager.thermalDecoding());
}

void VideoManagerExternalSourcesTest::_legacyUpdatesCannotReplaceExternalSources()
{
    VideoSettingsFixture settings;
    VideoManager manager;
    TestVideoReceiver primary;
    TestVideoReceiver thermal;
    _addReceivers(manager, primary, thermal);
    manager.setExternalVideoSources(EO_URI, IR_URI);
    manager._initialized = true;
    primary.setStarted(true);
    thermal.setStarted(true);

    mavlink_video_stream_information_t message{};
    message.type = VIDEO_STREAM_TYPE_RTSP;
    qstrncpy(message.uri, "rtsp://localhost/camera-manager", sizeof(message.uri));
    QGCVideoStreamInfo cameraInfo(message);
    primary.setVideoStreamInfo(&cameraInfo);
    thermal.setVideoStreamInfo(&cameraInfo);
    QVERIFY(!manager._updateAutoStream(&primary));
    QVERIFY(!manager._updateAutoStream(&thermal));
    settings.settings->rtspUrl()->setRawValue(QStringLiteral("rtsp://localhost/settings-update"));
    manager._videoSourceChanged();
    manager._setActiveVehicle(nullptr);

    QCOMPARE(primary.uri(), EO_URI);
    QCOMPARE(thermal.uri(), IR_URI);
    QCOMPARE(primary.videoStreamInfo(), nullptr);
    QCOMPARE(thermal.videoStreamInfo(), nullptr);
    QCOMPARE(primary.stopRequests, 0);
    QCOMPARE(thermal.stopRequests, 0);
    QCOMPARE(settings.settings->rtspUrl()->rawValue().toString(), QStringLiteral("rtsp://localhost/settings-update"));
}

void VideoManagerExternalSourcesTest::_receiverStatesAndStopAreIndependent()
{
    VideoSettingsFixture settings;
    VideoManager manager;
    TestVideoReceiver primary;
    TestVideoReceiver thermal;
    _addReceivers(manager, primary, thermal);
    manager.setExternalVideoSources(EO_URI, IR_URI);
    emit thermal.streamingChanged(true);
    emit thermal.decodingChanged(true);
    QVERIFY(manager.thermalStreaming());
    QVERIFY(manager.thermalDecoding());
    QVERIFY(!manager.streaming());
    QVERIFY(!manager.decoding());
    emit primary.streamingChanged(true);
    emit primary.decodingChanged(true);
    emit thermal.streamingChanged(false);
    emit thermal.decodingChanged(false);
    QVERIFY(manager.streaming());
    QVERIFY(manager.decoding());
    QVERIFY(!manager.thermalStreaming());
    QVERIFY(!manager.thermalDecoding());

    primary.setStarted(true);
    thermal.setStarted(true);
    manager.stopVideo();
    emit primary.onStopComplete(VideoReceiver::STATUS_OK);
    emit thermal.onStopComplete(VideoReceiver::STATUS_OK);
    manager._startReceiver(&primary);
    manager._startReceiver(&thermal);
    QCOMPARE(primary.startRequests, 0);
    QCOMPARE(thermal.startRequests, 0);
    QCOMPARE(primary.stopRequests, 1);
    QCOMPARE(thermal.stopRequests, 1);
}

void VideoManagerExternalSourcesTest::_configurationBeforeInitialization()
{
    VideoSettingsFixture settings;
    VideoManager manager;
    manager.setExternalVideoSources(EO_URI, IR_URI);
    TestVideoReceiver primary;
    TestVideoReceiver thermal;
    _addReceivers(manager, primary, thermal);
    manager._updateSettings(&primary);
    manager._updateSettings(&thermal);
    QCOMPARE(primary.uri(), EO_URI);
    QCOMPARE(thermal.uri(), IR_URI);
    QCOMPARE(primary.startRequests, 0);
    QCOMPARE(thermal.startRequests, 0);

    manager._initialized = true;
    settings.settings->streamEnabled()->setRawValue(false);
    manager._videoSourceChanged();
    manager.startVideo();
    QVERIFY(!manager.hasVideo());
    QCOMPARE(primary.startRequests, 0);
    QCOMPARE(thermal.startRequests, 0);
}

void VideoManagerExternalSourcesTest::_lateStartForUnavailableStreamIsStopped()
{
    VideoSettingsFixture settings;
    VideoManager manager;
    TestVideoReceiver primary;
    TestVideoReceiver thermal;
    _addReceivers(manager, primary, thermal);
    manager.setExternalVideoSources(EO_URI, IR_URI);
    manager._initialized = true;
    manager.startVideo();
    manager.setExternalVideoSources(EO_URI, {});
    emit thermal.onStartComplete(VideoReceiver::STATUS_OK);
    QCOMPARE(thermal.stopRequests, 1);
    QCOMPARE(primary.stopRequests, 0);
    QVERIFY(!manager.hasThermal());
    QVERIFY(!manager.thermalDecoding());
}

UT_REGISTER_TEST(VideoManagerExternalSourcesTest, TestLabel::Unit)
