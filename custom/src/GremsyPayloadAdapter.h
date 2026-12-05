#pragma once

#include <QtCore/QList>
#include <QtCore/QMap>

#include <limits>
#include <memory>

#include "CompanyPayloadInterface.h"
#include "GremsySdkSession.h"

/// Video-discovery adapter. Stream availability describes metadata, not decoded frames.
class GremsyPayloadAdapter final : public CompanyPayloadInterface
{
    Q_OBJECT
    friend class CustomPluginTest;
    Q_PROPERTY(bool connected READ connected NOTIFY connectionStateChanged)
    Q_PROPERTY(GremsySdkSession::State connectionState READ connectionState NOTIFY connectionStateChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    /// Takes ownership of an unparented session living on this object's thread.
    explicit GremsyPayloadAdapter(std::unique_ptr<GremsySdkSession> session, QObject* parent = nullptr);
    ~GremsyPayloadAdapter() override;

    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();

    bool connected() const { return _state == GremsySdkSession::State::Connected; }

    GremsySdkSession::State connectionState() const { return _state; }

    QString lastError() const { return _lastError; }

    QList<PayloadVideoStream> streams() const { return _streams.values(); }

    float pitch() const override { return UNKNOWN_VALUE; }

    float yaw() const override { return UNKNOWN_VALUE; }

    float roll() const override { return UNKNOWN_VALUE; }

    QString pitchStr() const override { return tr("N/A"); }

    QString yawStr() const override { return tr("N/A"); }

    QString rollStr() const override { return tr("N/A"); }

    bool isStabilized() const override { return false; }

    QString gimbalStatus() const override { return tr("Unavailable"); }

    float zoom() const override { return UNKNOWN_VALUE; }

    QString zoomStr() const override { return tr("N/A"); }

    float focus() const override { return UNKNOWN_VALUE; }

    bool capturesPhotos() const override { return false; }

    bool capturesVideo() const override { return false; }

    bool isRecording() const override { return false; }

    bool isCapturingPhoto() const override { return false; }

    QString activeSensor() const override { return {}; }

    bool thermalAvailable() const override;

    QString thermalPalette() const override { return {}; }

    bool thermalStreamAvailable() const override { return thermalAvailable(); }

    float lrfDistance() const override { return UNKNOWN_VALUE; }

    bool lrfValid() const override { return false; }

    bool eoAvailable() const override;

    float fov() const override { return UNKNOWN_VALUE; }

    QString fovStr() const override { return tr("N/A"); }

    float focalLength() const override { return UNKNOWN_VALUE; }

    bool isSimulation() const override { return _session && _session->isSimulation(); }

    QString payloadModel() const override;

    void setPitch(float) override { _rejectUnsupported(tr("Set pitch")); }

    void setYaw(float) override { _rejectUnsupported(tr("Set yaw")); }

    void setRoll(float) override { _rejectUnsupported(tr("Set roll")); }

    void setPitchYaw(float, float) override { _rejectUnsupported(tr("Set attitude")); }

    void center() override { _rejectUnsupported(tr("Center")); }

    void setZoom(float) override { _rejectUnsupported(tr("Set zoom")); }

    void setFocus(float) override { _rejectUnsupported(tr("Set focus")); }

    void triggerSnapshot() override { _rejectUnsupported(tr("Capture photo")); }

    void startRecording() override { _rejectUnsupported(tr("Start recording")); }

    void stopRecording() override { _rejectUnsupported(tr("Stop recording")); }

    void setThermalPalette(const QString&) override { _rejectUnsupported(tr("Set thermal palette")); }

signals:
    void connectionStateChanged();
    void lastErrorChanged();
    void streamsChanged();
    void errorOccurred(const QString& message);
    void operationRejected(const QString& operation, const QString& reason);

private:
    void _onStateChanged(GremsySdkSession::State state);
    void _onStreamUpdated(PayloadVideoStream stream);
    void _fail(const QString& message);
    void _setState(GremsySdkSession::State state);
    void _setLastError(const QString& message);
    void _clearStreams();
    void _notifyStreamsChanged(bool hadEo, bool hadIr);
    void _rejectUnsupported(const QString& operation);

    static constexpr float UNKNOWN_VALUE = std::numeric_limits<float>::quiet_NaN();
    std::unique_ptr<GremsySdkSession> _session;
    QMap<QString, PayloadVideoStream> _streams;
    QString _lastError;
    GremsySdkSession::State _state = GremsySdkSession::State::Disconnected;
    bool _sessionActive = false;
    bool _startRequested = false;
    bool _stopRequested = false;
};
