#include "GremsyPayloadAdapterTest.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QEvent>
#include <QtCore/QPointer>
#include <QtCore/QThread>
#include <QtTest/QSignalSpy>

#include <cmath>
#include <memory>
#include <thread>

#include "GremsyPayloadAdapter.h"
#include "OfflineGremsySdkSession.h"

namespace {

using State = GremsySdkSession::State;

QList<PayloadVideoStream> makeStreams()
{
    return {
        {
            .sensor = PayloadVideoStream::Sensor::EO,
            .transport = PayloadVideoStream::Transport::Rtsp,
            .source = PayloadVideoStream::Source::Sdk,
            .streamId = QStringLiteral("eo"),
            .uri = QUrl(QStringLiteral("rtsp://127.0.0.1:8554/eo-test")),
            .available = true,
        },
        {
            .sensor = PayloadVideoStream::Sensor::IR,
            .transport = PayloadVideoStream::Transport::Rtsp,
            .source = PayloadVideoStream::Source::Sdk,
            .streamId = QStringLiteral("ir"),
            .uri = QUrl(QStringLiteral("rtsp://127.0.0.1:8555/ir-test")),
            .available = true,
        },
    };
}

QUrl streamUri(const GremsyPayloadAdapter& adapter, const QString& id)
{
    for (const auto& stream : adapter.streams()) {
        if (stream.streamId == id) {
            return stream.uri;
        }
    }
    return {};
}

}  // namespace

void GremsyPayloadAdapterTest::_offlineConnectionDiscoversStreams()
{
    auto session = std::make_unique<OfflineGremsySdkSession>(makeStreams());
    GremsyPayloadAdapter adapter(std::move(session));
    QCOMPARE(adapter.connectionState(), State::Disconnected);
    QVERIFY(adapter.streams().isEmpty());
    QVERIFY(!adapter.eoAvailable());
    QVERIFY(!adapter.thermalAvailable());

    QSignalSpy eoChanged(&adapter, &CompanyPayloadInterface::streamStatusChanged);
    QSignalSpy irChanged(&adapter, &CompanyPayloadInterface::thermalStatusChanged);
    adapter.start();
    QCOMPARE(adapter.connectionState(), State::Connecting);
    QVERIFY(!adapter.connected());

    QTRY_COMPARE_WITH_TIMEOUT(adapter.streams().size(), 2, TestTimeout::shortMs());
    QVERIFY(adapter.connected());
    QVERIFY(adapter.eoAvailable());
    QVERIFY(adapter.thermalStreamAvailable());
    QVERIFY(adapter.isSimulation());
    QVERIFY(adapter.payloadModel().contains(QStringLiteral("OFFLINE TEST")));
    QCOMPARE(eoChanged.count(), 1);
    QCOMPARE(irChanged.count(), 1);
    QCOMPARE(streamUri(adapter, QStringLiteral("eo")), makeStreams()[0].uri);
    QCOMPARE(streamUri(adapter, QStringLiteral("ir")), makeStreams()[1].uri);
    for (const auto& stream : adapter.streams()) {
        QCOMPARE(stream.source, PayloadVideoStream::Source::Test);
    }
}

void GremsyPayloadAdapterTest::_streamUpdatesAreIndependent()
{
    auto session = std::make_unique<OfflineGremsySdkSession>(makeStreams());
    auto* offline = session.get();
    GremsyPayloadAdapter adapter(std::move(session));
    adapter.start();
    QTRY_COMPARE_WITH_TIMEOUT(adapter.streams().size(), 2, TestTimeout::shortMs());

    QSignalSpy streamsChanged(&adapter, &GremsyPayloadAdapter::streamsChanged);
    auto changed = makeStreams()[0];
    changed.uri = QUrl(QStringLiteral("rtsp://127.0.0.1:8554/eo-updated"));
    offline->updateStream(changed);
    QTRY_COMPARE_WITH_TIMEOUT(streamUri(adapter, QStringLiteral("eo")), changed.uri, TestTimeout::shortMs());
    QCOMPARE(streamUri(adapter, QStringLiteral("ir")), makeStreams()[1].uri);
    QCOMPARE(adapter.streams().size(), 2);
    QCOMPARE(streamsChanged.count(), 1);

    offline->updateStream(changed);
    bool processed = false;
    QMetaObject::invokeMethod(&adapter, [&processed]() { processed = true; }, Qt::QueuedConnection);
    QTRY_VERIFY_WITH_TIMEOUT(processed, TestTimeout::shortMs());
    QCOMPARE(streamsChanged.count(), 1);

    offline->updateStream(PayloadVideoStream{.streamId = QStringLiteral("ir"), .available = false});
    QTRY_COMPARE_WITH_TIMEOUT(adapter.streams().size(), 1, TestTimeout::shortMs());
    QVERIFY(!adapter.thermalAvailable());
    QVERIFY(adapter.eoAvailable());
    QCOMPARE(streamUri(adapter, QStringLiteral("eo")), changed.uri);
}

