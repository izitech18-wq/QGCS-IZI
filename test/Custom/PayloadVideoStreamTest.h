#pragma once

#include "UnitTest.h"

class PayloadVideoStreamTest : public UnitTest
{
    Q_OBJECT

private slots:
    void _usableEndpoint_data();
    void _usableEndpoint();
    void _queuedSessionUpdatesOwnMetadata();
};
