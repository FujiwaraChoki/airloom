import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 492
    height: Math.min(760, Math.max(300, body.implicitHeight + 56))
    minimumWidth: width
    maximumWidth: width
    minimumHeight: 300
    maximumHeight: 760
    visible: true
    title: "Airloom"
    color: theme.background
    font.family: "Inter"
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground
    readonly property color subtle: Qt.alpha(theme.foreground, 0.72)
    readonly property var variants: ["pods", "pro", "max"]
    property int selected: 1
    property bool help: false
    function preview(index: int) {
        selected = index
        backend.preview(variants[index])
    }
    Shortcut { sequence: "?"; onActivated: win.help = !win.help }
    Shortcut { sequence: "Escape"; onActivated: {
        if (win.confirmPath) win.confirmPath = ""
        else if (win.help) win.help = false
        else if (backend.scanning) backend.stopScan()
        else win.close()
    } }
    Shortcut { sequence: "Q"; onActivated: win.close() }
    Shortcut { sequence: "B"; onActivated: backend.settings() }
    Shortcut { sequence: "Space"; onActivated: win.preview(win.selected) }
    Shortcut { sequence: "1"; onActivated: win.preview(0) }
    Shortcut { sequence: "2"; onActivated: win.preview(1) }
    Shortcut { sequence: "3"; onActivated: win.preview(2) }

    component Action: Button {
        id: control
        property bool primary: false
        opacity: enabled ? 1 : 0.55
        implicitHeight: 34
        topInset: 0; bottomInset: 0
        focusPolicy: Qt.TabFocus
        leftPadding: 13
        rightPadding: 13
        background: Rectangle {
            radius: Math.min(theme.radius, 10)
            color: control.primary ? theme.accent : Qt.alpha(theme.foreground, control.hovered ? 0.16 : 0.09)
            opacity: control.down ? 0.65 : 1
            border.color: control.visualFocus ? theme.foreground : "transparent"
        }
        contentItem: Label {
            text: control.text
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font { weight: Font.DemiBold; pixelSize: 13 }
            color: control.primary ? theme.accentForeground : theme.foreground
        }
    }
    property bool previews: false
    property string confirmPath: ""
    onClosing: {
        backend.stopScan()
        confirmPath = ""
        help = false
    }
    function addPods() {
        if (backend.scanning) backend.stopScan()
        else if (backend.state === "off" || backend.state === "offline") backend.powerOn()
        else if (backend.state === "ready") backend.scan()
        else backend.settings()
    }
    Shortcut { sequence: "A"; enabled: !backend.busy; onActivated: win.addPods() }
    Shortcut { sequence: "P"; onActivated: { win.help = false; win.previews = !win.previews } }
    Flickable {
        id: viewport
        anchors.fill: parent
        contentWidth: width
        contentHeight: body.implicitHeight + 56
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
    ColumnLayout {
        id: body
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 28 }
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true
        spacing: 18
        RowLayout {
            spacing: 12
            Image { source: "qrc:/airloom.svg"; sourceSize: Qt.size(40,40) }
            Label { text: "Airloom"; font { pixelSize: 23; weight: Font.DemiBold; letterSpacing: -0.8 } Layout.fillWidth: true }
            Action {
                objectName: "addPods"
                enabled: !backend.busy
                primary: !backend.devices.length && !backend.scanning && (backend.state === "ready" || backend.state === "off")
                text: backend.scanning ? qsTr("Stop search") : backend.state === "ready" ? qsTr("Add AirPods")
                     : backend.state === "missing" ? qsTr("Bluetooth settings") : qsTr("Turn on Bluetooth")
                onClicked: win.addPods()
            }
        }
        RowLayout {
            visible: backend.scanning || !backend.devices.length || backend.state !== "ready"
            spacing: 16
            Turntable {
                id: buds
                variant: "pro"
                Layout.preferredHeight: 80
                Layout.preferredWidth: 80
                NumberAnimation on rotationFrame {
                    from: 0; to: 144; duration: 4000
                    loops: Animation.Infinite
                    running: backend.scanning && win.visible
                    onRunningChanged: if (!running) buds.rotationFrame = 0
                }
            }
            ColumnLayout {
                spacing: 5
                Label {
                    Layout.fillWidth: true
                    text: backend.scanning ? qsTr("Searching for AirPods…")
                        : backend.state === "ready" ? qsTr("Pair your AirPods")
                        : backend.state === "missing" ? qsTr("No Bluetooth adapter found.")
                        : backend.state === "off" ? qsTr("Bluetooth is off.") : qsTr("Bluetooth is unavailable.")
                    wrapMode: Text.Wrap
                    font { pixelSize: 16; weight: Font.DemiBold }
                }
                Label {
                    Layout.fillWidth: true
                    text: backend.state === "ready"
                        ? qsTr("Put your AirPods in pairing mode until the light flashes white. Select your pair below.")
                        : qsTr("Airloom will detect your adapter when it becomes available.")
                    wrapMode: Text.Wrap
                    color: win.subtle
                    font.pixelSize: 14
                }
            }
        }
        Repeater {
            model: backend.devices
            ColumnLayout {
                id: row
                required property var modelData
                readonly property var pod: modelData
                spacing: 8
                Layout.fillWidth: true
                RowLayout {
                    spacing: 13
                    Turntable { variant: row.pod.model; Layout.preferredWidth: 58; Layout.preferredHeight: 58 }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Label {
                            Layout.fillWidth: true
                            text: row.pod.name
                            font { pixelSize: 16; weight: Font.DemiBold }
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                        }
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            color: row.pod.audio ? theme.accent : win.subtle
                            font.pixelSize: 13
                            textFormat: Text.PlainText
                            text: row.pod.operation === "pair" ? qsTr("Pairing…")
                                : row.pod.operation === "connect" ? qsTr("Connecting…")
                                : row.pod.operation === "disconnect" ? qsTr("Disconnecting…")
                                : row.pod.operation === "forget" ? qsTr("Forgetting…")
                                : !row.pod.paired ? row.pod.address
                                : !row.pod.connected ? qsTr("Disconnected")
                                : row.pod.waiting ? qsTr("Setting up audio…")
                                : row.pod.audio ? (row.pod.level < 0 ? qsTr("Audio output") : qsTr("Audio output · %1%").arg(row.pod.level.toLocaleString(Qt.locale(),'f',0)))
                                : row.pod.level < 0 ? qsTr("Connected")
                                : qsTr("Connected · %1%").arg(row.pod.level.toLocaleString(Qt.locale(), 'f', 0))
                        }
                    }
                    Action {
                        objectName: "connectionButton"
                        enabled: !backend.busy && row.pod.powered
                        primary: !row.pod.connected
                        text: !row.pod.paired ? qsTr("Pair") : row.pod.connected ? qsTr("Disconnect") : qsTr("Connect")
                        onClicked: row.pod.paired ? backend.toggleConnection(row.pod.path) : backend.pair(row.pod.path)
                    }
                }
                RowLayout {
                    visible: row.pod.paired && win.confirmPath !== row.pod.path
                    spacing: 8
                    CheckBox {
                        checked: row.pod.preferred
                        enabled: !backend.busy
                        Layout.fillWidth: true
                        text: qsTr("Auto-connect")
                        font.pixelSize: 13
                        onClicked: backend.autoConnect(row.pod.path, checked)
                    }
                    Action {
                        visible: row.pod.connected && !row.pod.audio && !row.pod.waiting
                        text: qsTr("Use for audio")
                        enabled: !backend.busy
                        onClicked: backend.useOutput(row.pod.path)
                    }
                    Action {
                        text: qsTr("Forget…")
                        enabled: !backend.busy
                        onClicked: win.confirmPath = row.pod.path
                    }
                }
                RowLayout {
                    visible: win.confirmPath === row.pod.path
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Remove this pairing?")
                        wrapMode: Text.Wrap
                        font.pixelSize: 14
                    }
                    Action { text: qsTr("Cancel"); onClicked: win.confirmPath = "" }
                    Action {
                        text: qsTr("Forget")
                        onClicked: {
                            const key = win.confirmPath
                            win.confirmPath = ""
                            backend.forget(key)
                        }
                    }
                }
            }
        }
        RowLayout {
            visible: backend.error.length > 0
            Label {
                Layout.fillWidth: true
                text: backend.error
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: theme.foreground
                font.pixelSize: 14
            }
            Action { text: qsTr("Dismiss"); onClicked: backend.dismissError() }
        }
        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Qt.alpha(theme.foreground,0.12) }
        RowLayout {
            Label {
                Layout.fillWidth: true
                font { pixelSize: 14; weight: Font.Medium }
                text: qsTr("Switch audio on connection")
                wrapMode: Text.Wrap
            }
            Switch {
                objectName: "routingSwitch"
                checked: backend.routing
                Accessible.name: qsTr("Switch audio on connection")
                onClicked: backend.routeAutomatically(checked)
            }
        }
        RowLayout {
            Action {
                text: win.previews && !win.help ? qsTr("Hide previews") : qsTr("Preview a connection")
                onClicked: { win.previews = !win.previews || win.help; win.help = false }
            }
            Item { Layout.fillWidth: true }
            Action {
                text: qsTr("Shortcuts")
                onClicked: win.help = !win.help
            }
        }
        RowLayout {
            visible: win.previews && !win.help
            spacing: 10
            Repeater {
                model: win.variants
                AbstractButton {
                    id: tile
                    required property string modelData
                    required property int index
                    objectName: "preview" + index
                    Layout.fillWidth: true
                    Layout.preferredWidth: 120
                    Layout.preferredHeight: 130
                    focusPolicy: Qt.TabFocus
                    text: ["AirPods","AirPods Pro","AirPods Max"][index]
                    onClicked: win.preview(index)
                    background: Rectangle {
                        radius: theme.radius
                        color: Qt.alpha(theme.foreground, tile.hovered ? 0.12 : 0.06)
                        border.color: tile.hovered || tile.visualFocus ? theme.accent : Qt.alpha(theme.foreground,0.08)
                    }
                    contentItem: Column {
                        spacing: 8
                        topPadding: 12
                        Turntable {
                            id: product
                            anchors.horizontalCenter: parent.horizontalCenter
                            variant: tile.modelData
                            width: 76; height: 76
                            NumberAnimation on rotationFrame {
                                from: 0; to: 144
                                duration: 2200
                                easing.type: Easing.InOutCubic
                                running: tile.hovered
                                alwaysRunToEnd: true
                            }
                        }
                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: tile.text
                            font { pixelSize: 13; weight: Font.Medium }
                        }
                    }
                }
            }
        }
        GridLayout {
            visible: win.help
            columns: 2
            columnSpacing: 28
            rowSpacing: 9
            Repeater {
                model: ["A", qsTr("Add AirPods"), "P", qsTr("Preview a connection"), "1 / 2 / 3", qsTr("Preview each model"), "Space", qsTr("Replay preview"),
                        "B", qsTr("Bluetooth settings"), "?", qsTr("Shortcuts"), "Q / Esc", qsTr("Close")]
                Label {
                    required property string modelData
                    required property int index
                    text: modelData
                    color: index % 2 ? theme.foreground : theme.accent
                    font.pixelSize: 14
                }
            }
        }
    }
}
}
