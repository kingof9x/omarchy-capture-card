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
    // The MediaRecorder in the capture session. It is null when there is no card.
    property var recorder: null
    readonly property bool isRecording: recorder !== null && recorder.recorderState === MediaRecorder.RecordingState
    // The last saved recording, and the last recording error.
    property string savedFile: ""
    property string recordError: ""
    // Set when the user quits during a recording. The app quits when the file is complete.
    property bool quitAfterRecording: false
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

    // Starts or stops a recording. A recording starts only when frames arrive.
    function toggleRecording() {
        if (isRecording) {
            recorder.stop()
            return
        }
        if (recorder === null || !backend.receiving)
            return
        const file = recording.nextFile()
        if (file.toString() === "") {
            recordError = qsTr("The folder %1 cannot be made.").arg(recording.folderDisplay)
            return
        }
        recordError = ""
        savedFile = ""
        recorder.outputLocation = file
        recorder.record()
    }

    // Quits. During a recording, it stops the recording first, so that the file is complete.
    function quit() {
        if (isRecording) {
            quitAfterRecording = true
            recorder.stop()
        } else {
            Qt.quit()
        }
    }
    onClosing: (close) => {
        if (isRecording) {
            close.accepted = false
            quit()
        }
    }

    // Formats a duration in milliseconds as "1:02:03" or "2:03".
    function duration(ms) {
        const total = Math.floor(ms / 1000)
        const h = Math.floor(total / 3600), m = Math.floor(total / 60) % 60, s = total % 60
        const pad = n => (n < 10 ? "0" : "") + n
        return h > 0 ? h + ":" + pad(m) + ":" + pad(s) : m + ":" + pad(s)
    }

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
    Shortcut { sequence: "R"; onActivated: win.toggleRecording() }
    Shortcut { sequence: "Q"; onActivated: win.quit() }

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
                        Component.onCompleted: {
                            win.cameraError = ""
                            win.recorder = recorder
                        }
                        Component.onDestruction: win.recorder = null

                        CaptureSession {
                            camera: Camera {
                                cameraDevice: backend.cameraDevice
                                cameraFormat: backend.cameraFormat
                                active: true
                                onErrorOccurred: (error, errorString) => win.cameraError = errorString
                            }
                            videoOutput: video
                            // The audio input of the card goes only to the recording. The app does not play it.
                            audioInput: recording.recordAudio && backend.audioDevice !== "" ? cardAudio : null
                            recorder: MediaRecorder {
                                id: recorder
                                quality: MediaRecorder.HighQuality
                                mediaFormat {
                                    fileFormat: recording.fileFormat
                                    videoCodec: recording.videoCodec
                                    audioCodec: recording.audioCodec
                                }
                                onRecorderStateChanged: {
                                    // The state changes to stopped when the file is complete.
                                    if (recorderState !== MediaRecorder.StoppedState)
                                        return
                                    if (actualLocation.toString() !== "" && win.recordError === "")
                                        win.savedFile = decodeURIComponent(actualLocation.toString().split("/").pop())
                                    if (win.quitAfterRecording)
                                        Qt.quit()
                                }
                                onErrorOccurred: (error, errorString) => {
                                    win.recordError = qsTr("The recording failed: %1").arg(errorString)
                                    recording.discardEmpty(outputLocation)
                                }
                            }
                        }
                        AudioInput {
                            id: cardAudio
                            device: backend.audioInput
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
                            : qsTr("%1 is connected, but no frames are arriving. Is another program using it?").arg(backend.deviceName)
                    }
                }

                // A red "REC" mark and the time, while a recording runs. It also shows in full screen.
                Rectangle {
                    objectName: "recordingMark"
                    visible: win.isRecording
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.margins: 16
                    width: markRow.implicitWidth + 20
                    height: 32
                    radius: Math.min(8, theme.radius)
                    color: "#99000000"
                    RowLayout {
                        id: markRow
                        anchors.centerIn: parent
                        spacing: 8
                        Rectangle {
                            Layout.preferredWidth: 12
                            Layout.preferredHeight: 12
                            radius: 6
                            color: "#ff3b30"
                        }
                        Label {
                            text: "REC " + win.duration(win.recorder ? win.recorder.duration : 0)
                            color: "white"
                            font.bold: true
                        }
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

                            // The Record section: the settings and the start and stop button.
                            // The settings cannot change during a recording.
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Label {
                                    text: qsTr("Record")
                                    font.bold: true
                                    font.pixelSize: 14
                                }

                                Label {
                                    text: qsTr("File format")
                                    opacity: 0.6
                                    font.pixelSize: 12
                                }
                                ComboBox {
                                    objectName: "fileFormatBox"
                                    Layout.fillWidth: true
                                    model: recording.fileFormats
                                    textRole: "name"
                                    valueRole: "value"
                                    enabled: !win.isRecording
                                    focusPolicy: Qt.NoFocus
                                    Material.roundedScale: theme.radius
                                    currentIndex: recording.fileFormats.findIndex(f => f.value === recording.fileFormat)
                                    onActivated: recording.fileFormat = currentValue
                                }

                                Label {
                                    text: qsTr("Video encoding")
                                    opacity: 0.6
                                    font.pixelSize: 12
                                }
                                ComboBox {
                                    objectName: "videoCodecBox"
                                    Layout.fillWidth: true
                                    model: recording.videoCodecs
                                    textRole: "name"
                                    valueRole: "value"
                                    enabled: !win.isRecording
                                    focusPolicy: Qt.NoFocus
                                    Material.roundedScale: theme.radius
                                    currentIndex: recording.videoCodecs.findIndex(c => c.value === recording.videoCodec)
                                    onActivated: recording.videoCodec = currentValue
                                }

                                CheckBox {
                                    Layout.fillWidth: true
                                    // The audio codec follows the file format, for example AAC for Matroska.
                                    text: recording.audioCodecName !== "" ? qsTr("Record audio (%1)").arg(recording.audioCodecName)
                                                                          : qsTr("Record audio")
                                    checked: recording.recordAudio && backend.audioDevice !== ""
                                    enabled: !win.isRecording && backend.audioDevice !== "" && recording.audioCodecName !== ""
                                    focusPolicy: Qt.NoFocus
                                    onToggled: recording.recordAudio = checked
                                }

                                Label {
                                    text: qsTr("Save to")
                                    opacity: 0.6
                                    font.pixelSize: 12
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    Label {
                                        objectName: "folderLabel"
                                        Layout.fillWidth: true
                                        text: recording.folderDisplay
                                        elide: Text.ElideMiddle
                                    }
                                    Button {
                                        text: qsTr("Choose…")
                                        flat: true
                                        enabled: !win.isRecording
                                        focusPolicy: Qt.NoFocus
                                        Material.roundedScale: theme.radius
                                        onClicked: recording.chooseFolder()
                                    }
                                }

                                Button {
                                    id: recordButton
                                    objectName: "recordButton"
                                    Layout.fillWidth: true
                                    text: win.isRecording ? qsTr("Stop recording") : qsTr("Start recording")
                                    enabled: win.isRecording || (win.recorder !== null && backend.receiving)
                                    focusPolicy: Qt.NoFocus
                                    Material.roundedScale: theme.radius
                                    onClicked: win.toggleRecording()
                                    contentItem: RowLayout {
                                        spacing: 8
                                        Item { Layout.fillWidth: true }
                                        // A red dot to start, a square to stop.
                                        Rectangle {
                                            Layout.preferredWidth: 12
                                            Layout.preferredHeight: 12
                                            radius: win.isRecording ? 2 : 6
                                            color: recordButton.enabled ? "#ff3b30" : "#888888"
                                        }
                                        Label {
                                            text: recordButton.text
                                            font: recordButton.font
                                        }
                                        Item { Layout.fillWidth: true }
                                    }
                                }

                                Label {
                                    objectName: "recordStatus"
                                    Layout.fillWidth: true
                                    wrapMode: Text.Wrap
                                    font.pixelSize: 12
                                    visible: text !== ""
                                    color: win.recordError !== "" || recording.error !== "" ? theme.colors.red : theme.foreground
                                    text: win.recordError !== "" ? win.recordError
                                        : recording.error !== "" ? recording.error
                                        : win.isRecording ? qsTr("Recording, %1").arg(win.duration(win.recorder.duration))
                                        : win.savedFile !== "" ? qsTr("Saved %1").arg(win.savedFile)
                                        : ""
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 1
                                Layout.topMargin: 6
                                Layout.bottomMargin: 6
                                color: theme.colors.selection
                            }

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
                    { keys: "R", action: qsTr("Start or stop a recording") },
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
