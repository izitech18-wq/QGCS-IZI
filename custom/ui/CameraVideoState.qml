import QtQuick

QtObject {
    id: root

    readonly property bool allDisplayedActive: (!showEo || eoActive) && (!showIr || irActive)
    readonly property bool dual: mode === "SIDE_BY_SIDE" || mode === "PIP"
    readonly property bool eoActive: eoConfigured && eoStreaming && videoManager.decoding
    readonly property bool eoConfigured: externalSources
        ? videoManager.externalPrimaryVideoUri !== "" : videoManager.hasVideo
    property size eoFrameSize: Qt.size(0, 0)
    readonly property bool eoInset: externalSources && mode === "PIP" && irIsPipPrimary
    readonly property bool eoStreaming: videoManager.streaming
    readonly property bool externalSources: videoManager.hasExternalVideoSources
    // Neither receiver currently exposes a measured frame rate.
    readonly property string fpsText: qsTr("-- FPS")
    readonly property bool irActive: irConfigured && irStreaming && videoManager.thermalDecoding
    readonly property bool irConfigured: videoManager.hasThermal
    property size irFrameSize: Qt.size(0, 0)
    readonly property bool irInset: mode === "PIP" && !eoInset
    property bool irIsPipPrimary: false
    readonly property bool irOnly: mode === "THERMAL_ONLY" || mode === "THERMAL_CAMERA"
                                   || (externalSources && mode === "IR_CAMERA")
    readonly property bool irStreaming: videoManager.thermalStreaming
    property string mode: "RGB_ONLY"
    property var networkSettings: null
    readonly property string resolutionText: {
        if (dual) return "EO " + resolution(eoFrameSize, eoActive) + " / IR " + resolution(irFrameSize, irActive)
        return irOnly ? resolution(irFrameSize, irActive) : resolution(eoFrameSize, eoActive)
    }
    readonly property bool selectedActive: irOnly ? irActive : (dual ? eoActive || irActive : eoActive)
    readonly property bool selectedConfigured: irOnly ? irConfigured : (dual ? eoConfigured || irConfigured : eoConfigured)
    readonly property bool selectedStreaming: irOnly ? irStreaming : (dual ? eoStreaming || irStreaming : eoStreaming)
    readonly property bool showEo: !irOnly
    readonly property bool showIr: irOnly || dual
    readonly property string statusText: {
        if (allDisplayedActive) return qsTr("DECODING")
        if (selectedActive) return qsTr("PARTIAL")
        return selectedStreaming ? qsTr("WAITING FOR VIDEO") : qsTr("STANDBY")
    }
    required property var videoManager
    property var videoSettings: null

    function resolution(size, active) {
        return active && size.width > 0 && size.height > 0 ? size.width + "x" + size.height : "--";
    }

    function selectMode(nextMode) {
        mode = nextMode;
        if (externalSources)
            return;
        var feed = "";
        var url = "";
        if (nextMode === "EO_CAMERA" || nextMode === "RGB_ONLY") {
            feed = "EO";
            url = networkSettings ? networkSettings.eoVideoUrl : "rtsp://192.168.168.119:554/live/ch0";
        } else if (nextMode === "IR_CAMERA") {
            feed = "IR";
            url = networkSettings ? networkSettings.irVideoUrl : "rtsp://192.168.168.119:554/live/ch1";
        } else if (nextMode === "THERMAL_CAMERA" || nextMode === "THERMAL_ONLY") {
            feed = "THERMAL";
            url = networkSettings ? networkSettings.thermalVideoUrl : "rtsp://192.168.168.119:8554/thermal";
        }
        if (feed !== "") {
            if (networkSettings)
                networkSettings.selectedCameraFeed = feed;
            if (videoSettings)
                videoSettings.rtspUrl.rawValue = url;
        }
        if (videoSettings && videoSettings.streamEnabled.rawValue) {
            videoManager.stopVideo();
            videoManager.startVideo();
        }
    }

    function selectSensor(ir) {
        if (externalSources && mode === "PIP") {
            irIsPipPrimary = ir;
        } else {
            selectMode(ir ? "IR_CAMERA" : "EO_CAMERA");
        }
    }
}
