// gui/qml/Tile.qml: one workspace's tile: its windows in miniature (stacks
// spread out as core/spread placed them), sliding between their real place
// and their slot as the zoom runs, the clicks on it, the drags that start
// or end on it, and the hover: a 3D tilt toward the pointer with a lift, a
// deeper shadow and a dithered gloss. gui/qml/CONTRACT.md
pragma ComponentBehavior: Bound

import QtQuick

Item {
    id: tile

    required property int index
    required property var grid
    // the open/close animation, 0..1 (Main.qml)
    required property real progress
    // a slide (Main's pan) shows every tile at full size, not just the current
    required property bool sliding
    required property real screenWidth
    required property real screenHeight
    required property real tileRadius
    required property color focusColor
    required property bool atRest
    // Main.qml's drag state, see there
    required property real dragConId
    required property int dragSource
    required property int tileDragSource
    required property int dropIndex
    required property bool canDrop
    required property bool canDropTile
    required property real heldConId
    required property bool layoutAnimating
    required property int layoutDuration
    required property var landings
    required property real clickSlop
    // the pointer, in scene coordinates, and whether it's over the grid at
    // all (Main.qml's one hover for everything)
    required property point pointer
    required property bool pointerIn

    signal windowDragStarted(real conId, bool movable, size size, point scenePos)
    signal dragMoved(point scenePos)
    signal windowDragEnded
    signal tileDragStarted(point scenePos)
    signal tileDragEnded

    readonly property var modelData: grid.tiles[index]
        ?? ({ x: 0, y: 0, w: 0, h: 0, delay: 0, windows: [], stacks: [] })
    readonly property bool current: index === grid.focusIndex
    // drawn whole from the zoom's start: the current tile, and every one
    // during a slide
    readonly property bool whole: current || sliding
    // windows slide between where they really are and their slot, and stacks
    // fan out of their pile, as the grid opens; back as it closes
    readonly property real t: progress
    // 0..1: this tile's share of the open, later the farther it is from the
    // current workspace, so the others ripple in outward from it
    readonly property real reveal: Math.max(0, Math.min(1, (progress - modelData.delay) / 0.55))
    readonly property bool selected: dropTarget || index === grid.selectedIndex
    readonly property bool dropTarget: dropIndex === index && (canDrop || canDropTile)
    // while a window is dragged out of or over this tile: core/spread's
    // layout with the window moved (gui/bridge dragLayout)
    readonly property var dragView: dragSource >= 0 && (index === dragSource || index === dropIndex)
        ? grid.dragLayout(index, dragConId, dropIndex) : null
    // where the dragged window would land here, if it may
    readonly property var placeholder: dragView && index === dropIndex && canDrop
        ? dragView.placeholder ?? null : null
    readonly property Item windowLayer: thumbLayer
    // the pointer in this tile's coordinates, and is it over this tile
    readonly property point pointerLocal: mapFromItem(null, pointer.x, pointer.y)
    readonly property bool pointerHere: pointerIn && pointerLocal.x >= 0 && pointerLocal.x < width
        && pointerLocal.y >= 0 && pointerLocal.y < height
    // the window under the pointer, -1 for none: one hover for the tile,
    // the same lookup a click uses
    readonly property real hoverConId: {
        if (!pointerHere) {
            return -1;
        }
        const item = windowAt(pointerLocal);
        return item ? item.modelData.conId : -1;
    }
    // nothing lifts or tilts while something is being dragged
    readonly property bool calm: atRest && dragSource < 0 && tileDragSource < 0

    // tiles tilt at most this much toward the pointer, in degrees
    readonly property real maxTiltAngle: 7
    // the pointer over this tile, -1..1 across each axis, eased so the tilt
    // follows smoothly
    property real pointerX: pointerHere ? pointerLocal.x / width * 2 - 1 : 0
    property real pointerY: pointerHere ? pointerLocal.y / height * 2 - 1 : 0
    Behavior on pointerX { NumberAnimation { duration: 140; easing.type: Easing.OutQuad } }
    Behavior on pointerY { NumberAnimation { duration: 140; easing.type: Easing.OutQuad } }
    // 1 = tilted toward the pointer and lifted, 0 = flat
    property real tilt: pointerHere && calm ? 1 : 0
    Behavior on tilt { NumberAnimation { duration: 250; easing.type: Easing.OutCubic } }

    x: modelData.x
    y: modelData.y
    width: modelData.w
    height: modelData.h
    z: tilt > 0 ? 2 : current ? 1 : 0

    // overshoots a little before settling, for the tiles popping in
    function easeOutBack(x) {
        const c1 = 1.70158;
        return 1 + (c1 + 1) * Math.pow(x - 1, 3) + c1 * Math.pow(x - 1, 2);
    }

    function lerp(from, to, t) {
        return from + (to - from) * t;
    }

    function windowItems() {
        const items = [];
        for (let i = 0; i < thumbRepeater.count; ++i) {
            const item = thumbRepeater.itemAt(i) as WindowThumb;
            if (item) {
                items.push(item);
            }
        }
        return items;
    }

    // the window under pos (tile coordinates), topmost first, its icon
    // included; null over empty space
    function windowAt(pos) {
        let best = null;
        for (const item of windowItems()) {
            if (item.opacity <= 0) {
                continue;
            }
            const p = item.mapFromItem(tile, pos.x, pos.y);
            const inWindow = p.x >= 0 && p.x <= item.width && p.y >= 0 && p.y <= item.height;
            const inIcon = p.y > item.height && p.y <= item.height + grid.iconSize / 2
                && Math.abs(p.x - item.width / 2) <= grid.iconSize / 2;
            if ((inWindow || inIcon) && (best === null || item.modelData.order > best.modelData.order)) {
                best = item;
            }
        }
        return best;
    }

    // a click at pos (tile coordinates): focus the window there, or go here
    function activateAt(pos) {
        const item = windowAt(pos);
        if (item) {
            grid.focusWindow(index, item.modelData.conId);
        } else {
            grid.switchTo(index);
        }
    }

    // each window's rect on screen into rects, by conId
    function rememberWindows(rects) {
        for (const item of windowItems()) {
            const a = item.mapToItem(null, 0, 0);
            const b = item.mapToItem(null, item.width, item.height);
            rects[String(item.modelData.conId)] = Qt.rect(a.x, a.y, b.x - a.x, b.y - a.y);
        }
    }

    // the same, as drawn in copy (a shrunken picture of thumbLayer)
    function rememberWindowsIn(rects, copy) {
        const sx = copy.width / thumbLayer.width;
        const sy = copy.height / thumbLayer.height;
        for (const item of windowItems()) {
            const a = copy.mapToItem(null, item.x * sx, item.y * sy);
            const b = copy.mapToItem(null, (item.x + item.width) * sx, (item.y + item.height) * sy);
            rects[String(item.modelData.conId)] = Qt.rect(a.x, a.y, b.x - a.x, b.y - a.y);
        }
    }

    // the windows with a landing glide back from it (a drop let go at home)
    function landAll() {
        for (const item of windowItems()) {
            item.land();
        }
    }

    // the tile's face. Hovered, it tilts toward the pointer in 3D and lifts;
    // as the grid opens, the other tiles pop in. The turn, lift and pop sit
    // on this wrapper, not on the layered card: the shadow has to stay
    // outside the card's layer, which would cut it off square
    Item {
        id: lift
        anchors.fill: parent
        anchors.margins: -card.rim
        opacity: tile.whole ? 1 : Math.min(1, tile.reveal * 1.6)
        transform: [
            Rotation {
                origin.x: lift.width / 2
                origin.y: lift.height / 2
                axis { x: 0; y: 1; z: 0 }
                angle: tile.pointerX * tile.maxTiltAngle * tile.tilt
            },
            Rotation {
                origin.x: lift.width / 2
                origin.y: lift.height / 2
                axis { x: 1; y: 0; z: 0 }
                angle: -tile.pointerY * tile.maxTiltAngle * tile.tilt
            },
            Scale {
                readonly property real pop: tile.whole ? 1 : 0.8 + 0.2 * tile.easeOutBack(tile.reveal)
                origin.x: lift.width / 2
                origin.y: lift.height / 2
                xScale: pop * (1 + 0.035 * tile.tilt)
                yScale: xScale
            }
        ]

        // the deeper shadow under the lifted card
        SoftShadow {
            area: Qt.rect(card.rim, card.rim + 8, lift.width - 2 * card.rim, lift.height - 2 * card.rim)
            corner: tile.tileRadius
            blur: 32
            strength: 0.5
            opacity: tile.tilt
        }

        Item {
            id: card
            // a clear rim around the face: while tilted the card is drawn
            // from a smoothed copy, and the rim lets its slanted edges blend
            // in instead of stair-stepping
            readonly property real rim: 2
            anchors.fill: parent
            layer.enabled: tile.tilt > 0.001
            layer.smooth: true

            Item {
                id: face
                anchors.fill: parent
                anchors.margins: card.rim
                clip: true

                // tints the shared background so each workspace reads as a tile
                Rectangle {
                    anchors.fill: parent
                    radius: tile.tileRadius
                    color: Qt.rgba(0, 0, 0, 0.35)
                    opacity: tile.progress
                }

                Item {
                    id: thumbLayer
                    anchors.fill: parent

                    readonly property real screenScaleX: width / tile.screenWidth
                    readonly property real screenScaleY: height / tile.screenHeight

                    // a faint outline around each spread-out stack, so it's clear
                    // those windows were piled up
                    Repeater {
                        model: tile.dragView ? tile.dragView.stacks : tile.modelData.stacks

                        Rectangle {
                            required property var modelData
                            readonly property real margin: 4
                            x: modelData.x - margin
                            y: modelData.y - margin
                            width: modelData.w + 2 * margin
                            height: modelData.h + 2 * margin
                            radius: tile.tileRadius
                            color: Qt.alpha(tile.grid.textColor, 0.04)
                            border.width: 1
                            border.color: Qt.alpha(tile.grid.textColor, 0.16)
                            opacity: tile.t
                        }
                    }

                    // the slot the dragged window would drop into
                    Rectangle {
                        readonly property var rect: tile.placeholder
                        visible: opacity > 0
                        opacity: rect ? 1 : 0
                        x: rect ? rect.x : x
                        y: rect ? rect.y : y
                        width: rect ? rect.w : width
                        height: rect ? rect.h : height
                        radius: 4
                        color: Qt.alpha(tile.focusColor, 0.15)
                        border.width: 2
                        border.color: tile.focusColor
                        Behavior on opacity { NumberAnimation { duration: tile.layoutDuration } }
                        Behavior on x { enabled: tile.layoutAnimating; NumberAnimation { duration: tile.layoutDuration; easing.type: Easing.OutCubic } }
                        Behavior on y { enabled: tile.layoutAnimating; NumberAnimation { duration: tile.layoutDuration; easing.type: Easing.OutCubic } }
                        Behavior on width { enabled: tile.layoutAnimating; NumberAnimation { duration: tile.layoutDuration; easing.type: Easing.OutCubic } }
                        Behavior on height { enabled: tile.layoutAnimating; NumberAnimation { duration: tile.layoutDuration; easing.type: Easing.OutCubic } }
                    }

                    Repeater {
                        id: thumbRepeater
                        model: tile.modelData.windows

                        WindowThumb {
                            id: thumb

                            grid: tile.grid
                            progress: tile.progress
                            home: thumbLayer
                            landings: tile.landings
                            layoutAnimating: tile.layoutAnimating
                            layoutDuration: tile.layoutDuration
                        canLift: tile.calm
                        // conId comes from C++ as a 64-bit value: compared as numbers
                        hovered: tile.hoverConId === Number(modelData.conId)
                        captionRoom: thumbLayer.width - 2 * tile.grid.padding
                            // where it goes: its slot, moved by a drag through here
                            readonly property var slot: tile.dragView
                                ? tile.dragView.slots[key] ?? modelData.slot : modelData.slot
                            readonly property bool dragged: tile.dragSource === tile.index
                                && modelData.conId === tile.dragConId

                            baseX: tile.lerp(modelData.screen.x * thumbLayer.screenScaleX, slot.x, tile.t)
                            baseY: tile.lerp(modelData.screen.y * thumbLayer.screenScaleY, slot.y, tile.t)
                            baseWidth: tile.lerp(modelData.screen.w * thumbLayer.screenScaleX, slot.w, tile.t)
                            baseHeight: tile.lerp(modelData.screen.h * thumbLayer.screenScaleY, slot.h, tile.t)
                            // floating above tiled, as sway draws them
                            // the hovered one comes to the front
                        z: hovered ? 100000 : modelData.order
                            // a background tab isn't on the real desktop, so it
                            // only fades in for the grid; the dragged one is drawn
                            // by Main's proxy while it's out, faint over its home
                            opacity: (modelData.visible ? 1 : tile.t)
                                * (modelData.conId === tile.heldConId ? 0
                                   : !dragged ? 1 : tile.dropIndex === tile.index ? 0.3 : 0)

                            DragHandler {
                                target: null
                                enabled: tile.atRest
                                onActiveChanged: {
                                    if (active) {
                                        tile.windowDragStarted(thumb.modelData.conId, thumb.modelData.movable,
                                                               Qt.size(thumb.width, thumb.height), centroid.scenePosition);
                                    } else {
                                        tile.windowDragEnded();
                                    }
                                }
                                onCentroidChanged: if (active) tile.dragMoved(centroid.scenePosition)
                            }
                        }
                    }
                }

                // dims the tile whose windows are being carried off
                Rectangle {
                    anchors.fill: parent
                    radius: tile.tileRadius
                    color: Qt.rgba(0, 0, 0, 0.45)
                    opacity: tile.tileDragSource === tile.index ? 1 : 0
                    visible: opacity > 0
                    Behavior on opacity { NumberAnimation { duration: tile.layoutDuration } }
                }

                // thin outline: faint on every tile, accented on the current one,
                // focus-coloured when selected or about to take a drop
                Rectangle {
                    anchors.fill: parent
                    radius: tile.tileRadius
                    visible: tile.grid.shown
                    opacity: tile.progress
                    color: tile.selected ? Qt.alpha(tile.focusColor, 0.12) : "transparent"
                    border.width: tile.selected || tile.current ? 2 : 1
                    border.color: tile.selected ? tile.focusColor
                        : tile.current ? Qt.alpha(tile.focusColor, 0.7)
                        : Qt.alpha(tile.grid.textColor, 0.12)
                    Behavior on color { ColorAnimation { duration: 100 } }
                    Behavior on border.color { ColorAnimation { duration: 100 } }
                }

                // a glossy highlight under the pointer, dithered like an old
                // game: a few flat levels blended by a chunky ordered-dither
                // pattern, in the tile's rounded shape (face's clip is square)
                ShaderEffect {
                    id: gloss
                    anchors.fill: parent
                    opacity: tile.tilt
                    visible: opacity > 0
                    readonly property size size: Qt.size(width, height)
                    // the spot on the tilted card under the cursor: the raw
                    // pointer (not the eased one the tilt follows) mapped back
                    // through the card's turn. While the pointer is away it stays
                    // where it was last, so the light fades out in place
                    property point center: Qt.point(width / 2, height / 2)
                    function follow() {
                        if (tile.pointerHere) {
                            const p = tile.pointerLocal;
                            gloss.center = gloss.mapFromItem(tile, p.x, p.y);
                        }
                    }
                    Connections {
                        target: tile
                        function onPointerLocalChanged() { gloss.follow(); }
                        function onPointerHereChanged() { gloss.follow(); }
                        function onTiltChanged() { gloss.follow(); }
                    }
                    readonly property real reach: width * 0.4
                    readonly property real corner: tile.tileRadius
                    readonly property real strength: 0.3
                    readonly property real levels: 2
                    readonly property real pixel: 2
                    fragmentShader: "gloss.frag.qsb"
                }
            }
        }
    }


    // dragging the tile by its empty space carries all its windows to another
    // workspace; a drag that starts on a window is the window's own
    DragHandler {
        target: null
        enabled: tile.atRest && tile.dragSource < 0
        // a press that began on a window: if the window's own drag didn't
        // start, a release near the press still clicks that window
        property point pressPos
        property point lastPos
        property bool onWindow: false
        onActiveChanged: {
            if (active) {
                pressPos = centroid.pressPosition;
                lastPos = centroid.position;
                onWindow = tile.windowAt(pressPos) !== null;
                if (!onWindow) {
                    tile.tileDragStarted(centroid.scenePosition);
                }
            } else if (tile.tileDragSource === tile.index) {
                tile.tileDragEnded();
            } else if (onWindow && tile.dragSource < 0
                       && Math.hypot(lastPos.x - pressPos.x, lastPos.y - pressPos.y) < tile.clickSlop) {
                tile.activateAt(pressPos);
            }
        }
        onCentroidChanged: {
            if (active) {
                lastPos = centroid.position;
                if (tile.tileDragSource === tile.index) {
                    tile.dragMoved(centroid.scenePosition);
                }
            }
        }
    }

    // a click on a window focuses it; anywhere else in the tile goes there
    TapHandler {
        onTapped: eventPoint => tile.activateAt(eventPoint.position)
    }
}
