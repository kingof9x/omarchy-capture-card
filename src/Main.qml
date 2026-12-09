import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtMultimedia

ApplicationWindow {
    id: win
    width: 1024
    height: 576
    minimumWidth: 480
    minimumHeight: 300
    visible: true
    title: "HDMI"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property bool fullScreen: visibility === Window.FullScreen
    property bool statsOpen: false
    // Full screen is for the picture: the stats close on the way in and come
    // back on the way out, however full screen was left (a key, the button,
    // or Hyprland's own Super+Esc).
    property bool statsBeforeFullScreen: false
    // What the camera reported going wrong, and where the picture is drawn.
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

    function size(s) { return s.width > 0 ? s.width + " × " + s.height : "—" }
    // Reads the language so the numbers re-render when it changes.
    function number(value, decimals) {
        return Number(value).toLocaleString(Qt.locale(translator.language), 'f', decimals)
    }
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

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        RowLayout {
            anchors.fill: parent
            spacing: 0

            // The picture, scaled to fit whatever size the window is.
            Rectangle {
                id: screen
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "black"

                // Qt Multimedia starts only once there is a card to show.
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

                // Moving the mouse brings the controls back; they and the
                // pointer fade away when it rests.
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
                    // In a window they stay while the pointer is over it; full screen,
                    // only while it moves.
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
                        // It sits on the picture, whatever the theme, so it
                        // carries its own dark backing.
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

            // Stats for nerds: a narrow rail when closed, the stats when open.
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
            // A popup is not an Item and doesn't inherit the window's
            // mirroring, so its content opts in.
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
