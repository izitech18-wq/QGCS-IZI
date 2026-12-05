#pragma once

#include <QtCore/QObject>

#include "PayloadVideoStream.h"

/// SDK boundary for the adapter. Configure connection details in the concrete session.
/// Requests must return without waiting for I/O. Emit Disconnected after stop only once
/// all workers and callbacks have stopped; callbacks must not outlive the session.
class GremsySdkSession : public QObject
{
    Q_OBJECT

public:
    enum class State
    {
        Disconnected,
        Connecting,
        Connected,
        Stopping,
        Error
    };
    Q_ENUM(State)

    explicit GremsySdkSession(QObject* parent = nullptr) : QObject(parent)
    {
        qRegisterMetaType<PayloadVideoStream>();
        qRegisterMetaType<State>();
    }

    ~GremsySdkSession() override = default;

    virtual bool isSimulation() const = 0;
    virtual void start() = 0;
    /// Must also be safe before start, after failure, and when called repeatedly.
    virtual void stop() = 0;
    virtual void requestStreams() = 0;

signals:
    void stateChanged(GremsySdkSession::State state);
    void errorOccurred(const QString& message);
    /// IDs are unique within a session. An unavailable update retires the same stream's metadata.
    void streamUpdated(PayloadVideoStream stream);
};
