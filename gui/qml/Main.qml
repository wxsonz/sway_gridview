// gui/qml/Main.qml: the grid on one output: the background, the zoom from
// the current workspace to the grid and back, and the keys. Ported from
// kde_simplegrid's ScreenView.qml (v0: no drag, tilt or gloss yet).
// gui/qml/CONTRACT.md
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

            Repeater {
                model: root.grid.tiles

                Tile {
                    grid: root.grid
                    progress: root.progress
                    screenWidth: root.screenWidth
                    screenHeight: root.screenHeight
                }
            }
        }
    }
}