void GremsyPayloadAdapterTest::_discoveryUsesLatestMetadata()
{
    auto session = std::make_unique<OfflineGremsySdkSession>(makeStreams());
    auto* offline = session.get();
    GremsyPayloadAdapter adapter(std::move(session));
    adapter.start();
    QTRY_COMPARE_WITH_TIMEOUT(adapter.streams().size(), 2, TestTimeout::shortMs());

    QSignalSpy published(offline, &GremsySdkSession::streamUpdated);
    auto changed = makeStreams()[0];
    changed.uri = QUrl(QStringLiteral("rtsp://127.0.0.1:8554/newest"));
    offline->requestStreams();
    offline->updateStream(changed);
    QTRY_COMPARE_WITH_TIMEOUT(published.count(), 3, TestTimeout::shortMs());

    bool processed = false;
    QMetaObject::invokeMethod(&adapter, [&processed]() { processed = true; }, Qt::QueuedConnection);
    QTRY_VERIFY_WITH_TIMEOUT(processed, TestTimeout::shortMs());
    QCOMPARE(streamUri(adapter, QStringLiteral("eo")), changed.uri);
}

void GremsyPayloadAdapterTest::_invalidMetadata_data()
{
    QTest::addColumn<PayloadVideoStream>("update");
    QTest::addColumn<bool>("retiresEo");

    auto update = makeStreams()[0];
    update.uri = QUrl(QStringLiteral("http://localhost/not-video"));
    QTest::newRow("invalid-endpoint-retires-old-stream") << update << true;
    update = makeStreams()[0];
    update.sensor = PayloadVideoStream::Sensor::Unknown;
    QTest::newRow("unknown-sensor-retires-old-stream") << update << true;
    update = makeStreams()[0];
    update.streamId.clear();
    QTest::newRow("missing-identity-cannot-replace-stream") << update << false;
}

void GremsyPayloadAdapterTest::_invalidMetadata()
{
    QFETCH(PayloadVideoStream, update);
    QFETCH(bool, retiresEo);

    auto session = std::make_unique<OfflineGremsySdkSession>(makeStreams());
    auto* offline = session.get();
    GremsyPayloadAdapter adapter(std::move(session));
    adapter.start();
    QTRY_COMPARE_WITH_TIMEOUT(adapter.streams().size(), 2, TestTimeout::shortMs());

    QSignalSpy errors(&adapter, &GremsyPayloadAdapter::errorOccurred);
    offline->updateStream(update);
    QTRY_COMPARE_WITH_TIMEOUT(errors.count(), 1, TestTimeout::shortMs());
    QCOMPARE(adapter.eoAvailable(), !retiresEo);
    QVERIFY(adapter.thermalAvailable());
    QVERIFY(adapter.connected());
}

