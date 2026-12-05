#pragma once

#include "UnitTest.h"

class GremsyPayloadAdapterTest : public UnitTest
{
    Q_OBJECT

private slots:
    void _offlineConnectionDiscoversStreams();
    void _streamUpdatesAreIndependent();
    void _discoveryUsesLatestMetadata();
    void _invalidMetadata_data();
    void _invalidMetadata();
    void _startupFailureCanRetry();
    void _sessionLossClearsStreams_data();
    void _sessionLossClearsStreams();
    void _stopCancelsPendingWork();
    void _stopFromConnectingObserver();
    void _workerUpdatesAreQueued();
    void _unsupportedOperationsDoNotReportSuccess();
    void _destructionCancelsPendingDiscovery();
    void _missingSessionReportsError();
};
