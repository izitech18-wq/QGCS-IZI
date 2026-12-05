#include "PayloadVideoStream.h"

bool PayloadVideoStream::isUsable() const
{
    return available && (sensor != Sensor::Unknown) && (transport == Transport::Rtsp) && uri.isValid() &&
           !uri.host().isEmpty() && (uri.port() != 0) &&
           ((uri.scheme() == QStringLiteral("rtsp")) || (uri.scheme() == QStringLiteral("rtsps")));
}
