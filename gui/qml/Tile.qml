// gui/qml/Tile.qml: one workspace's tile: its windows in miniature (stacks
// spread out as core/spread placed them), sliding between their real place
// and their slot as the zoom runs, and the clicks on it.
// gui/qml/CONTRACT.md
pragma ComponentBehavior: Bound

import QtQuick

Item {
    id: tile

    required property var modelData
    required property int index
    required property var grid
    // the open/close animation, 0..1 (Main.qml)
    required property real progress
    required property real screenWidth
    required property real screenHeight

    readonly property real tileRadius: 10
    readonly property color focusColor: "#3daee9"
    readonly property bool current: index === grid.focusIndex
    // windows slide between where they really are and their slot, and stacks
    // fan out of their pile, as the grid opens; back as it closes
    readonly property real t: progress
    // 0..1: this tile's share of the open, later the farther it is from the
    // current workspace, so the others ripple in outward from it
    readonly property real reveal: Math.max(0, Math.min(1, (progress - modelData.delay) / 0.55))
    readonly property bool selected: index === grid.selectedIndex

    x: modelData.x
    y: modelData.y
    width: modelData.w
    height: modelData.h
    z: current ? 1 : 0

    // overshoots a little before settling, for the tiles popping in
    function easeOutBack(x) {
        const c1 = 1.70158;
        return 1 + (c1 + 1) * Math.pow(x - 1, 3) + c1 * Math.pow(x - 1, 2);
    }

    function lerp(from, to, t) {
        return from + (to - from) * t;
    }

    // the window under pos (tile coordinates), topmost first, its icon
    // included; -1 over empty space
    function windowAt(pos) {
        let best = -1;
        let bestOrder = -1;
        const windows = modelData.windows;
        for (let i = 0; i < windows.length; ++i) {
            const s = windows[i].slot;
            const inside = pos.x >= s.x && pos.x <= s.x + s.w && pos.y >= s.y
                && pos.y <= s.y + s.h + grid.iconSize / 2;
            if (inside && windows[i].order > bestOrder) {
                best = i;
                bestOrder = windows[i].order;
            }
        }
        return best;
    }

    Item {
        id: lift
        anchors.fill: parent
        opacity: tile.current ? 1 : Math.min(1, tile.reveal * 1.6)
        transform: Scale {
            readonly property real pop: tile.current ? 1 : 0.8 + 0.2 * tile.easeOutBack(tile.reveal)
            origin.x: lift.width / 2
            origin.y: lift.height / 2
            xScale: pop
            yScale: pop
        }

        Item {
            id: face
            anchors.fill: parent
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
                    model: tile.modelData.stacks

                    Rectangle {
                        required property var modelData
                        readonly property real margin: 4
                        x: modelData.x - margin
                        y: modelData.y - margin
                        width: modelData.w + 2 * margin
                        height: modelData.h + 2 * margin
                        radius: tile.tileRadius
                        color: Qt.rgba(1, 1, 1, 0.04)
                        border.width: 1
                        border.color: Qt.rgba(1, 1, 1, 0.16)
                        opacity: tile.t
                    }
                }

                Repeater {
                    model: tile.modelData.windows

                    Item {
                        id: thumb

                        required property var modelData

                        x: tile.lerp(modelData.screen.x * thumbLayer.screenScaleX, modelData.slot.x, tile.t)
                        y: tile.lerp(modelData.screen.y * thumbLayer.screenScaleY, modelData.slot.y, tile.t)
                        width: tile.lerp(modelData.screen.w * thumbLayer.screenScaleX, modelData.slot.w, tile.t)
                        height: tile.lerp(modelData.screen.h * thumbLayer.screenScaleY, modelData.slot.h, tile.t)
                        // floating above tiled, as sway draws them
                        z: modelData.order
                        // a background tab isn't on the real desktop, so it
                        // only fades in for the grid
                        opacity: modelData.visible ? 1 : tile.t

                        // no frame yet (or none to be had): a plain card
                        Rectangle {
                            anchors.fill: parent
                            color: "#2a2a33"
                            visible: frame.status !== Image.Ready
                        }

                        Image {
                            id: frame
                            anchors.fill: parent
                            source: thumb.modelData.thumb
                            smooth: true
                            mipmap: true
                            cache: false
                        }

                        Image {
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.verticalCenter: parent.bottom
                            width: tile.grid.iconSize
                            height: width
                            sourceSize: Qt.size(width, height)
                            source: "image://icon/" + thumb.modelData.appId
                            opacity: tile.t
                        }
                    }
                }
            }

            // thin outline: faint on every tile, accented on the current one,
            // focus-coloured when selected
            Rectangle {
                anchors.fill: parent
                radius: tile.tileRadius
                visible: tile.grid.shown
                opacity: tile.progress
                color: tile.selected ? Qt.alpha(tile.focusColor, 0.12) : "transparent"
                border.width: tile.selected || tile.current ? 2 : 1
                border.color: tile.selected ? tile.focusColor
                    : tile.current ? Qt.alpha(tile.focusColor, 0.7)
                    : Qt.rgba(1, 1, 1, 0.12)
                Behavior on color { ColorAnimation { duration: 100 } }
                Behavior on border.color { ColorAnimation { duration: 100 } }
            }
        }
    }

    HoverHandler {
        onHoveredChanged: if (hovered && tile.grid.shown) tile.grid.selectedIndex = tile.index
    }

    // a click on a window focuses it; anywhere else in the tile switches there
    TapHandler {
        onTapped: eventPoint => {
            const i = tile.windowAt(eventPoint.position);
            if (i >= 0) {
                tile.grid.focusWindow(tile.index, tile.modelData.windows[i].conId);
            } else {
                tile.grid.switchTo(tile.index);
            }
        }
    }
}
