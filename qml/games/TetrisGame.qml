pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: root

    spacing: Theme.spaceM
    focus: true
    readonly property var tetris: MainBridge.gamesBridge.tetris
    // Read once per changed() instead of once per cell binding (200 cells
    // x 2 bindings rebuilt the board list on every gravity tick).
    readonly property var boardCells: root.tetris.board

    function pieceColor(type) {
        if (type === 0) {
            return "transparent"
        }
        if (root.tetris.calmPalette) {
            switch (type) {
            case 1: return Theme.teal
            case 2: return Theme.yellow
            case 3: return Theme.lavender
            case 4: return Theme.green
            case 5: return Theme.rosewater
            case 6: return Theme.blue
            case 7: return Theme.peach
            default: return Theme.surface1
            }
        }
        switch (type) {
        case 1: return Theme.teal
        case 2: return Theme.yellow
        case 3: return Theme.mauve
        case 4: return Theme.green
        case 5: return Theme.flamingo
        case 6: return Theme.blue
        case 7: return Theme.peach
        default: return Theme.surface1
        }
    }

    Component.onCompleted: root.forceActiveFocus()

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_P) {
            root.tetris.pauseKey()
            event.accepted = true
            return
        }
        if (root.tetris.paused || root.tetris.gameOver) {
            if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && root.tetris.gameOver) {
                root.tetris.handleEnter()
                event.accepted = true
            }
            return
        }
        var handled = true
        switch (event.key) {
        case Qt.Key_Left:
        case Qt.Key_A:
            root.tetris.moveLeft()
            break
        case Qt.Key_Right:
        case Qt.Key_D:
            root.tetris.moveRight()
            break
        case Qt.Key_Down:
        case Qt.Key_S:
            root.tetris.softDrop()
            break
        case Qt.Key_Up:
        case Qt.Key_W:
        case Qt.Key_X:
            root.tetris.rotateCW()
            break
        case Qt.Key_Z:
            root.tetris.rotateCCW()
            break
        case Qt.Key_Space:
            root.tetris.hardDrop()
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
            text: qsTranslate("TetrisWidget", "Score: %1").arg(root.tetris.score)
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            font.weight: Font.DemiBold
        }

        Text {
            text: qsTranslate("TetrisWidget", "Lines: %1").arg(root.tetris.lines)
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            font.weight: Font.DemiBold
        }

        Text {
            text: qsTranslate("TetrisWidget", "Best: %1").arg(root.tetris.highScore)
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            font.weight: Font.DemiBold
        }

        Item {
            Layout.fillWidth: true
        }

        AppButton {
            text: root.tetris.actionText
            primary: true
            onClicked: {
                root.tetris.togglePause()
                root.forceActiveFocus()
            }
        }

        AppButton {
            text: qsTranslate("TetrisWidget", "New Game")
            onClicked: {
                root.tetris.resetGame()
                root.forceActiveFocus()
            }
        }
    }

    RowLayout {
        Layout.alignment: Qt.AlignHCenter
        spacing: Theme.spaceM

        Rectangle {
            id: board
            readonly property real cellSize: Math.max(12, Math.min(26, Math.floor((root.width - 160) / 11)))
            implicitWidth: cellSize * 10
            implicitHeight: cellSize * 20
            radius: Theme.cardRadius
            color: root.tetris.calmPalette ? Theme.alpha(Theme.teal, 0.25) : Theme.mantle
            border.width: 2
            border.color: root.tetris.calmPalette ? Theme.alpha(Theme.teal, 0.5) : Theme.surface1
            clip: true

            Grid {
                anchors.fill: parent
                columns: 10

                Repeater {
                    model: 200
                    delegate: Rectangle {
                        id: lockedCell
                        required property int index
                        width: board.cellSize
                        height: board.cellSize
                        radius: 2
                        color: root.pieceColor(root.boardCells[lockedCell.index])
                        border.width: root.boardCells[lockedCell.index] === 0 ? 1 : 0
                        border.color: Theme.alpha(Theme.text, 0.05)
                    }
                }
            }

            Repeater {
                model: root.tetris.activeCells
                delegate: Rectangle {
                    id: activeCell
                    required property var modelData
                    x: modelData.x * board.cellSize + 1
                    y: modelData.y * board.cellSize + 1
                    width: board.cellSize - 2
                    height: width
                    radius: 3
                    color: root.pieceColor(modelData.type)
                    opacity: modelData.ghost ? 0.28 : 1.0
                    border.width: modelData.ghost ? 1 : 0
                    border.color: root.pieceColor(modelData.type)
                }
            }

            Rectangle {
                visible: root.tetris.gameOver || root.tetris.paused
                anchors.fill: parent
                radius: Theme.cardRadius
                color: Theme.alpha(Theme.mantle, 0.85)

                Text {
                    anchors.centerIn: parent
                    width: parent.width - Theme.spaceL
                    text: root.tetris.gameOver
                          ? qsTranslate("TetrisWidget", "Game Over\nScore: %1").arg(root.tetris.score)
                          : qsTranslate("TetrisWidget", "Paused\nPress Start or P")
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.headingSize
                    font.weight: Font.DemiBold
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                }
            }

            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton
                onPressed: root.forceActiveFocus()
            }
        }

        ColumnLayout {
            spacing: Theme.spaceS
            Layout.alignment: Qt.AlignTop

            Rectangle {
                id: previewCard
                readonly property real mini: Math.max(10, board.cellSize - 4)
                implicitWidth: mini * 4 + Theme.spaceM * 2
                implicitHeight: previewInner.implicitHeight + Theme.spaceM * 2
                radius: Theme.cardRadius
                color: root.tetris.calmPalette ? Theme.alpha(Theme.teal, 0.25) : Theme.mantle
                border.width: 2
                border.color: root.tetris.calmPalette ? Theme.alpha(Theme.teal, 0.5) : Theme.surface1

                ColumnLayout {
                    id: previewInner
                    anchors.fill: parent
                    anchors.margins: Theme.spaceM
                    spacing: Theme.spaceS

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTranslate("TetrisWidget", "Next")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        font.weight: Font.DemiBold
                    }

                    Item {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: previewCard.mini * 4
                        Layout.preferredHeight: previewCard.mini * 2

                        Repeater {
                            model: root.tetris.nextCells
                            delegate: Rectangle {
                                id: nextCell
                                required property var modelData
                                x: modelData.x * previewCard.mini
                                y: modelData.y * previewCard.mini
                                width: previewCard.mini - 1
                                height: width
                                radius: 2
                                color: root.pieceColor(root.tetris.nextType)
                            }
                        }
                    }
                }
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                text: qsTranslate("TetrisWidget", "Level %1").arg(root.tetris.level)
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                font.weight: Font.DemiBold
            }
        }
    }

    Text {
        Layout.fillWidth: true
        text: qsTranslate("TetrisWidget", "Left/Right: Move  ·  Up/W: Rotate  ·  Z: Rotate CCW  ·  Down: Soft Drop  ·  Space: Hard Drop  ·  P: Pause")
        color: Theme.subtext
        font.family: Theme.fontFamily
        font.pixelSize: Theme.bodySize
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
    }

    Flow {
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignHCenter
        spacing: Theme.spaceS

        AppButton {
            text: "←"
            accessibleText: qsTranslate("TetrisWidget", "Move left")
            tooltip: qsTranslate("TetrisWidget", "Move left")
            onClicked: root.tetris.moveLeft()
        }

        AppButton {
            text: "↺"
            accessibleText: qsTranslate("TetrisWidget", "Rotate counter-clockwise")
            tooltip: qsTranslate("TetrisWidget", "Rotate counter-clockwise")
            onClicked: root.tetris.rotateCCW()
        }

        AppButton {
            text: "↻"
            accessibleText: qsTranslate("TetrisWidget", "Rotate clockwise")
            tooltip: qsTranslate("TetrisWidget", "Rotate clockwise")
            onClicked: root.tetris.rotateCW()
        }

        AppButton {
            text: "→"
            accessibleText: qsTranslate("TetrisWidget", "Move right")
            tooltip: qsTranslate("TetrisWidget", "Move right")
            onClicked: root.tetris.moveRight()
        }

        AppButton {
            text: "↓"
            accessibleText: qsTranslate("TetrisWidget", "Soft drop")
            tooltip: qsTranslate("TetrisWidget", "Soft drop")
            onClicked: root.tetris.softDrop()
        }

        AppButton {
            text: qsTranslate("TetrisWidget", "Hard Drop")
            accessibleText: qsTranslate("TetrisWidget", "Hard drop")
            tooltip: qsTranslate("TetrisWidget", "Hard drop")
            onClicked: root.tetris.hardDrop()
        }
    }
}
