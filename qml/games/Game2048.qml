pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: root

    spacing: Theme.spaceM
    focus: true
    readonly property var game: MainBridge.gamesBridge.game2048

    function tileColor(value) {
        if (value === 0) {
            return Theme.alpha(Theme.base, 0.45)
        }
        if (root.game.calmPalette) {
            switch (value) {
            case 2: return Theme.alpha(Theme.teal, 0.24)
            case 4: return Theme.alpha(Theme.teal, 0.42)
            case 8: return Theme.teal
            case 16: return Theme.sapphire
            case 32: return Theme.blue
            case 64: return Theme.lavender
            case 128: return Theme.mauve
            case 256: return Theme.accent
            default: return Theme.pink
            }
        }
        switch (value) {
        case 2: return Theme.alpha(Theme.base, 0.85)
        case 4: return Theme.alpha(Theme.yellow, 0.4)
        case 8: return Theme.alpha(Theme.peach, 0.55)
        case 16: return Theme.peach
        case 32: return Theme.green
        case 64: return Theme.teal
        case 128: return Theme.sky
        case 256: return Theme.blue
        case 512: return Theme.lavender
        case 1024: return Theme.mauve
        default: return Theme.accent
        }
    }

    function tileTextColor(value) {
        if (root.game.calmPalette) {
            return value >= 8 ? Theme.onAccent : Theme.text
        }
        return value >= 16 ? Theme.onAccent : Theme.text
    }

    Component.onCompleted: root.forceActiveFocus()

    Keys.onPressed: (event) => {
        var handled = true
        switch (event.key) {
        case Qt.Key_Left:
        case Qt.Key_A:
            root.game.move(0)
            break
        case Qt.Key_Right:
        case Qt.Key_D:
            root.game.move(1)
            break
        case Qt.Key_Up:
        case Qt.Key_W:
            root.game.move(2)
            break
        case Qt.Key_Down:
        case Qt.Key_S:
            root.game.move(3)
            break
        case Qt.Key_Z:
        case Qt.Key_U:
            root.game.undoMove()
            break
        default:
            handled = false
            break
        }
        if (handled) {
            event.accepted = true
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceM

        Text {
            text: qsTranslate("Game2048Widget", "Score: %1").arg(root.game.score)
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            font.weight: Font.DemiBold
        }

        Text {
            text: qsTranslate("Game2048Widget", "Best: %1").arg(root.game.highScore)
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            font.weight: Font.DemiBold
        }

        Item {
            Layout.fillWidth: true
        }

        AppButton {
            text: qsTranslate("Game2048Widget", "Undo")
            enabled: root.game.canUndo
            onClicked: {
                root.game.undoMove()
                root.forceActiveFocus()
            }
        }

        AppButton {
            text: qsTranslate("Game2048Widget", "New Game")
            primary: true
            onClicked: {
                root.game.resetGame()
                root.forceActiveFocus()
            }
        }
    }

    Rectangle {
        id: board
        Layout.alignment: Qt.AlignHCenter
        readonly property real side: Math.min(root.width, 520)
        implicitWidth: side
        implicitHeight: side
        radius: Theme.cardRadius
        color: root.game.calmPalette ? Theme.alpha(Theme.teal, 0.3) : Theme.surface1
        border.width: 1
        border.color: Theme.alpha(Theme.surface1, 0.55)

        Grid {
            id: tileGrid
            anchors.fill: parent
            anchors.margins: Theme.spaceM
            columns: 4
            spacing: Theme.spaceS

            readonly property real tileSide: (width - spacing * 3) / 4

            Repeater {
                model: root.game.board
                delegate: Rectangle {
                    id: tile
                    required property var modelData
                    required property int index
                    width: tileGrid.tileSide
                    height: tileGrid.tileSide
                    radius: Theme.inputRadius
                    color: root.tileColor(tile.modelData)
                    Behavior on color { ColorAnimation { duration: Theme.durationFast } }

                    Text {
                        anchors.centerIn: parent
                        visible: tile.modelData > 0
                        text: tile.modelData > 0 ? String(tile.modelData) : ""
                        color: root.tileTextColor(tile.modelData)
                        font.family: Theme.fontFamily
                        font.pixelSize: tile.modelData < 100
                                        ? Theme.headingSize
                                        : (tile.modelData < 1000 ? Theme.bodySize : Theme.smallSize)
                        font.weight: Font.Bold
                        Accessible.ignored: true
                    }
                }
            }
        }

        Rectangle {
            visible: root.game.gameOver
            anchors.fill: parent
            radius: Theme.cardRadius
            color: Theme.alpha(Theme.mantle, 0.86)

            Text {
                anchors.centerIn: parent
                width: parent.width - Theme.spaceL * 2
                text: qsTranslate("Game2048Widget", "No Moves Left\nScore: %1").arg(root.game.score)
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.headingSize
                font.weight: Font.DemiBold
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }
        }

        MouseArea {
            id: boardMouse
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton
            property real startX: 0
            property real startY: 0
            onPressed: (mouse) => {
                root.forceActiveFocus()
                startX = mouse.x
                startY = mouse.y
            }
            onReleased: (mouse) => {
                var dx = mouse.x - startX
                var dy = mouse.y - startY
                if (Math.max(Math.abs(dx), Math.abs(dy)) < 24) {
                    return
                }
                if (Math.abs(dx) > Math.abs(dy)) {
                    root.game.move(dx > 0 ? 1 : 0)
                } else {
                    root.game.move(dy > 0 ? 3 : 2)
                }
            }
        }
    }

    Text {
        Layout.fillWidth: true
        text: qsTranslate("Game2048Widget", "Use Arrow keys or WASD to slide tiles, Z to undo.")
        color: Theme.subtext
        font.family: Theme.fontFamily
        font.pixelSize: Theme.bodySize
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
    }

    RowLayout {
        Layout.alignment: Qt.AlignHCenter
        spacing: Theme.spaceS

        AppButton {
            text: "←"
            accessibleText: qsTranslate("Game2048Widget", "Slide left")
            tooltip: qsTranslate("Game2048Widget", "Slide left")
            onClicked: {
                root.game.move(0)
                root.forceActiveFocus()
            }
        }

        AppButton {
            text: "↑"
            accessibleText: qsTranslate("Game2048Widget", "Slide up")
            tooltip: qsTranslate("Game2048Widget", "Slide up")
            onClicked: {
                root.game.move(2)
                root.forceActiveFocus()
            }
        }

        AppButton {
            text: "↓"
            accessibleText: qsTranslate("Game2048Widget", "Slide down")
            tooltip: qsTranslate("Game2048Widget", "Slide down")
            onClicked: {
                root.game.move(3)
                root.forceActiveFocus()
            }
        }

        AppButton {
            text: "→"
            accessibleText: qsTranslate("Game2048Widget", "Slide right")
            tooltip: qsTranslate("Game2048Widget", "Slide right")
            onClicked: {
                root.game.move(1)
                root.forceActiveFocus()
            }
        }
    }
}
