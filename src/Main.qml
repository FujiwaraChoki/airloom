import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 450
    height: Math.max(338, body.implicitHeight + 56)
    minimumWidth: width
    maximumWidth: width
    minimumHeight: 338
    maximumHeight: 950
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
    Shortcut { sequence: "Escape"; onActivated: win.help ? win.help = false : win.close() }
    Shortcut { sequence: "Q"; onActivated: win.close() }
    Shortcut { sequence: "B"; onActivated: backend.settings() }
    Shortcut { sequence: "Space"; onActivated: win.preview(win.selected) }
    Shortcut { sequence: "1"; onActivated: win.preview(0) }
    Shortcut { sequence: "2"; onActivated: win.preview(1) }
    Shortcut { sequence: "3"; onActivated: win.preview(2) }

    component Action: Button {
        id: control
        property bool primary: false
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
    ColumnLayout {
        id: body
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 28 }
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true
        spacing: 16
        RowLayout {
            spacing: 12
            Image { source: "qrc:/airloom.svg"; sourceSize: Qt.size(40,40) }
            Label { text: "Airloom"; font { pixelSize: 23; weight: Font.DemiBold; letterSpacing: -0.8 } Layout.fillWidth: true }
            Action { text: qsTr("Bluetooth"); onClicked: backend.settings() }
        }
        Label {
            Layout.fillWidth: true
            visible: !backend.devices.length || backend.state !== "ready"
            text: backend.state === "ready" ? qsTr("Pair your AirPods in Bluetooth settings.")
                : backend.state === "missing" ? qsTr("No Bluetooth adapter found.")
                : backend.state === "off" ? qsTr("Bluetooth is off.") : qsTr("Bluetooth is unavailable.")
            wrapMode: Text.Wrap
            color: win.subtle
            font.pixelSize: 14
        }
        Repeater {
            model: backend.devices
            RowLayout {
                id: row
                required property var modelData
                spacing: 12
                Turntable { variant: row.modelData.model; Layout.preferredWidth: 44; Layout.preferredHeight: 44 }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Label {
                        Layout.fillWidth: true
                        text: row.modelData.name
                        font { pixelSize: 15; weight: Font.DemiBold }
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                    }
                    Label {
                        color: win.subtle
                        font.pixelSize: 13
                        text: !row.modelData.connected ? qsTr("Disconnected")
                            : row.modelData.level < 0 ? qsTr("Connected")
                            : qsTr("Connected · %1%").arg(row.modelData.level.toLocaleString(Qt.locale(), 'f', 0))
                    }
                }
                Action {
                    enabled: !row.modelData.busy && backend.state === "ready"
                    primary: !row.modelData.connected
                    text: row.modelData.connected ? qsTr("Disconnect") : qsTr("Connect")
                    onClicked: backend.toggleConnection(row.modelData.path)
                }
            }
        }
        Label {
            Layout.fillWidth: true
            visible: backend.error.length > 0
            text: backend.error
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: theme.foreground
        }
        Rectangle { Layout.fillWidth: true; Layout.topMargin: 5; Layout.preferredHeight: 1; color: Qt.alpha(theme.foreground,0.12) }
        RowLayout {
            Label {
                text: win.help ? qsTr("Shortcuts") : qsTr("Preview a connection")
                font { weight: Font.DemiBold; pixelSize: 15 }
                Layout.fillWidth: true
            }
            ToolButton {
                text: win.help ? "×" : "?"
                Accessible.name: qsTr("Shortcuts")
                implicitWidth: 28; implicitHeight: 28
                font.pixelSize: 16
                onClicked: win.help = !win.help
            }
        }
        RowLayout {
            visible: !win.help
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
                model: ["1 / 2 / 3", qsTr("Preview each model"), "Space", qsTr("Replay preview"),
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
