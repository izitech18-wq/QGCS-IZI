#pragma once

#include <QtCore/QMetaType>
#include <QtCore/QSize>
#include <QtCore/QString>
#include <QtCore/QUrl>

/// Owned stream metadata, independent of SDK buffers and decoded video state.
struct PayloadVideoStream
{
    enum class Sensor
    {
        Unknown,
        EO,
        IR
    };
    enum class Transport
    {
        Unknown,
        Rtsp
    };
    enum class Source
    {
        Unknown,
        Sdk,
        Manual,
        Test
    };

    Sensor sensor = Sensor::Unknown;
    Transport transport = Transport::Unknown;
    Source source = Source::Unknown;
    QString streamId;
    QUrl uri;
    QSize advertisedResolution;
    QString advertisedCodec;
    bool available = false;

    /// Metadata is sufficient to configure a receiver; this does not establish connectivity or decoding.
    [[nodiscard]] bool isUsable() const;
    bool operator==(const PayloadVideoStream&) const = default;
};

Q_DECLARE_METATYPE(PayloadVideoStream)
