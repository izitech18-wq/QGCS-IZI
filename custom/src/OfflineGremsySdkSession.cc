#include "OfflineGremsySdkSession.h"

#include <QtCore/QTimer>

#include <utility>

OfflineGremsySdkSession::OfflineGremsySdkSession(QList<PayloadVideoStream> streams, QObject* parent)
    : GremsySdkSession(parent), _streams(std::move(streams))
{
    for (auto& stream : _streams) {
        stream.source = PayloadVideoStream::Source::Test;
    }
}

void OfflineGremsySdkSession::start()
{
    if ((_state != State::Disconnected) && (_state != State::Error)) {
        return;
    }

    const auto generation = ++_generation;
    _setState(State::Connecting);
    QTimer::singleShot(0, this, [this, generation]() {
        if ((generation != _generation) || (_state != State::Connecting)) {
            return;
        }
        if (!_startupError.isEmpty()) {
            simulateError(_startupError);
            return;
        }
        _setState(State::Connected);
    });
}

void OfflineGremsySdkSession::stop()
{
    if ((_state == State::Disconnected) || (_state == State::Stopping)) {
        return;
    }

    const auto generation = ++_generation;
    _setState(State::Stopping);
    QTimer::singleShot(0, this, [this, generation]() {
        if ((generation == _generation) && (_state == State::Stopping)) {
            _setState(State::Disconnected);
        }
    });
}

void OfflineGremsySdkSession::requestStreams()
{
    if (_state != State::Connected) {
        return;
    }

    const auto generation = _generation;
    QTimer::singleShot(0, this, [this, generation]() {
        if ((generation != _generation) || (_state != State::Connected)) {
            return;
        }
        // Read at dispatch so pending discovery cannot overwrite a newer metadata update.
        const auto streams = _streams;
        for (const auto& stream : streams) {
            emit streamUpdated(stream);
        }
    });
}

void OfflineGremsySdkSession::setStartupError(const QString& message)
{
    _startupError = message;
}

void OfflineGremsySdkSession::updateStream(PayloadVideoStream stream)
{
    stream.source = PayloadVideoStream::Source::Test;
    _streams.removeIf([&stream](const PayloadVideoStream& old) { return old.streamId == stream.streamId; });
    if (stream.available) {
        _streams.append(stream);
    }
    if (_state == State::Connected) {
        emit streamUpdated(stream);
    }
}

void OfflineGremsySdkSession::simulateDisconnect()
{
    ++_generation;
    _setState(State::Disconnected);
}

void OfflineGremsySdkSession::simulateError(const QString& message)
{
    if ((_state == State::Disconnected) || (_state == State::Stopping)) {
        return;
    }

    ++_generation;
    emit errorOccurred(message);
    _setState(State::Error);
}

void OfflineGremsySdkSession::_setState(State state)
{
    if (_state != state) {
        _state = state;
        emit stateChanged(state);
    }
}
