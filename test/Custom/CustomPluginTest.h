#pragma once

#include "UnitTest.h"

class CustomPluginTest : public UnitTest
{
    Q_OBJECT

private slots:
    void _startupSelection_data();
    void _startupSelection();
    void _offlineStartupRendersStatusGlyph();
    void _offlineUrlsAreExplicit();
    void _routesUpdatesAndUnavailableStreams();
    void _ambiguousSensorDoesNotSelectArbitrarily();
};
