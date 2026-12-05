#include "GremsyPayloadAdapter.h"

#include <algorithm>
#include <utility>

GremsyPayloadAdapter::GremsyPayloadAdapter(std::unique_ptr<GremsySdkSession> session, QObject* parent)
    : CompanyPayloadInterface(parent), _session(std::move(session))
{
    if (!_session) {
        return;
    }

    connect(_session.get(), &GremsySdkSession::stateChanged, this, &GremsyPayloadAdapter::_onStateChanged,
            Qt::QueuedConnection);
    connect(_session.get(), &GremsySdkSession::streamUpdated, this, &GremsyPayloadAdapter::_onStreamUpdated,
            Qt::QueuedConnection);
    connect(_session.get(), &GremsySdkSession::errorOccurred, this, &GremsyPayloadAdapter::_fail, Qt::QueuedConnection);
}

GremsyPayloadAdapter::~GremsyPayloadAdapter()
{
    if (_session) {
        disconnect(_session.get(), nullptr, this, nullptr);
        _session->stop();
    }
}

void GremsyPayloadAdapter::start()
{
    if (_sessionActive || _startRequested || _stopRequested) {
        return;
    }
    if (!_session) {
        _setLastError(tr("SDK session is not configured."));
        _setState(GremsySdkSession::State::Error);
        emit errorOccurred(_lastError);
        return;
    }

    _startRequested = true;
    _stopRequested = false;
    _setLastError({});
    _clearStreams();
    if (!_startRequested) {
        return;
    }
    _setState(GremsySdkSession::State::Connecting);
    if (!_startRequested) {
        return;
    }
    _sessionActive = true;
    _session->start();
}

void GremsyPayloadAdapter::stop()
{
    if (_stopRequested) {
        return;
    }
    _stopRequested = true;
    _startRequested = false;
    _clearStreams();
    if (!_sessionActive) {
        _stopRequested = false;
        _setState(_lastError.isEmpty() ? GremsySdkSession::State::Disconnected : GremsySdkSession::State::Error);
        return;
    }
    _setState(GremsySdkSession::State::Stopping);
    _session->stop();
}

bool GremsyPayloadAdapter::eoAvailable() const
{
    return std::ranges::any_of(_streams,
                               [](const auto& stream) { return stream.sensor == PayloadVideoStream::Sensor::EO; });
}

bool GremsyPayloadAdapter::thermalAvailable() const
{
    return std::ranges::any_of(_streams,
                               [](const auto& stream) { return stream.sensor == PayloadVideoStream::Sensor::IR; });
}

QString GremsyPayloadAdapter::payloadModel() const
{
    return isSimulation() ? tr("Gremsy SDK (OFFLINE TEST)") : tr("Gremsy SDK (model unverified)");
}

void GremsyPayloadAdapter::_onStateChanged(GremsySdkSession::State state)
{
    if (!_sessionActive) {
        return;
    }

    using State = GremsySdkSession::State;
    if (state == State::Disconnected) {
        _startRequested = false;
        _clearStreams();
        _sessionActive = false;
        _stopRequested = false;
        _setState(_lastError.isEmpty() ? State::Disconnected : State::Error);
        return;
    }
    if (_stopRequested) {
        return;
    }
    if (state == State::Error) {
        _fail(tr("The SDK session reported an error."));
    } else if (state == State::Stopping) {
        _startRequested = false;
        _stopRequested = true;
        _clearStreams();
        _setState(State::Stopping);
    } else if ((state == State::Connected) && _startRequested && (_state == State::Connecting)) {
        _setState(State::Connected);
        if (connected() && _startRequested) {
            _session->requestStreams();
        }
    }
}

void GremsyPayloadAdapter::_onStreamUpdated(PayloadVideoStream stream)
{
    if (!connected() || !_startRequested) {
        return;
    }
    if (stream.streamId.isEmpty()) {
        emit errorOccurred(tr("Stream metadata has no identifier."));
        return;
    }

    const bool hadEo = eoAvailable();
    const bool hadIr = thermalAvailable();
    if (!stream.available || !stream.isUsable()) {
        if (_streams.remove(stream.streamId)) {
            _notifyStreamsChanged(hadEo, hadIr);
        }
        if (stream.available) {
            emit errorOccurred(tr("Stream metadata has an unidentified sensor or an invalid endpoint."));
        }
        return;
    }

    const auto existing = _streams.constFind(stream.streamId);
    if ((existing != _streams.cend()) && (existing.value() == stream)) {
        return;
    }
    _streams.insert(stream.streamId, stream);
    _notifyStreamsChanged(hadEo, hadIr);
}

void GremsyPayloadAdapter::_fail(const QString& message)
{
    if (!_sessionActive || (_stopRequested && _lastError.isEmpty())) {
        return;
    }

    _setLastError(message.isEmpty() ? tr("The SDK session reported an error.") : message);
    emit errorOccurred(_lastError);
    stop();
}

void GremsyPayloadAdapter::_setState(GremsySdkSession::State state)
{
    if (_state != state) {
        _state = state;
        emit connectionStateChanged();
    }
}

void GremsyPayloadAdapter::_setLastError(const QString& message)
{
    if (_lastError != message) {
        _lastError = message;
        emit lastErrorChanged();
    }
}

void GremsyPayloadAdapter::_clearStreams()
{
    if (_streams.isEmpty()) {
        return;
    }
    const bool hadEo = eoAvailable();
    const bool hadIr = thermalAvailable();
    _streams.clear();
    _notifyStreamsChanged(hadEo, hadIr);
}

void GremsyPayloadAdapter::_notifyStreamsChanged(bool hadEo, bool hadIr)
{
    if (hadEo != eoAvailable()) {
        emit streamStatusChanged();
    }
    if (hadIr != thermalAvailable()) {
        emit thermalStatusChanged();
    }
    emit streamsChanged();
}

void GremsyPayloadAdapter::_rejectUnsupported(const QString& operation)
{
    emit operationRejected(operation, tr("This operation is not implemented by the video-discovery adapter."));
}
