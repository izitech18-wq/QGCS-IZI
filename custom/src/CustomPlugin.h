#pragma once

#include <QtCore/QList>
#include <QtCore/QLoggingCategory>
#include <QtCore/QPointer>

#include "PayloadVideoStream.h"
#include "QGCCorePlugin.h"

class CustomOptions;
class QQmlApplicationEngine;
class CompanyPayloadInterface;
class VideoManager;

Q_DECLARE_LOGGING_CATEGORY(CustomPluginLog)

class CustomPlugin : public QGCCorePlugin
{
    Q_OBJECT

    friend class CustomPluginTest;

public:
    enum class PayloadMode
    {
        Simulation,
        GremsyOffline
    };
    Q_ENUM(PayloadMode)

    explicit CustomPlugin(QObject *parent = nullptr);
    CustomPlugin(PayloadMode mode, const QList<PayloadVideoStream>& offlineStreams, QObject* parent = nullptr);
    ~CustomPlugin() override;

    static QGCCorePlugin *instance();
    static PayloadMode payloadModeFromString(const QString& mode);

    CompanyPayloadInterface* payloadAdapter() const { return _payloadAdapter; }

    PayloadMode payloadMode() const { return _payloadMode; }

    // Overrides from QGCCorePlugin
    QGCOptions *options() override;
    void paletteOverride(const QString &colorName, QGCPalette::PaletteColorInfo_t &colorInfo) override;
    void createRootWindow(QQmlApplicationEngine *qmlEngine) override;

private:
    static QList<PayloadVideoStream> _offlineStreamsFromEnvironment();
    void _initializePayloadVideo(VideoManager* videoManager);
    void _routePayloadStreams();

    CustomOptions *_options = nullptr;
    CompanyPayloadInterface* _payloadAdapter = nullptr;
    PayloadMode _payloadMode = PayloadMode::Simulation;
    QPointer<VideoManager> _payloadVideoManager;
};
