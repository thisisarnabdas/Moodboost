pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

ColumnLayout {
    id: root

    spacing: Theme.spaceM
    property bool flagMode: false
    property int longPressX: 0
    property int longPressY: 0
    property bool longPressHandled: false
    readonly property var mines: MainBridge.gamesBridge.minesweeper

    function numberColor(n) {
        switch (n) {
        case 1: return Theme.blue
        case 2: return Theme.green
        case 3: return Theme.peach
        case 4: return Theme.lavender
        case 5: return Theme.maroon
        case 6: return Theme.teal
        case 7: return Theme.text
        case 8: return Theme.subtext
        default: return Theme.text
        }
    }

    Timer {
        id: pressTimer
        interval: 450
        repeat: false
        onTriggered: {
            root.longPressHandled = true
            root.mines.toggleFlag(root.longPressX, root.longPressY)
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceM

        AppComboBox {
            id: sizeCombo
            Layout.preferredWidth: 260
            accessibleText: qsTranslate("MinesweeperWidget", "Board size")
            model: [
                qsTranslate("MinesweeperWidget", "Beginner (9x9, 10 mines)"),
                qsTranslate("MinesweeperWidget", "Intermediate (16x16, 40 mines)"),
                qsTranslate("MinesweeperWidget", "Expert (30x16, 99 mines)")
            ]
            currentIndex: root.mines.difficulty
            onActivated: (index) => root.mines.setDifficulty(index)
        }

        Text {
            text: qsTranslate("MinesweeperWidget", "Mines: %1").arg(root.mines.remainingMines)
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            font.weight: Font.DemiBold
        }

        Text {
            text: qsTranslate("MinesweeperWidget", "Time: %1s").arg(root.mines.elapsedSeconds)
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            font.weight: Font.DemiBold
        }

        Text {
            text: root.mines.hasBestTime
                  ? qsTranslate("MinesweeperWidget", "Best: %1s").arg(root.mines.bestTimeSeconds.toFixed(1))
                  : qsTranslate("MinesweeperWidget", "Best: --")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            font.weight: Font.DemiBold
        }

        Item {
            Layout.fillWidth: true
        }

        AppButton {
            text: qsTranslate("MinesweeperWidget", "New Game")
            primary: true
            onClicked: root.mines.resetGame()
        }
    }

    Rectangle {
        id: boardFrame
        Layout.fillWidth: true
        Layout.preferredHeight: boardGrid.height + Theme.spaceM * 2
        radius: Theme.cardRadius
        color: root.mines.calmPalette ? Theme.alpha(Theme.teal, 0.28) : Theme.surface1
        border.width: 1
        border.color: Theme.alpha(Theme.surface1, 0.55)

        readonly property real cellSize: Math.max(
            16, Math.min(36, Math.floor((width - Theme.spaceL * 2) / Math.max(1, root.mines.cols))))

        Grid {
            id: boardGrid
            anchors.centerIn: parent
            columns: root.mines.cols
            spacing: 1

            Repeater {
                model: root.mines.cells
                delegate: Button {
                    id: cell
                    required property var modelData

                    readonly property bool showFace: modelData.revealed || modelData.explodedMine
                    readonly property bool showMine: modelData.hasMine && showFace

                    width: Math.max(10, boardFrame.cellSize - 1)
                    height: Math.max(10, boardFrame.cellSize - 1)
                    focusPolicy: Qt.StrongFocus
                    Accessible.name: {
                        var prefix = qsTranslate("MinesweeperWidget", "Row %1, column %2")
                            .arg(modelData.y + 1)
                            .arg(modelData.x + 1)
                        if (showFace) {
                            if (modelData.hasMine) {
                                return prefix + ", " + qsTranslate("MinesweeperWidget", "mine")
                            }
                            if (modelData.adjacent > 0) {
                                return prefix + ", " + qsTranslate("MinesweeperWidget", "%1 adjacent mines")
                                    .arg(modelData.adjacent)
                            }
                            return prefix + ", " + qsTranslate("MinesweeperWidget", "empty")
                        }
                        return prefix + ", " + (modelData.flagged
                            ? qsTranslate("MinesweeperWidget", "flagged")
                            : qsTranslate("MinesweeperWidget", "hidden"))
                    }
                    onPressed: {
                        root.longPressHandled = false
                        root.longPressX = modelData.x
                        root.longPressY = modelData.y
                        pressTimer.restart()
                    }
                    onReleased: pressTimer.stop()
                    onCanceled: pressTimer.stop()
                    onClicked: {
                        if (root.longPressHandled) {
                            root.longPressHandled = false
                            return
                        }
                        if (root.flagMode) {
                            root.mines.toggleFlag(modelData.x, modelData.y)
                        } else {
                            root.mines.revealCell(modelData.x, modelData.y)
                        }
                    }

                    TapHandler {
                        acceptedButtons: Qt.RightButton
                        onTapped: root.mines.toggleFlag(cell.modelData.x, cell.modelData.y)
                    }

                    contentItem: Text {
                        text: cell.showFace
                              ? (cell.showMine
                                 ? "●"
                                 : (cell.modelData.adjacent > 0 ? String(cell.modelData.adjacent) : ""))
                              : (cell.modelData.flagged ? "⚑" : "")
                        color: cell.showMine
                               ? (cell.modelData.hitMine ? Theme.onAccent : Theme.text)
                               : (cell.modelData.flagged
                                  ? Theme.peach
                                  : root.numberColor(cell.modelData.adjacent))
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        font.weight: Font.Bold
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    background: Rectangle {
                        radius: 4
                        color: cell.showFace
                               ? (cell.modelData.hitMine
                                  ? Theme.red
                                  : (root.mines.calmPalette
                                     ? Theme.alpha(Theme.teal, 0.18)
                                     : Theme.surface0))
                               : (root.mines.calmPalette
                                  ? Theme.teal
                                  : (cell.hovered || cell.pressed ? Theme.overlay : Theme.surface1))
                        border.width: cell.activeFocus ? 2 : 1
                        border.color: cell.activeFocus
                                      ? Theme.accent
                                      : (cell.showFace
                                         ? Theme.alpha(Theme.surface1, 0.5)
                                         : (root.mines.calmPalette
                                            ? Theme.alpha(Theme.teal, 0.6)
                                            : Theme.overlay))
                        Behavior on color { ColorAnimation { duration: Theme.durationFast } }
                    }
                }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceM

        Text {
            Layout.fillWidth: true
            text: qsTranslate("MinesweeperWidget", "Left-click to reveal a tile, right-click to place or remove a flag.")
            color: Theme.subtext
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
        }

        AppButton {
            text: qsTranslate("MinesweeperWidget", "Flag Mode")
            accessibleText: qsTranslate("MinesweeperWidget", "Flag Mode")
            tooltip: qsTranslate("MinesweeperWidget", "Toggle flag placement mode for touch screens")
            selected: root.flagMode
            onClicked: root.flagMode = !root.flagMode
        }
    }
}
