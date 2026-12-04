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
    readonly property color focusColor: "#3daee9"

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
                    x: (root.zoomFractionX - root.zoomScaleX) * root.focusTile.x
                    y: (root.zoomFractionY - root.zoomScaleY) * root.focusTile.y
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
                border.color: root.canDropTile ? root.focusColor : Qt.rgba(1, 1, 1, 0.25)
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
