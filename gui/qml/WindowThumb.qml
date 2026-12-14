// gui/qml/WindowThumb.qml: one window in a tile: its captured frame with a
// soft shadow, its app's icon under it, a lift and its title on hover, the
// glide from where it was on screen when a move or a drop changed the
// layout, and the dithered fade its first frame comes in with when it had
// none at the open. gui/qml/CONTRACT.md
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

    Component.onCompleted: {
        land();
        // no picture yet (opened since the last grid): empty until its frame
        // comes after the zoom, then faded in; the software renderer can't
        // run the shader
        if (thumb.grid.thumbs[key] === undefined && GraphicsInfo.api !== GraphicsInfo.Software) {
            revealMix = 0;
            giveUp.start();
        }
    }

    // 0: nothing of it shown yet (its icon aside), 1: all of it
    property real revealMix: 1
    readonly property bool revealing: revealMix < 1

    function startReveal() {
        if (revealMix > 0 || revealAnimation.running) {
            return;
        }
        giveUp.stop();
        revealAnimation.restart();
    }

    NumberAnimation {
        id: revealAnimation
        target: thumb
        property: "revealMix"
        to: 1
        duration: 350
        easing.type: Easing.OutQuad
    }

    // a window that gives no frame comes in as a plain card, not never
    Timer {
        id: giveUp
        interval: thumb.grid.animationMs + 600
        onTriggered: thumb.startReveal()
    }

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

    // how opaque the app draws itself (core/settings' --window-opacity):
    // sway's copy is opaque, over black, so seethrough.frag draws it
    // see-through again; the software renderer can't run it
    readonly property real windowOpacity: modelData.opacity ?? 1
    readonly property bool seeThrough: windowOpacity < 1
        && GraphicsInfo.api !== GraphicsInfo.Software

    // soft in the grid, deeper while lifted; none on the real desktop; none
    // under a see-through window, where it would show through
    SoftShadow {
        area: Qt.rect(0, thumb.lifted ? 6 : 3, thumb.width, thumb.height)
        corner: 4
        blur: thumb.lifted ? 24 : 12
        strength: thumb.lifted ? 0.6 : 0.45
        holeArea: thumb.seeThrough ? Qt.rect(0, 0, thumb.width, thumb.height) : Qt.rect(0, 0, 0, 0)
        opacity: thumb.progress * thumb.revealMix
        Behavior on blur { NumberAnimation { duration: 150 } }
    }

    // no frame yet (or none to be had): a plain card
    Rectangle {
        id: cardFace
        anchors.fill: parent
        color: thumb.grid.cardColor
        visible: !thumb.revealing && frame.status !== Image.Ready
    }

    Image {
        id: frame
        anchors.fill: parent
        source: thumb.grid.thumbs[thumb.key] ?? ""
        smooth: true
        mipmap: true
        cache: false
        visible: !thumb.revealing && !thumb.seeThrough
        onStatusChanged: {
            if (status === Image.Ready) {
                thumb.startReveal();
            }
        }
    }

    // the frame of a see-through window (gui/shaders/seethrough.frag)
    ShaderEffect {
        anchors.fill: parent
        visible: thumb.seeThrough && !thumb.revealing && frame.status === Image.Ready
        readonly property var source: frame
        readonly property real windowOpacity: thumb.windowOpacity
        fragmentShader: "seethrough.frag.qsb"
    }

    // the first frame coming in (gui/shaders/reveal.frag)
    ShaderEffect {
        id: revealEffect
        anchors.fill: parent
        visible: thumb.revealing && thumb.revealMix > 0
        readonly property size size: Qt.size(width, height)
        readonly property real reveal: thumb.revealMix
        // the dither's dot, as the gloss's
        readonly property real pixel: 4
        readonly property real hasFrame: frame.status === Image.Ready ? 1 : 0
        readonly property color card: cardFace.color
        readonly property var source: frame
        readonly property real windowOpacity: thumb.seeThrough ? thumb.windowOpacity : 1
        fragmentShader: "reveal.frag.qsb"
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
        color: Qt.alpha(thumb.grid.captionColor, 0.92)

        Text {
            id: caption
            anchors.centerIn: parent
            width: parent.width - 16
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: thumb.modelData.title
            color: thumb.grid.textColor
            font.pixelSize: 12
        }
    }

}
