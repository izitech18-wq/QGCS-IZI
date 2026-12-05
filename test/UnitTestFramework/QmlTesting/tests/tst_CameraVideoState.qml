pragma ComponentBehavior: Bound

import QtQuick
import QtTest
import "../../../../custom/ui" as Company

TestCase {
    id: testCase

    property var videoState

    function init() {
        manager.hasExternalVideoSources = true;
        manager.externalPrimaryVideoUri = "rtsp://127.0.0.1:8554/eo";
        manager.externalThermalVideoUri = "rtsp://127.0.0.1:8554/ir";
        manager.hasVideo = true;
        manager.hasThermal = true;
        manager.streaming = false;
        manager.decoding = false;
        manager.thermalStreaming = false;
        manager.thermalDecoding = false;
        manager.starts = 0;
        manager.stops = 0;
        settings.rtspUrl.rawValue = "rtsp://legacy/unchanged";
        network.selectedCameraFeed = "EO";
        videoState = createTemporaryObject(stateComponent, testCase);
        verify(videoState !== null);
    }

    function test_independentStatus(data) {
        manager.streaming = data.eo;
        manager.decoding = data.eo;
        manager.thermalStreaming = data.ir;
        manager.thermalDecoding = data.ir;
        compare(videoState.eoActive, data.eo);
        compare(videoState.irActive, data.ir);
        videoState.selectMode("IR_CAMERA");
        compare(videoState.selectedActive, data.ir);
        videoState.selectMode("EO_CAMERA");
        compare(videoState.selectedActive, data.eo);
        videoState.selectMode("SIDE_BY_SIDE");
        compare(videoState.allDisplayedActive, data.eo && data.ir);
        if (data.eo !== data.ir)
            compare(videoState.statusText, "PARTIAL");
    }

    function test_independentStatus_data() {
        return [
            {
                tag: "neither",
                eo: false,
                ir: false
            },
            {
                tag: "eo-only",
                eo: true,
                ir: false
            },
            {
                tag: "ir-only",
                eo: false,
                ir: true
            },
            {
                tag: "both",
                eo: true,
                ir: true
            }
        ];
    }

    function test_legacySimulationSelectionIsPreserved() {
        manager.hasExternalVideoSources = false;
        videoState.selectMode("IR_CAMERA");
        verify(videoState.showEo);
        verify(!videoState.showIr);
        compare(settings.rtspUrl.rawValue, network.irVideoUrl);
        compare(network.selectedCameraFeed, "IR");
        compare(manager.starts, 1);
        compare(manager.stops, 1);
        videoState.selectMode("EO_CAMERA");
        compare(settings.rtspUrl.rawValue, network.eoVideoUrl);
        videoState.selectMode("THERMAL_CAMERA");
        compare(settings.rtspUrl.rawValue, network.thermalVideoUrl);
        compare(manager.starts, 3);
        compare(manager.stops, 3);
    }

    function test_measuredResolutionAndUnavailableFps() {
        manager.streaming = true;
        manager.decoding = true;
        manager.thermalStreaming = true;
        manager.thermalDecoding = true;
        videoState.eoFrameSize = Qt.size(1280, 720);
        videoState.irFrameSize = Qt.size(640, 512);
        compare(videoState.resolutionText, "1280x720");
        videoState.selectMode("IR_CAMERA");
        compare(videoState.resolutionText, "640x512");
        videoState.selectMode("SIDE_BY_SIDE");
        compare(videoState.resolutionText, "EO 1280x720 / IR 640x512");
        manager.thermalDecoding = false;
        compare(videoState.resolutionText, "EO 1280x720 / IR --");
        videoState.eoFrameSize = Qt.size(0, 0);
        compare(videoState.resolutionText, "EO -- / IR --");
        compare(videoState.fpsText, "-- FPS");
    }

    function test_modeSelection(data) {
        videoState.selectMode(data.mode);
        compare(videoState.showEo, data.eo);
        compare(videoState.showIr, data.ir);
        compare(settings.rtspUrl.rawValue, "rtsp://legacy/unchanged");
        compare(network.selectedCameraFeed, "EO");
        compare(manager.externalPrimaryVideoUri, "rtsp://127.0.0.1:8554/eo");
        compare(manager.externalThermalVideoUri, "rtsp://127.0.0.1:8554/ir");
        compare(manager.starts, 0);
        compare(manager.stops, 0);
    }

    function test_modeSelection_data() {
        return [
            {
                tag: "eo",
                mode: "EO_CAMERA",
                eo: true,
                ir: false
            },
            {
                tag: "rgb-alias",
                mode: "RGB_ONLY",
                eo: true,
                ir: false
            },
            {
                tag: "ir",
                mode: "IR_CAMERA",
                eo: false,
                ir: true
            },
            {
                tag: "thermal",
                mode: "THERMAL_CAMERA",
                eo: false,
                ir: true
            },
            {
                tag: "thermal-alias",
                mode: "THERMAL_ONLY",
                eo: false,
                ir: true
            },
            {
                tag: "split",
                mode: "SIDE_BY_SIDE",
                eo: true,
                ir: true
            },
            {
                tag: "pip",
                mode: "PIP",
                eo: true,
                ir: true
            }
        ];
    }

    function test_pipSensorSwapDoesNotReconfigureReceivers() {
        videoState.selectMode("PIP");
        verify(videoState.irInset);
        verify(!videoState.eoInset);
        videoState.selectSensor(true);
        verify(videoState.eoInset);
        verify(!videoState.irInset);
        compare(videoState.mode, "PIP");
        videoState.selectSensor(false);
        verify(videoState.irInset);
        videoState.selectMode("SIDE_BY_SIDE");
        verify(!videoState.eoInset);
        verify(!videoState.irInset);
        videoState.selectSensor(true);
        compare(videoState.mode, "IR_CAMERA");
        compare(manager.starts, 0);
        compare(manager.stops, 0);
        compare(settings.rtspUrl.rawValue, "rtsp://legacy/unchanged");
    }

    function test_unavailableEoDoesNotBorrowIrStatus() {
        manager.thermalStreaming = true;
        manager.thermalDecoding = true;
        manager.externalPrimaryVideoUri = "";
        videoState.selectMode("EO_CAMERA");
        verify(!videoState.selectedConfigured);
        verify(!videoState.selectedActive);
        verify(videoState.irActive);
    }

    function test_unavailableIrDoesNotBorrowEoStatus() {
        manager.streaming = true;
        manager.decoding = true;
        manager.hasThermal = false;
        manager.externalThermalVideoUri = "";
        videoState.selectMode("IR_CAMERA");
        verify(!videoState.selectedConfigured);
        verify(!videoState.selectedActive);
        compare(videoState.resolutionText, "--");
        manager.hasThermal = true;
        manager.thermalStreaming = true;
        verify(!videoState.irActive);
        compare(videoState.statusText, "WAITING FOR VIDEO");
        manager.thermalDecoding = true;
        verify(videoState.irActive);
        manager.thermalStreaming = false;
        verify(!videoState.irActive);
        verify(videoState.eoActive);
    }

    name: "CameraVideoState"

    QtObject {
        id: manager

        property bool decoding: false
        property string externalPrimaryVideoUri: "rtsp://127.0.0.1:8554/eo"
        property string externalThermalVideoUri: "rtsp://127.0.0.1:8554/ir"
        property bool hasExternalVideoSources: true
        property bool hasThermal: true
        property bool hasVideo: true
        property int starts: 0
        property int stops: 0
        property bool streaming: false
        property bool thermalDecoding: false
        property bool thermalStreaming: false

        function startVideo() {
            starts++;
        }

        function stopVideo() {
            stops++;
        }
    }

    QtObject {
        id: settings

        property QtObject rtspUrl: QtObject {
            property string rawValue: "rtsp://legacy/unchanged"
        }
        property QtObject streamEnabled: QtObject {
            property bool rawValue: true
        }
    }

    QtObject {
        id: network

        property string eoVideoUrl: "rtsp://legacy/eo"
        property string irVideoUrl: "rtsp://legacy/ir"
        property string selectedCameraFeed: "EO"
        property string thermalVideoUrl: "rtsp://legacy/thermal"
    }

    Component {
        id: stateComponent

        Company.CameraVideoState {
            networkSettings: network
            videoManager: manager
            videoSettings: settings
        }
    }
}
