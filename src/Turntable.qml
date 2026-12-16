import QtQuick

Item {
    id: roll
    required property string variant
    property real rotationFrame: 0
    readonly property int frameIndex: Math.floor(rotationFrame) % 144
    clip: true

    // Move a single texture under the viewport to avoid decoding during the spin.
    Image {
        source: "qrc:/frames/" + roll.variant + ".webp"
        width: roll.width * 12
        height: roll.height * 12
        x: -(roll.frameIndex % 12) * roll.width
        y: -Math.floor(roll.frameIndex / 12) * roll.height
        smooth: true
        mipmap: true
    }
}
