#pragma once

#include "UnitTest.h"

class VideoManager;
class VideoReceiver;

class VideoManagerExternalSourcesTest : public UnitTest
{
    Q_OBJECT

private slots:
    void _sourceChangesAreIndependent();
    void _unavailableSources_data();
    void _unavailableSources();
    void _legacyUpdatesCannotReplaceExternalSources();
    void _receiverStatesAndStopAreIndependent();
    void _configurationBeforeInitialization();
    void _lateStartForUnavailableStreamIsStopped();

private:
    static void _addReceivers(VideoManager& manager, VideoReceiver& primary, VideoReceiver& thermal);
};
