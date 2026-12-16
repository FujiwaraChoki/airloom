import QtQuick

Window {
    id: popup
    width: 428
    height: 134
    flags: Qt.FramelessWindowHint | Qt.WindowTransparentForInput | Qt.WindowDoesNotAcceptFocus
    color: "transparent"
    property string devicePath
    property string deviceName
    property string model: "pro"
    property int level: -1
    property string eventType
    property real progress: 0
    property real charge: 0
    readonly property bool light: theme.light
    readonly property color ink: light ? "#171e29" : "#fafaff"
    readonly property color secondary: light ? "#505864" : "#c2c3cb"
    readonly property color energy: level <= 20 ? (light ? "#eb4b38" : "#ff6155")
                                                : (light ? "#35bd5b" : "#48e477")
    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft

    function present(path: string, name: string, variant: string, battery: int, event: string) {
        leave.stop()
        enter.stop()
        dismiss.stop()
        devicePath = path
        deviceName = name
        model = variant
        eventType = event
        level = battery
        charge = 0
        show()
        enter.restart()
        spin.restart()
        fillRing.restart()
        dismiss.restart()
    }

    Connections {
        target: backend
        function onPreviewRequested(path, name, model, battery, event) {
            popup.present(path, name, model, battery, event)
        }
        function onBatteryChanged(path, battery) {
            if (popup.visible && popup.devicePath === path && popup.eventType !== "disconnected") {
                popup.level = battery
                if (!fillRing.running)
                    ring.requestPaint()
            }
        }
    }

    NumberAnimation {
        id: enter
        target: popup; property: "progress"
        to: 1; duration: 530
        easing.type: Easing.OutBack; easing.overshoot: 0.99
    }
    NumberAnimation {
        id: leave
        target: popup; property: "progress"
        to: 0; duration: 320; easing.type: Easing.InBack; easing.overshoot: 0.65
        onFinished: {
            popup.hide()
            spin.stop()
        }
    }
    Timer {
        id: dismiss
        interval: popup.eventType === "disconnected" ? 2350 : 4150
        onTriggered: leave.start()
    }
    NumberAnimation {
        id: spin
        target: product; property: "rotationFrame"
        from: 0; to: 144; duration: 3600
        easing.type: Easing.BezierSpline
        easing.bezierCurve: [0.24, 0.05, 0.38, 1, 1, 1]
    }
    NumberAnimation {
        id: fillRing
        target: popup; property: "charge"
        from: 0; to: 1; duration: 1050
        easing.type: Easing.OutCubic
    }
    onChargeChanged: ring.requestPaint()
    onLevelChanged: ring.requestPaint()
    onLightChanged: ring.requestPaint()
    onEventTypeChanged: ring.requestPaint()

    Item {
        id: island
        objectName: "banner"
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(386, Math.max(278, titleText.implicitWidth + 160))
        height: 68
        y: -76 + 96 * popup.progress
        scale: 0.84 + 0.16 * popup.progress
        opacity: Math.min(1, popup.progress * 1.8)
        LayoutMirroring.enabled: popup.rtl
        LayoutMirroring.childrenInherit: true

        Repeater {
            model: 12
            Rectangle {
                required property int index
                anchors.centerIn: parent
                anchors.verticalCenterOffset: 5
                width: island.width + index * 2.5
                height: island.height + index * 2.5
                radius: height / 2
                color: Qt.rgba(0,0,0, (12 - index) * 0.0027)
            }
        }
        Rectangle {
            anchors.fill: parent
            radius: height / 2
            gradient: Gradient {
                GradientStop { position: 0; color: popup.light ? "#d5f8fbff" : "#d03a3b42" }
                GradientStop { position: 1; color: popup.light ? "#cce6edf6" : "#db202026" }
            }
            border.color: popup.light ? "#dcffffff" : "#42ffffff"
            antialiasing: true
        }
        Turntable {
            id: product
            variant: popup.model
            anchors.left: parent.left
            anchors.leftMargin: 15
            anchors.verticalCenter: parent.verticalCenter
            width: 48; height: 48
        }
        Column {
            anchors.centerIn: parent
            width: parent.width - 142
            spacing: 1
            Text {
                id: titleText
                objectName: "bannerTitle"
                width: parent.width
                text: popup.deviceName
                textFormat: Text.PlainText
                color: popup.ink
                horizontalAlignment: Text.AlignHCenter
                font { family: "Inter"; pixelSize: 16; weight: Font.DemiBold; letterSpacing: -0.32 }
                elide: Text.ElideRight
            }
            Text {
                objectName: "bannerStatus"
                width: parent.width
                text: popup.eventType === "disconnected" ? qsTr("Disconnected")
                    : popup.eventType === "low" ? qsTr("Low battery") : qsTr("Connected")
                horizontalAlignment: Text.AlignHCenter
                color: popup.secondary
                font { family: "Inter"; pixelSize: 14; weight: Font.Medium; letterSpacing: -0.14 }
            }
        }
        Item {
            anchors.right: parent.right
            anchors.rightMargin: 11
            anchors.verticalCenter: parent.verticalCenter
            width: 46; height: 46
            Canvas {
                id: ring
                anchors.centerIn: parent
                // Supersample to keep the arc smooth at fractional display scales.
                width: 138; height: 138
                scale: 1 / 3
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.reset()
                    ctx.scale(3,3)
                    ctx.lineCap = "round"
                    ctx.lineJoin = "round"
                    ctx.lineWidth = 4.4
                    const off = popup.eventType === "disconnected"
                    ctx.strokeStyle = popup.light ? "#21233040" : "#29ffffff"
                    ctx.beginPath()
                    ctx.arc(23,23,20,0,2*Math.PI)
                    ctx.stroke()
                    if (popup.level >= 0) {
                        if (popup.level > 0) {
                            ctx.strokeStyle = popup.energy
                            ctx.beginPath()
                            ctx.arc(23,23,20,-Math.PI/2, Math.PI*(2*popup.charge*popup.level/100-0.5))
                            ctx.stroke()
                        }
                    } else {
                        ctx.strokeStyle = off ? popup.secondary : (popup.light ? "#239945" : "#48e477")
                        ctx.lineWidth = 3
                        ctx.beginPath()
                        ctx.moveTo(15,23)
                        if (!off)
                            ctx.lineTo(21,29)
                        ctx.lineTo(31,off ? 23 : 18)
                        ctx.stroke()
                    }
                }
            }
            Text {
                anchors.centerIn: parent
                text: translator.language && popup.level >= 0 ? popup.level.toLocaleString(Qt.locale(), 'f', 0) : ""
                color: popup.secondary
                font { family: "Inter"; pixelSize: 14; weight: Font.DemiBold }
            }
        }
    }
}
