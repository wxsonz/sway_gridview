// gui/qml/WindowThumb.qml: one window in a tile: its captured frame with a
// soft shadow, its app's icon under it, a lift and its title on hover, and
// the glide from where it was on screen when a move or a drop changed the
// layout. gui/qml/CONTRACT.md
pragma ComponentBehavior: Bound

import QtQuick

Item {
    id: thumb

    // one window of core/spread's layout (gui/bridge/CONTRACT.md)
    required property var modelData
    required property var grid
    // the open/close animation, 0..1
    required property real progress
    // the item the window lives in; landing rects are mapped into it
    required property Item home
    required property var landings
    required property bool layoutAnimating
    required property int layoutDuration
    // where it sits now, without a glide (Tile works it out)
    required property real baseX
    required property real baseY
    required property real baseWidth
    required property real baseHeight
    // may it lift on hover (nothing is being dragged)
    required property bool canLift
    // the widest the title may be
    required property real captionRoom

    // the pointer is over it (Tile works it out, icon included)
    required property bool hovered
    readonly property bool lifted: hovered && canLift
    scale: lifted ? 1.04 : 1
    Behavior on scale { NumberAnimation { duration: 150; easing.type: Easing.OutCubic } }

    readonly property string key: String(modelData.conId)

    // a window landing here glides from dropFrom (layer coordinates) into
    // its place as dropMix goes 0 -> 1
    property rect dropFrom
    property real dropMix: 1
    readonly property bool landing: dropMix < 1
    // set before the glide starts so the slide Behaviors never chase its
    // first jump
    property bool gliding: false

    x: landing ? lerp(dropFrom.x, baseX, dropMix) : baseX
    y: landing ? lerp(dropFrom.y, baseY, dropMix) : baseY
    width: landing ? lerp(dropFrom.width, baseWidth, dropMix) : baseWidth
    height: landing ? lerp(dropFrom.height, baseHeight, dropMix) : baseHeight

    function lerp(from, to, t) {
        return from + (to - from) * t;
    }

    // glides from where landings says it was on screen, if it says
    function land() {
        const r = landings[key];
        if (!r) {
            return;
        }
        const a = home.mapFromItem(null, r.x, r.y);
        const b = home.mapFromItem(null, r.x + r.width, r.y + r.height);
        gliding = true;
        dropFrom = Qt.rect(a.x, a.y, b.x - a.x, b.y - a.y);
        dropMix = 0;
        landAnimation.restart();
    }

    Component.onCompleted: land()

    NumberAnimation {
        id: landAnimation
        target: thumb
        property: "dropMix"
        to: 1
        duration: thumb.layoutDuration
        easing.type: Easing.OutCubic
        onFinished: thumb.gliding = false
    }

    // the glide drives position itself, so these stay off while it runs
    Behavior on x { enabled: thumb.layoutAnimating && !thumb.gliding; NumberAnimation { duration: thumb.layoutDuration; easing.type: Easing.OutCubic } }
    Behavior on y { enabled: thumb.layoutAnimating && !thumb.gliding; NumberAnimation { duration: thumb.layoutDuration; easing.type: Easing.OutCubic } }
    Behavior on width { enabled: thumb.layoutAnimating && !thumb.gliding; NumberAnimation { duration: thumb.layoutDuration; easing.type: Easing.OutCubic } }
    Behavior on height { enabled: thumb.layoutAnimating && !thumb.gliding; NumberAnimation { duration: thumb.layoutDuration; easing.type: Easing.OutCubic } }
    Behavior on opacity { enabled: thumb.layoutAnimating; NumberAnimation { duration: thumb.layoutDuration } }

    // soft in the grid, deeper while lifted; none on the real desktop
    SoftShadow {
        area: Qt.rect(0, thumb.lifted ? 6 : 3, thumb.width, thumb.height)
        corner: 4
        blur: thumb.lifted ? 24 : 12
        strength: thumb.lifted ? 0.6 : 0.45
        opacity: thumb.progress
        Behavior on blur { NumberAnimation { duration: 150 } }
    }

    // no frame yet (or none to be had): a plain card
    Rectangle {
        anchors.fill: parent
        color: "#2a2a33"
        visible: frame.status !== Image.Ready
    }

    Image {
        id: frame
        anchors.fill: parent
        source: thumb.grid.thumbs[thumb.key] ?? ""
        smooth: true
        mipmap: true
        cache: false
    }

    Image {
        id: icon
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.bottom
        width: thumb.grid.iconSize
        height: width
        sourceSize: Qt.size(width, height)
        source: "image://icon/" + thumb.modelData.appId
        opacity: thumb.progress
    }

    // the title over the icon while hovered
    Rectangle {
        visible: thumb.lifted
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: icon.top
        anchors.bottomMargin: 4
        width: Math.min(caption.implicitWidth, thumb.captionRoom) + 16
        height: caption.implicitHeight + 8
        radius: 4
        color: Qt.rgba(0.12, 0.12, 0.16, 0.92)

        Text {
            id: caption
            anchors.centerIn: parent
            width: parent.width - 16
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: thumb.modelData.title
            color: "#dcd7ba"
            font.pixelSize: 12
        }
    }

}
