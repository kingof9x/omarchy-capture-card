import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtMultimedia

// The main window: the picture on the left and the "Stats for nerds" sidebar on the right.
// It reads the capture card and the statistics from "backend" (src/backend.h).
// All keyboard shortcuts are Shortcut items in this file.
// Super+Esc is not here: Hyprland catches it first (see README.md).

ApplicationWindow {
    id: win
    width: 1024
    height: 576
    minimumWidth: 480
    minimumHeight: 300
    visible: true
    title: "HDMI Capture"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property bool fullScreen: visibility === Window.FullScreen
    property bool statsOpen: false
    // Full screen shows only the picture. Entering full screen closes the sidebar.
    // Leaving full screen opens it again if it was open before.
    // This works for each way to leave: a key, the button, or Super+Esc from Hyprland.
    property bool statsBeforeFullScreen: false
    // The last camera error, and the area where the picture is drawn.
    property string cameraError: ""
    property rect shownRect: Qt.rect(0, 0, 0, 0)

    function toggleFullScreen() {
        if (fullScreen) {
            showNormal()
        } else {
            statsBeforeFullScreen = statsOpen
            statsOpen = false
            showFullScreen()
        }
    }
    onFullScreenChanged: if (!fullScreen) statsOpen = statsBeforeFullScreen

    // Formats a size as "1920 × 1080".
    function size(s) { return s.width > 0 ? s.width + " × " + s.height : "—" }
    // Formats a number for the current language.
    // It reads translator.language, so the numbers update when the language changes.
    function number(value, decimals) {
        return Number(value).toLocaleString(Qt.locale(translator.language), 'f', decimals)
    }
    // Formats a USB speed, for example "5 Gbit/s".
    function speed(mbits) {
        if (mbits <= 0)
            return ""
        return mbits >= 1000 ? number(mbits / 1000, mbits % 1000 ? 1 : 0) + " Gbit/s" : mbits + " Mbit/s"
    }

    Shortcut { sequences: ["F", "Space"]; onActivated: win.toggleFullScreen() }
    Shortcut { sequence: "Escape"; enabled: win.fullScreen; onActivated: win.showNormal() }
    Shortcut { sequence: "S"; onActivated: win.statsOpen = !win.statsOpen }
    Shortcut { sequence: "?"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; onActivated: Qt.quit() }

    // For right-to-left languages the window is mirrored.
    // The Translator sets the layout direction of the application.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        RowLayout {
            anchors.fill: parent
            spacing: 0

            // The picture. It keeps its aspect ratio and scales to fit the window.
            Rectangle {
                id: screen
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "black"

                // Qt Multimedia starts only when a card is connected.
                // This keeps the start of the app fast.
                Loader {
                    id: capture
                    anchors.fill: parent
                    active: backend.deviceAvailable
                    sourceComponent: Item {
                        Component.onCompleted: win.cameraError = ""

                        CaptureSession {
                            camera: Camera {
                                cameraDevice: backend.cameraDevice
                                cameraFormat: backend.cameraFormat
                                active: true
                                onErrorOccurred: (error, errorString) => win.cameraError = errorString
                            }
                            videoOutput: video
                        }
                        VideoOutput {
                            id: video
                            anchors.fill: parent
                            fillMode: VideoOutput.PreserveAspectFit
                            Component.onCompleted: backend.watch(videoSink)
                            onContentRectChanged: win.shownRect = contentRect
                        }
                    }
                }

                ColumnLayout {
                    objectName: "message"
                    anchors.centerIn: parent
                    width: Math.min(parent.width - 48, 420)
                    spacing: 8
                    visible: !backend.deviceAvailable || win.cameraError !== "" || !backend.receiving

                    Label {
                        objectName: "messageTitle"
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        font.pixelSize: 22
                        color: "white"
                        text: !backend.deviceAvailable ? qsTr("No HDMI capture card")
                            : win.cameraError !== "" ? qsTr("The capture card can't be opened")
                            : qsTr("Waiting for a picture")
                    }
                    Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        color: "#bbbbbb"
                        text: !backend.deviceAvailable ? qsTr("Plug a USB HDMI capture card into this computer, and a source into the card.")
                            : win.cameraError !== "" ? win.cameraError
                            : qsTr("%1 is connected, but no frames are arriving.").arg(backend.deviceName)
                    }
                }

                // When the mouse moves, the controls show.
                // When the mouse stops, the controls and the pointer hide after 2.5 seconds.
                // A double-click toggles full screen.
                MouseArea {
                    id: pointer
                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton
                    cursorShape: controls.shown || !win.fullScreen ? Qt.ArrowCursor : Qt.BlankCursor
                    onPositionChanged: controls.wake()
                    onDoubleClicked: win.toggleFullScreen()
                }

                Item {
                    id: controls
                    anchors.fill: parent
                    property bool awake: true
                    // In a window, the controls show while the pointer is on the window.
                    // In full screen, they show only while the pointer moves.
                    // They always show when there is no picture.
                    readonly property bool shown: awake || !backend.receiving || (!win.fullScreen && pointer.containsMouse)
                    function wake() { awake = true; rest.restart() }
                    Timer { id: rest; interval: 2500; running: true; onTriggered: controls.awake = false }

                    Button {
                        id: fullScreenButton
                        objectName: "fullScreenButton"
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        anchors.margins: 16
                        opacity: controls.shown ? 1 : 0
                        visible: opacity > 0
                        Behavior on opacity { NumberAnimation { duration: 200 } }
                        text: win.fullScreen ? qsTr("Exit full screen") : qsTr("Full screen")
                        focusPolicy: Qt.NoFocus
                        hoverEnabled: true
                        onHoveredChanged: controls.wake()
                        onClicked: win.toggleFullScreen()
                        Material.roundedScale: theme.radius
                        // The button is on the picture, not on a theme color.
                        // Thus it has its own dark background and white text.
                        background: Rectangle {
                            implicitHeight: 40
                            radius: Math.min(8, theme.radius)
                            color: fullScreenButton.hovered ? "#cc000000" : "#99000000"
                            border.color: "#55ffffff"
                        }
                        contentItem: RowLayout {
                            spacing: 10
                            FullScreenIcon {
                                Layout.preferredWidth: 16
                                Layout.preferredHeight: 16
                                inward: win.fullScreen
                            }
                            Label {
                                text: fullScreenButton.text
                                color: "white"
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                visible: sidebar.visible
                color: theme.colors.selection
            }

            // The "Stats for nerds" sidebar.
            // When closed, it is a narrow strip with an open button. When open, it shows the statistics.
            Rectangle {
                id: sidebar
                objectName: "sidebar"
                Layout.fillHeight: true
                Layout.preferredWidth: win.statsOpen ? 300 : 44
                visible: win.statsOpen || !win.fullScreen
                color: theme.colors.lighter_background || theme.background
                clip: true
                Behavior on Layout.preferredWidth { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }

                ToolButton {
                    objectName: "openStats"
                    visible: !win.statsOpen
                    anchors.top: parent.top
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.topMargin: 4
                    text: win.rightToLeft ? "›" : "‹"
                    font.pixelSize: 22
                    focusPolicy: Qt.NoFocus
                    Material.roundedScale: theme.radius
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Stats for nerds")
                    onClicked: win.statsOpen = true
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    anchors.topMargin: 8
                    spacing: 12
                    visible: win.statsOpen

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            objectName: "statsTitle"
                            Layout.fillWidth: true
                            text: qsTr("Stats for nerds")
                            font.bold: true
                            font.pixelSize: 16
                            elide: Text.ElideRight
                        }
                        ToolButton {
                            objectName: "closeStats"
                            text: win.rightToLeft ? "‹" : "›"
                            font.pixelSize: 22
                            focusPolicy: Qt.NoFocus
                            Material.roundedScale: theme.radius
                            onClicked: win.statsOpen = false
                        }
                    }

                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        contentWidth: availableWidth

                        ColumnLayout {
                            width: parent.width
                            spacing: 10

                            Repeater {
                                objectName: "stats"
                                // Each row is a name and a value. "—" means that there is no value now.
                                model: {
                                    const shown = win.shownRect
                                    const scale = Screen.devicePixelRatio
                                    const frame = backend.frameSize
                                    return [
                                        { name: qsTr("Signal"), value: !backend.deviceAvailable ? qsTr("No capture card")
                                                                     : backend.receiving ? qsTr("Receiving") : qsTr("No frames") },
                                        { name: qsTr("Device"), value: backend.deviceName || "—" },
                                        { name: qsTr("Device node"), value: backend.devicePath || "—" },
                                        { name: "USB", value: [backend.usbId, win.speed(backend.usbSpeed)].filter(s => s).join(" · ") || "—" },
                                        { name: qsTr("Capture format"), value: backend.captureFormat
                                              ? qsTr("%1, %2 at %3 fps").arg(backend.captureFormat).arg(win.size(backend.captureSize)).arg(win.number(backend.captureFps, 0))
                                              : "—" },
                                        { name: qsTr("Frame size"), value: backend.receiving ? win.size(frame) : "—" },
                                        { name: qsTr("Frame rate"), value: backend.receiving ? win.number(backend.fps, 1) + " fps" : "—" },
                                        { name: qsTr("Frame interval"), value: backend.receiving
                                              ? win.number(backend.intervalMs, 1) + " ms ± " + win.number(backend.jitterMs, 1) + " ms" : "—" },
                                        { name: qsTr("Frames received"), value: win.number(backend.framesReceived, 0) },
                                        { name: qsTr("Decoded as"), value: backend.receiving ? backend.decodedFormat : "—" },
                                        { name: qsTr("Color"), value: backend.receiving
                                              ? [backend.colorSpace, backend.fullRange ? qsTr("full range") : qsTr("limited range")].filter(s => s).join(" · ") : "—" },
                                        { name: qsTr("Shown at"), value: backend.receiving && frame.width > 0 && shown.width > 0
                                              ? qsTr("%1 (%2%)").arg(win.size(Qt.size(Math.round(shown.width * scale), Math.round(shown.height * scale))))
                                                                .arg(win.number(shown.width * scale / frame.width * 100, 0))
                                              : "—" },
                                        { name: qsTr("Audio input"), value: backend.audioDevice || qsTr("None") }
                                    ]
                                }
                                delegate: ColumnLayout {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Label {
                                        Layout.fillWidth: true
                                        text: modelData.name
                                        opacity: 0.6
                                        font.pixelSize: 12
                                        elide: Text.ElideRight
                                    }
                                    Label {
                                        Layout.fillWidth: true
                                        text: modelData.value
                                        font.pixelSize: 14
                                        wrapMode: Text.Wrap
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // The list of shortcuts. The "?" key opens it.
    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 8
            // A Popup is not an Item. It does not get the mirroring of the window,
            // so its content sets the mirroring again.
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Repeater {
                model: [
                    { keys: "F / Space", action: qsTr("Full screen on or off") },
                    { keys: "Esc / Super+Esc", action: qsTr("Leave full screen") },
                    { keys: "S", action: qsTr("Show or hide the stats for nerds") },
                    { keys: "?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24

                    Label {
                        Layout.preferredWidth: 130
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label { text: modelData.action }
                }
            }
        }
    }
}
