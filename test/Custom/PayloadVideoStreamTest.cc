#include "PayloadVideoStreamTest.h"

#include <QtCore/QList>

#include "GremsySdkSession.h"

namespace {

PayloadVideoStream makeStream(PayloadVideoStream::Sensor sensor, const QString& id, const QString& uri)
{
    return {
        .sensor = sensor,
        .transport = PayloadVideoStream::Transport::Rtsp,
        .source = PayloadVideoStream::Source::Test,
        .streamId = id,
        .uri = QUrl(uri, QUrl::StrictMode),
        .advertisedResolution = QSize(640, 480),
        .advertisedCodec = QStringLiteral("H264"),
        .available = true,
    };
}

class OfflineSdkSession final : public GremsySdkSession
{
public:
    bool isSimulation() const override { return true; }

    void start() override { emit stateChanged(State::Connected); }

    void stop() override { emit stateChanged(State::Disconnected); }

    void requestStreams() override
    {
        for (const auto& stream : streams) {
            emit streamUpdated(stream);
        }
    }

    QList<PayloadVideoStream> streams;
};

}  // namespace

void PayloadVideoStreamTest::_usableEndpoint_data()
{
    QTest::addColumn<PayloadVideoStream>("stream");
    QTest::addColumn<bool>("expected");

    const auto eo = makeStream(PayloadVideoStream::Sensor::EO, QStringLiteral("eo"),
                               QStringLiteral("rtsp://127.0.0.1:8554/eo-test"));
    QTest::newRow("default-unavailable") << PayloadVideoStream{} << false;
    QTest::newRow("eo-rtsp") << eo << true;
    QTest::newRow("ir-rtsp") << makeStream(PayloadVideoStream::Sensor::IR, QStringLiteral("ir"),
                                           QStringLiteral("rtsp://127.0.0.1:8555/ir-test"))
                             << true;

    auto stream = eo;
    stream.available = false;
    QTest::newRow("unavailable") << stream << false;
    stream = eo;
    stream.sensor = PayloadVideoStream::Sensor::Unknown;
    QTest::newRow("unidentified-sensor") << stream << false;
    stream = eo;
    stream.transport = PayloadVideoStream::Transport::Unknown;
    QTest::newRow("unknown-transport") << stream << false;

    const struct
    {
        const char* name;
        const char* uri;
        bool expected;
    } endpoints[] = {
        {"secure-rtsp", "rtsps://localhost/eo-test", true},
        {"default-port", "rtsp://localhost/eo-test", true},
        {"empty-uri", "", false},
        {"relative-uri", "/eo-test", false},
        {"wrong-scheme", "http://localhost/eo-test", false},
        {"missing-host", "rtsp:///eo-test", false},
        {"invalid-port", "rtsp://localhost:invalid/eo-test", false},
        {"zero-port", "rtsp://localhost:0/eo-test", false},
    };

    for (const auto& endpoint : endpoints) {
        stream = eo;
        stream.uri = QUrl(QString::fromLatin1(endpoint.uri), QUrl::StrictMode);
        QTest::newRow(endpoint.name) << stream << endpoint.expected;
    }
}

void PayloadVideoStreamTest::_usableEndpoint()
{
    QFETCH(PayloadVideoStream, stream);
    QFETCH(bool, expected);

    QCOMPARE(stream.isUsable(), expected);
}

void PayloadVideoStreamTest::_queuedSessionUpdatesOwnMetadata()
{
    const QList<PayloadVideoStream> expected = {
        makeStream(PayloadVideoStream::Sensor::EO, QStringLiteral("eo"),
                   QStringLiteral("rtsp://127.0.0.1:8554/eo-test")),
        makeStream(PayloadVideoStream::Sensor::IR, QStringLiteral("ir"),
                   QStringLiteral("rtsp://127.0.0.1:8555/ir-test")),
    };

    QObject receiver;
    QList<PayloadVideoStream> received;
    {
        OfflineSdkSession session;
        session.streams = expected;
        GremsySdkSession* boundary = &session;
        connect(
            boundary, &GremsySdkSession::streamUpdated, &receiver,
            [&received](PayloadVideoStream stream) { received.append(stream); }, Qt::QueuedConnection);
        boundary->requestStreams();
        session.streams[0].uri = QUrl(QStringLiteral("rtsp://localhost/replaced"));
        session.streams.clear();
    }

    QTRY_COMPARE_WITH_TIMEOUT(received.size(), expected.size(), TestTimeout::shortMs());
    QVERIFY(received == expected);
}

UT_REGISTER_TEST(PayloadVideoStreamTest, TestLabel::Unit)
