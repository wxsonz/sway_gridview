// gui/qml/SoftShadow.qml: a soft shadow under a rounded box (area, in the
// parent's coordinates), drawn by shaders/shadow.frag in one pass; it
// reaches blur past the box on every side; none in holeArea (the parent's
// coordinates), under a see-through window. gui/qml/CONTRACT.md
import QtQuick

ShaderEffect {
    id: shadow

    required property rect area
    required property real corner
    required property real blur
    required property real strength
    property rect holeArea: Qt.rect(0, 0, 0, 0)

    x: area.x - blur
    y: area.y - blur
    width: area.width + 2 * blur
    height: area.height + 2 * blur
    visible: opacity > 0 && strength > 0

    readonly property size size: Qt.size(width, height)
    readonly property vector4d shape: Qt.vector4d(blur, blur, area.width, area.height)
    readonly property vector4d hole: Qt.vector4d(holeArea.x - x, holeArea.y - y,
        holeArea.width, holeArea.height)
    fragmentShader: "shadow.frag.qsb"
}
