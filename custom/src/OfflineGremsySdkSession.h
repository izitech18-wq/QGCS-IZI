#pragma once

#include <QtCore/QList>

#include "GremsySdkSession.h"

/// Scriptable session that publishes test metadata without opening a device or video connection.
class OfflineGremsySdkSession final : public GremsySdkSession
{
    Q_OBJECT

public:
    explicit OfflineGremsySdkSession(QList<PayloadVideoStream> streams = {}, QObject* parent = nullptr);

    bool isSimulation() const override { return true; }

    void start() override;
    void stop() override;
    void requestStreams() override;

    void setStartupError(const QString& message);
    void updateStream(PayloadVideoStream stream);
    void simulateDisconnect();
    void simulateError(const QString& message);

private:
    void _setState(State state);

    QList<PayloadVideoStream> _streams;
    QString _startupError;
    State _state = State::Disconnected;
    quint64 _generation = 0;
};