void GremsyPayloadAdapterTest::_startupFailureCanRetry()
{
    auto session = std::make_unique<OfflineGremsySdkSession>(makeStreams());
    auto* offline = session.get();
    offline->setStartupError(QStringLiteral("Offline initialization failure"));
    GremsyPayloadAdapter adapter(std::move(session));
    adapter.start();
    QTRY_COMPARE_WITH_TIMEOUT(adapter.connectionState(), State::Error, TestTimeout::shortMs());
    QCOMPARE(adapter.lastError(), QStringLiteral("Offline initialization failure"));
    QVERIFY(adapter.streams().isEmpty());

    offline->setStartupError({});
    adapter.start();
    QTRY_COMPARE_WITH_TIMEOUT(adapter.streams().size(), 2, TestTimeout::shortMs());
    QVERIFY(adapter.connected());
    QVERIFY(adapter.lastError().isEmpty());
}

void GremsyPayloadAdapterTest::_sessionLossClearsStreams_data()
{
    QTest::addColumn<bool>("fatalError");
    QTest::newRow("disconnect") << false;
    QTest::newRow("error") << true;
}

void GremsyPayloadAdapterTest::_sessionLossClearsStreams()
{
    QFETCH(bool, fatalError);

    auto session = std::make_unique<OfflineGremsySdkSession>(makeStreams());
    auto* offline = session.get();
    GremsyPayloadAdapter adapter(std::move(session));
    adapter.start();
    QTRY_COMPARE_WITH_TIMEOUT(adapter.streams().size(), 2, TestTimeout::shortMs());
    if (fatalError) {
        offline->simulateError(QStringLiteral("Offline runtime failure"));
    } else {
        offline->simulateDisconnect();
    }

    QTRY_COMPARE_WITH_TIMEOUT(adapter.connectionState(), fatalError ? State::Error : State::Disconnected,
                              TestTimeout::shortMs());
    QVERIFY(adapter.streams().isEmpty());
    QVERIFY(!adapter.eoAvailable());
    QVERIFY(!adapter.thermalAvailable());
    QCOMPARE(adapter.lastError().isEmpty(), !fatalError);

    adapter.start();
    QTRY_COMPARE_WITH_TIMEOUT(adapter.streams().size(), 2, TestTimeout::shortMs());
    QVERIFY(adapter.connected());
    QVERIFY(adapter.lastError().isEmpty());
}

void GremsyPayloadAdapterTest::_stopCancelsPendingWork()
{
    auto session = std::make_unique<OfflineGremsySdkSession>(makeStreams());
    auto* offline = session.get();
    GremsyPayloadAdapter adapter(std::move(session));
    adapter.stop();
    adapter.start();
    adapter.stop();
    adapter.stop();
    QTRY_COMPARE_WITH_TIMEOUT(adapter.connectionState(), State::Disconnected, TestTimeout::shortMs());
    QVERIFY(adapter.streams().isEmpty());

    adapter.start();
    QTRY_COMPARE_WITH_TIMEOUT(adapter.streams().size(), 2, TestTimeout::shortMs());
    auto changed = makeStreams()[0];
    changed.uri = QUrl(QStringLiteral("rtsp://127.0.0.1:8554/eo-updated"));
    offline->updateStream(changed);
    emit offline->errorOccurred(QStringLiteral("Late error during stop"));
    adapter.stop();
    QCOMPARE(adapter.connectionState(), State::Stopping);
    adapter.start();
    QTRY_COMPARE_WITH_TIMEOUT(adapter.connectionState(), State::Disconnected, TestTimeout::shortMs());
    QVERIFY(adapter.streams().isEmpty());

    adapter.start();
    QTRY_COMPARE_WITH_TIMEOUT(adapter.streams().size(), 2, TestTimeout::shortMs());
    QCOMPARE(streamUri(adapter, QStringLiteral("eo")), changed.uri);
}

void GremsyPayloadAdapterTest::_stopFromConnectingObserver()
{
    GremsyPayloadAdapter adapter(std::make_unique<OfflineGremsySdkSession>(makeStreams()));
    const auto connection = connect(&adapter, &GremsyPayloadAdapter::connectionStateChanged, &adapter, [&adapter]() {
        if (adapter.connectionState() == State::Connecting) {
            adapter.stop();
        }
    });
    adapter.start();
    QCOMPARE(adapter.connectionState(), State::Disconnected);
    QVERIFY(adapter.streams().isEmpty());

    disconnect(connection);
    adapter.start();
    QTRY_COMPARE_WITH_TIMEOUT(adapter.streams().size(), 2, TestTimeout::shortMs());
}

