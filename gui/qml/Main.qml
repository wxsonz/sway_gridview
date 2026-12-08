// gui/qml/Main.qml: the grid on one output: the background, the zoom from
// the current workspace to the grid and back, the keys, and dragging a
// window or a whole tile to another workspace. Ported from kde_simplegrid's
// ScreenView.qml. gui/qml/CONTRACT.md
pragma ComponentBehavior: Bound

import QtQuick

FocusScope {
    id: root

    required property var grid

    focus: true

    readonly property real screenWidth: grid.screenWidth
    readonly property real screenHeight: grid.screenHeight
    readonly property var focusTile: grid.focusIndex >= 0 && grid.focusIndex < grid.tiles.length
        ? grid.tiles[grid.focusIndex] : ({ x: 0, y: 0, w: screenWidth, h: screenHeight })
    readonly property real tileRadius: 10
    readonly property color focusColor: grid.accentColor

    // 0 = the current workspace fills the screen with its windows where they
    // really are, 1 = the grid with every workspace's stacks spread out
    property real progress: grid.shown ? 1 : 0
    Behavior on progress {
        enabled: root.grid.animationMs > 0
        NumberAnimation { duration: root.grid.animationMs; easing.type: Easing.InOutCubic }
    }

    // camera zoom: at progress 0 the focused tile exactly fills the screen, at
    // 1 the grid is at rest; the scale moves geometrically so the speed looks even
    readonly property real fullScaleX: screenWidth / focusTile.w
    readonly property real fullScaleY: screenHeight / focusTile.h
    readonly property real zoomScaleX: Math.pow(fullScaleX, 1 - progress)
    readonly property real zoomScaleY: Math.pow(fullScaleY, 1 - progress)
    readonly property real zoomFractionX: fullScaleX > 1 ? (fullScaleX - zoomScaleX) / (fullScaleX - 1) : 1
    readonly property real zoomFractionY: fullScaleY > 1 ? (fullScaleY - zoomScaleY) / (fullScaleY - 1) : 1

    // the slide's camera (bridge B17), in tile coordinates: per axis a lead
    // spring goes toward camTarget and the camera's spring follows the lead,
    // both critically damped. Two in a row ease in and out (one alone jumps
    // to full speed in a few ms); a new target mid-way keeps the speeds they
    // have, so presses chain and turn. springOmega puts a desktop's width
    // within 1.5 screen px at animationMs (the 13.74 solves
    // (1 + x + x^2/2 + x^3/6) e^-x = 1.5 / 2560)
    readonly property real springOmega: 13.74 / Math.max(0.001, grid.animationMs / 1000)
    // no faster than one press goes: from rest a step d peaks at 0.224 w d.
    // Without it a run of presses (wasd spam) piled up speed, as the pull
    // grows with the distance left and a turn keeps the speed it had
    readonly property real camMaxVelX: springOmega * focusTile.w * 1.1 * 0.224
    readonly property real camMaxVelY: springOmega * focusTile.h * 1.1 * 0.224
    property real leadPosX: 0
    property real leadPosY: 0
    property real leadVelX: 0
    property real leadVelY: 0
    property real camPosX: 0
    property real camPosY: 0
    property real camVelX: 0
    property real camVelY: 0
    property point camTarget
    readonly property real camX: grid.sliding ? camPosX : focusTile.x
    readonly property real camY: grid.sliding ? camPosY : focusTile.y

    // x'' = -w^2 (x - target) - 2 w x', solved exactly over dt: [x, v]
    function springStep(x, v, target, dt) {
        const w = springOmega;
        const e = Math.exp(-w * dt);
        const c1 = x - target;
        const c2 = v + w * c1;
        return [target + (c1 + c2 * dt) * e, (c2 - w * (c1 + c2 * dt)) * e];
    }

    // a spring step [x, v] from x0 held to the speed limit vMax
    function capStep(x0, step, vMax, dt) {
        const limit = vMax * dt;
        return [x0 + Math.max(-limit, Math.min(limit, step[0] - x0)),
            Math.max(-vMax, Math.min(vMax, step[1]))];
    }

    FrameAnimation {
        id: spring
        onTriggered: {
            // in steps of 2 ms or less, as the camera chases where the lead
            // is along the way, not where it ends the frame
            const n = Math.max(1, Math.ceil(frameTime / 0.002));
            const dt = frameTime / n;
            let lx = [root.leadPosX, root.leadVelX];
            let ly = [root.leadPosY, root.leadVelY];
            let ax = [root.camPosX, root.camVelX];
            let ay = [root.camPosY, root.camVelY];
            for (let i = 0; i < n; i++) {
                lx = root.springStep(lx[0], lx[1], root.camTarget.x, dt);
                ly = root.springStep(ly[0], ly[1], root.camTarget.y, dt);
                ax = root.capStep(ax[0], root.springStep(ax[0], ax[1], lx[0], dt), root.camMaxVelX, dt);
                ay = root.capStep(ay[0], root.springStep(ay[0], ay[1], ly[0], dt), root.camMaxVelY, dt);
            }
            root.leadPosX = lx[0];
            root.leadVelX = lx[1];
            root.leadPosY = ly[0];
            root.leadVelY = ly[1];
            root.camPosX = ax[0];
            root.camVelX = ax[1];
            root.camPosY = ay[0];
            root.camVelY = ay[1];
            // there: within 1.5 screen px, and slow, then exactly there
            const near = Math.abs(ax[0] - root.camTarget.x) * root.fullScaleX < 1.5
                && Math.abs(ay[0] - root.camTarget.y) * root.fullScaleY < 1.5
                && Math.abs(ax[1]) * root.fullScaleX < 60 && Math.abs(ay[1]) * root.fullScaleY < 60;
            if (near) {
                root.camPosX = root.camTarget.x;
                root.camPosY = root.camTarget.y;
                stop();
                root.grid.slideDone();
            }
        }
    }

    Connections {
        target: root.grid
        function onSlideChanged() {
            const to = root.grid.tiles[root.grid.slideTo];
            if (!root.grid.sliding || !to) {
                spring.stop();
                return;
            }
            // the start, from rest on the old tile; a turn keeps its speed
            if (!spring.running) {
                const from = root.grid.tiles[root.grid.slideFrom] ?? root.focusTile;
                root.camPosX = root.leadPosX = from.x;
                root.camPosY = root.leadPosY = from.y;
                root.camVelX = root.leadVelX = 0;
                root.camVelY = root.leadVelY = 0;
            }
            root.camTarget = Qt.point(to.x, to.y);
            spring.start();
        }
    }

    // drags happen only with the grid at rest, where the zoom is the identity
    readonly property bool atRest: grid.shown && progress >= 1

    // the window being dragged to another tile: dragProxy draws it under the
    // pointer. Positions are in the window's (scene) coordinates
    property real dragConId: -1
    property int dragSource: -1
    property bool dragMovable: false
    property size dragSize
    property point dragPosition
    // where the drag started; let go near it, on its own tile, it's a click
    property point dragStart
    readonly property real clickSlop: 32
    readonly property bool dragging: dragSource >= 0
    // the tile whose windows are being carried off by its empty space
    property int tileDragSource: -1
    readonly property bool tileDragging: tileDragSource >= 0
    // the tile under the pointer while dragging either
    readonly property int dropIndex: dragging || tileDragging ? tileAt(dragPosition) : -1
    readonly property bool canDrop: dragging && dragMovable && dropIndex >= 0 && dropIndex !== dragSource
    readonly property bool canDropTile: tileDragging && dropIndex >= 0 && dropIndex !== tileDragSource
        && root.movableCount(tileDragSource) > 0
    // a dropped window stays hidden until sway's new layout arrives
    property real heldConId: -1
    // window positions animate only around a drag, so they never lag the zoom
    property bool layoutAnimating: false
    readonly property int layoutDuration: Math.max(1, Math.round(grid.animationMs * 0.8))
    // where windows were on screen just before a move: { "<conId>": rect };
    // their new items glide from there (Tile takes them)
    property var landings: ({})
    // the pointer over the grid, in scene coordinates (pointerArea); one
    // hover for everything, as hover handlers nested in the tiles lost it
    property point pointer: Qt.point(-1, -1)
    property bool pointerIn: false
    // the tile the pointer is over; entering one selects it
    readonly property int hoverIndex: pointerIn ? tileAt(pointer) : -1
    onHoverIndexChanged: if (hoverIndex >= 0 && grid.shown) grid.selectedIndex = hoverIndex

    Timer {
        id: settleTimer
        interval: root.layoutDuration + 50
        onTriggered: {
            root.layoutAnimating = false;
            root.landings = {};
        }
    }

    Connections {
        target: root.grid
        function onLayoutChanged() {
            root.heldConId = -1;
            settleTimer.restart();
        }
        function onShownChanged() {
            root.cancelDrags();
        }
    }

    function nearDragStart() {
        return Math.hypot(dragPosition.x - dragStart.x, dragPosition.y - dragStart.y) < clickSlop;
    }

    function tileAt(p) {
        const local = gridLayer.mapFromItem(null, p.x, p.y);
        const tiles = grid.tiles;
        for (let i = 0; i < tiles.length; ++i) {
            const t = tiles[i];
            if (local.x >= t.x && local.x < t.x + t.w && local.y >= t.y && local.y < t.y + t.h) {
                return i;
            }
        }
        return -1;
    }

    function movableCount(index) {
        const tile = grid.tiles[index];
        return tile ? tile.windows.filter(w => w.movable).length : 0;
    }

    // every window shown now, by where it is on screen: the glide's start
    function rememberAll() {
        const rects = {};
        for (let i = 0; i < tileRepeater.count; ++i) {
            const tile = tileRepeater.itemAt(i) as Tile;
            if (tile) {
                tile.rememberWindows(rects);
            }
        }
        return rects;
    }

    function startDrag(conId, index, movable, size, scenePos) {
        settleTimer.stop();
        layoutAnimating = true;
        dragConId = conId;
        dragMovable = movable;
        dragSize = size;
        dragPosition = scenePos;
        dragStart = scenePos;
        dragSource = index;
    }

    function endDrag() {
        const source = dragSource;
        const conId = dragConId;
        const target = canDrop ? dropIndex : -1;
        // a click that wobbled just past the drag threshold
        const click = (target < 0 || target === source) && nearDragStart();
        const rects = rememberAll();
        const at = dragProxy.mapToItem(null, 0, 0);
        rects[String(conId)] = Qt.rect(at.x, at.y, dragProxy.width, dragProxy.height);
        dragSource = -1;
        dragConId = -1;
        if (click) {
            grid.focusWindow(source, conId);
            return;
        }
        landings = rects;
        if (target >= 0) {
            heldConId = conId;
            grid.moveWindow(conId, target);
        } else {
            // back home: its item is still there, so it glides back now
            const tile = tileRepeater.itemAt(source) as Tile;
            if (tile) {
                tile.landAll();
            }
        }
        settleTimer.restart();
    }

    function startTileDrag(index, scenePos) {
        if (dragging) {
            return;
        }
        settleTimer.stop();
        layoutAnimating = true;
        dragPosition = scenePos;
        dragStart = scenePos;
        tileDragSource = index;
    }

    function endTileDrag() {
        const source = tileDragSource;
        if (source < 0) {
            return;
        }
        const target = canDropTile ? dropIndex : -1;
        if (target < 0 && nearDragStart()) {
            // a click that wobbled just past the drag threshold
            tileDragSource = -1;
            grid.switchTo(source);
            return;
        }
        if (target >= 0) {
            // each window glides from where it is in the shrunken copy
            const rects = rememberAll();
            const tile = tileRepeater.itemAt(source) as Tile;
            if (tile) {
                tile.rememberWindowsIn(rects, tileDragProxy);
            }
            landings = rects;
            grid.moveTile(source, target);
        }
        tileDragSource = -1;
        settleTimer.restart();
    }

    function cancelDrags() {
        dragSource = -1;
        dragConId = -1;
        tileDragSource = -1;
        heldConId = -1;
    }

    Timer {
        id: digitTimer
        interval: 1500
        onTriggered: root.grid.forgetDigit()
    }

    Keys.onPressed: event => {
        if (event.key === Qt.Key_Escape) {
            grid.close();
        } else if (event.key === Qt.Key_Left) {
            grid.step(-1, 0);
        } else if (event.key === Qt.Key_Right) {
            grid.step(1, 0);
        } else if (event.key === Qt.Key_Up) {
            grid.step(0, -1);
        } else if (event.key === Qt.Key_Down) {
            grid.step(0, 1);
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) {
            grid.activateSelected();
        } else if (event.key >= Qt.Key_1 && event.key <= Qt.Key_9) {
            // two digits, row then column: 11 is the top-left tile, 23 row 2 column 3
            if (grid.digit(event.key - Qt.Key_0)) {
                digitTimer.restart();
            } else {
                digitTimer.stop();
            }
        } else {
            return;
        }
        event.accepted = true;
    }

    // the whole output, in its own coordinates; this surface is only the part
    // bars leave free, so the output starts up-left of it
    Item {
        id: screen
        x: -root.grid.areaX
        y: -root.grid.areaY
        width: root.screenWidth
        height: root.screenHeight
        // a slide takes no clicks (bridge B17)
        enabled: !root.grid.sliding

        // the output's background, as swaybg draws it, once behind every tile
        Rectangle {
            anchors.fill: parent
            color: root.grid.bgColor

            Image {
                anchors.fill: parent
                source: root.grid.bgImage
                visible: root.grid.bgImage.toString() !== ""
                sourceSize: Qt.size(root.screenWidth, root.screenHeight)
                // swaybg's modes: 1 fill, 2 fit, 3 stretch, 4 center, 5 tile
                fillMode: [Image.Stretch, Image.PreserveAspectCrop, Image.PreserveAspectFit,
                           Image.Stretch, Image.Pad, Image.Tile][root.grid.bgMode] ?? Image.Stretch
                // decoded before the first frame, so it never pops in mid-zoom
                asynchronous: false
                smooth: true
            }

            TapHandler {
                onTapped: root.grid.close()
            }
        }

        Item {
            id: gridLayer
            anchors.fill: parent
            // moves the focused tile from (0, 0, screen) to its place as the
            // zoom goes 0 -> 1
            transform: [
                Scale {
                    xScale: root.zoomScaleX
                    yScale: root.zoomScaleY
                },
                Translate {
                    x: (root.zoomFractionX - root.zoomScaleX) * root.camX
                    y: (root.zoomFractionY - root.zoomScaleY) * root.camY
                }
            ]

            // one item per tile for the whole session: a new layout after a
            // move changes what's inside, not the tiles themselves
            Repeater {
                id: tileRepeater
                model: root.grid.count

                Tile {
                    grid: root.grid
                    progress: root.progress
                    sliding: root.grid.sliding
                    screenWidth: root.screenWidth
                    screenHeight: root.screenHeight
                    tileRadius: root.tileRadius
                    focusColor: root.focusColor
                    atRest: root.atRest
                    dragConId: root.dragConId
                    dragSource: root.dragSource
                    tileDragSource: root.tileDragSource
                    dropIndex: root.dropIndex
                    canDrop: root.canDrop
                    canDropTile: root.canDropTile
                    heldConId: root.heldConId
                    layoutAnimating: root.layoutAnimating
                    layoutDuration: root.layoutDuration
                    landings: root.landings
                    clickSlop: root.clickSlop
                    pointer: root.pointer
                    pointerIn: root.pointerIn
                    onWindowDragStarted: (conId, movable, size, scenePos) => root.startDrag(conId, index, movable, size, scenePos)
                    onDragMoved: scenePos => root.dragPosition = scenePos
                    onWindowDragEnded: root.endDrag()
                    onTileDragStarted: scenePos => root.startTileDrag(index, scenePos)
                    onTileDragEnded: root.endTileDrag()
                }
            }
        }
    }

    // the dragged window under the pointer, at the size it would have once
    // dropped there; smaller over empty space, a little bigger over its home
    Loader {
        id: dragProxy
        active: root.dragging
        z: 100
        readonly property var placeholder: {
            if (!root.canDrop) {
                return null;
            }
            const tile = tileRepeater.itemAt(root.dropIndex) as Tile;
            return tile ? tile.placeholder : null;
        }
        readonly property size targetSize: {
            if (placeholder) {
                return Qt.size(placeholder.w, placeholder.h);
            }
            if (root.dropIndex >= 0 && root.dropIndex === root.dragSource) {
                return Qt.size(root.dragSize.width * 1.06, root.dragSize.height * 1.06);
            }
            return Qt.size(root.dragSize.width * 0.6, root.dragSize.height * 0.6);
        }
        x: root.dragPosition.x - width / 2
        y: root.dragPosition.y - height / 2
        opacity: root.canDrop || root.dropIndex === root.dragSource ? 0.95 : 0.75
        // starts at the thumbnail's own size, then eases toward targetSize
        property bool animateSize: false
        onActiveChanged: {
            animateSize = false;
            if (active) {
                width = root.dragSize.width;
                height = root.dragSize.height;
                Qt.callLater(() => {
                    animateSize = true;
                    width = Qt.binding(() => targetSize.width);
                    height = Qt.binding(() => targetSize.height);
                });
            }
        }
        Behavior on width { enabled: dragProxy.animateSize; NumberAnimation { duration: root.layoutDuration; easing.type: Easing.OutCubic } }
        Behavior on height { enabled: dragProxy.animateSize; NumberAnimation { duration: root.layoutDuration; easing.type: Easing.OutCubic } }
        Behavior on opacity { NumberAnimation { duration: root.layoutDuration } }
        sourceComponent: Image {
            source: root.grid.thumbs[String(root.dragConId)] ?? ""
            smooth: true
            mipmap: true
        }
    }

    // a live, shrunken copy of the tile being dragged
    Loader {
        id: tileDragProxy
        active: root.tileDragging
        z: 100
        readonly property var sourceTile: root.tileDragging ? root.grid.tiles[root.tileDragSource] : null
        readonly property real sizeFactor: root.canDropTile ? 0.55 : 0.45
        width: (sourceTile ? sourceTile.w : 0) * sizeFactor
        height: (sourceTile ? sourceTile.h : 0) * sizeFactor
        x: root.dragPosition.x - width / 2
        y: root.dragPosition.y - height / 2
        opacity: root.canDropTile ? 0.95 : 0.8
        Behavior on width { NumberAnimation { duration: root.layoutDuration; easing.type: Easing.OutCubic } }
        Behavior on height { NumberAnimation { duration: root.layoutDuration; easing.type: Easing.OutCubic } }
        Behavior on opacity { NumberAnimation { duration: root.layoutDuration } }
        sourceComponent: Item {
            Rectangle {
                anchors.fill: parent
                radius: root.tileRadius
                color: Qt.rgba(0, 0, 0, 0.5)
                border.width: 2
                border.color: root.canDropTile ? root.focusColor : Qt.alpha(root.grid.textColor, 0.25)
                Behavior on border.color { ColorAnimation { duration: 100 } }
            }

            ShaderEffectSource {
                anchors.fill: parent
                sourceItem: {
                    const tile = tileRepeater.itemAt(root.tileDragSource) as Tile;
                    return tile ? tile.windowLayer : null;
                }
                live: true
                smooth: true
                mipmap: true
            }
        }
    }

    // on top of everything, it only watches: no buttons, so clicks and drags
    // reach the tiles under it
    MouseArea {
        anchors.fill: parent
        z: 1000
        hoverEnabled: true
        acceptedButtons: Qt.NoButton
        onPositionChanged: mouse => root.pointer = Qt.point(mouse.x, mouse.y)
        onContainsMouseChanged: root.pointerIn = containsMouse
    }
}