void GremsyPayloadAdapterTest::_workerUpdatesAreQueued()
{
    auto session = std::make_unique<OfflineGremsySdkSession>(makeStreams());
    auto* offline = session.get();
    GremsyPayloadAdapter adapter(std::move(session));
    adapter.start();
    QTRY_COMPARE_WITH_TIMEOUT(adapter.streams().size(), 2, TestTimeout::shortMs());

    bool wrongThread = false;
    connect(&adapter, &GremsyPayloadAdapter::streamsChanged, &adapter,
            [&adapter, &wrongThread]() { wrongThread |= QThread::currentThread() != adapter.thread(); });
    auto changed = adapter.streams().first();
    const auto original = changed.uri;
    changed.uri = QUrl(QStringLiteral("rtsp://127.0.0.1:8554/from-worker"));
    std::thread worker([offline, changed]() { emit offline->streamUpdated(changed); });
    worker.join();
    QCOMPARE(streamUri(adapter, changed.streamId), original);
    QTRY_COMPARE_WITH_TIMEOUT(streamUri(adapter, changed.streamId), changed.uri, TestTimeout::shortMs());
    QVERIFY(!wrongThread);
}

void GremsyPayloadAdapterTest::_unsupportedOperationsDoNotReportSuccess()
{
    GremsyPayloadAdapter adapter(std::make_unique<OfflineGremsySdkSession>(makeStreams()));
    adapter.start();
    QTRY_COMPARE_WITH_TIMEOUT(adapter.streams().size(), 2, TestTimeout::shortMs());
    CompanyPayloadInterface* payload = &adapter;
    QSignalSpy rejected(&adapter, &GremsyPayloadAdapter::operationRejected);
    QSignalSpy captured(payload, &CompanyPayloadInterface::snapshotCaptured);
    QSignalSpy recording(payload, &CompanyPayloadInterface::recordingChanged);
    payload->setZoom(2.0f);
    payload->triggerSnapshot();
    payload->startRecording();
    payload->stopRecording();

    QCOMPARE(rejected.count(), 4);
    QCOMPARE(captured.count(), 0);
    QCOMPARE(recording.count(), 0);
    QVERIFY(!payload->capturesPhotos());
    QVERIFY(!payload->capturesVideo());
    QVERIFY(!payload->isRecording());
    QVERIFY(!payload->isCapturingPhoto());
    QVERIFY(!payload->lrfValid());
    QVERIFY(!payload->isStabilized());
    QVERIFY(std::isnan(payload->pitch()));
    QVERIFY(std::isnan(payload->zoom()));
    QCOMPARE(payload->fovStr(), QStringLiteral("N/A"));
    QVERIFY(adapter.connected());
}

void GremsyPayloadAdapterTest::_destructionCancelsPendingDiscovery()
{
    auto* originalInstance = CompanyPayloadInterface::instance();
    QPointer<OfflineGremsySdkSession> session;
    {
        auto ownedSession = std::make_unique<OfflineGremsySdkSession>(makeStreams());
        session = ownedSession.get();
        GremsyPayloadAdapter adapter(std::move(ownedSession));
        adapter.start();
    }
    QVERIFY(session.isNull());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    QCoreApplication::processEvents();
    QCOMPARE(CompanyPayloadInterface::instance(), originalInstance);
}

void GremsyPayloadAdapterTest::_missingSessionReportsError()
{
    GremsyPayloadAdapter adapter(nullptr);
    QSignalSpy errors(&adapter, &GremsyPayloadAdapter::errorOccurred);
    adapter.start();
    QCOMPARE(adapter.connectionState(), State::Error);
    QCOMPARE(errors.count(), 1);
    QVERIFY(!adapter.lastError().isEmpty());
    QVERIFY(!adapter.connected());
    QVERIFY(adapter.streams().isEmpty());
    adapter.stop();
    QCOMPARE(adapter.connectionState(), State::Error);
}

UT_REGISTER_TEST(GremsyPayloadAdapterTest, TestLabel::Unit)
