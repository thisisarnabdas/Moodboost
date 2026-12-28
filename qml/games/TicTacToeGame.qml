pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

ColumnLayout {
    id: root

    spacing: Theme.spaceM
    readonly property var ttt: MainBridge.gamesBridge.ticTacToe

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceM

        Text {
            text: qsTranslate("TicTacToeWidget", "Difficulty:")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
        }

        AppComboBox {
            id: difficultyCombo
            Layout.preferredWidth: 180
            accessibleText: qsTranslate("TicTacToeWidget", "Difficulty:")
            model: [
                qsTranslate("TicTacToeWidget", "Easy"),
                qsTranslate("TicTacToeWidget", "Medium"),
                qsTranslate("TicTacToeWidget", "Hard")
            ]
            currentIndex: root.ttt.difficulty
            onActivated: (index) => root.ttt.setDifficulty(index)
        }

        Item {
            Layout.fillWidth: true
        }

        AppButton {
            text: qsTranslate("TicTacToeWidget", "New Game")
            primary: true
            onClicked: root.ttt.newGame()
        }
    }

    Text {
        visible: root.ttt.hasStats
        Layout.fillWidth: true
        text: qsTranslate("TicTacToeWidget", "Record (%1): %2 W  ·  %3 D  ·  %4 L")
                  .arg(root.ttt.difficultyLabel)
                  .arg(root.ttt.wins)
                  .arg(root.ttt.draws)
                  .arg(root.ttt.losses)
        color: Theme.subtext
        font.family: Theme.fontFamily
        font.pixelSize: Theme.bodySize
        wrapMode: Text.WordWrap
    }

    Text {
        Layout.fillWidth: true
        text: root.ttt.statusText
        color: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.headingSize
        font.weight: Font.DemiBold
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        Accessible.name: text
    }

    Item {
        Layout.fillWidth: true
        Layout.preferredHeight: grid.height

        Grid {
            id: grid
            anchors.horizontalCenter: parent.horizontalCenter
            columns: 3
            spacing: Theme.spaceS

            readonly property real cellSize: Math.max(
                64, Math.min(104, Math.floor((root.width - spacing * 2) / 3)))

            Repeater {
                model: root.ttt.board
                delegate: Button {
                    id: cell
                    required property var modelData
                    required property int index
                    width: grid.cellSize
                    height: grid.cellSize
                    enabled: cell.modelData === 0 && !root.ttt.finished
                    focusPolicy: Qt.StrongFocus
                    Accessible.name: {
                        var row = Math.floor(cell.index / 3) + 1
                        var col = (cell.index % 3) + 1
                        if (cell.modelData === 1) {
                            return qsTranslate("TicTacToeWidget", "Row %1, column %2, X").arg(row).arg(col)
                        }
                        if (cell.modelData === 2) {
                            return qsTranslate("TicTacToeWidget", "Row %1, column %2, O").arg(row).arg(col)
                        }
                        return qsTranslate("TicTacToeWidget", "Row %1, column %2, empty").arg(row).arg(col)
                    }
                    onClicked: root.ttt.cellClicked(cell.index)

                    contentItem: Text {
                        text: cell.modelData === 1 ? "X" : (cell.modelData === 2 ? "O" : "")
                        color: cell.modelData === 1 ? Theme.accent : Theme.teal
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.displaySize
                        font.weight: Font.Bold
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    background: Rectangle {
                        radius: Theme.buttonRadius
                        color: cell.enabled
                               ? (cell.hovered || cell.pressed ? Theme.surface1 : Theme.surface0)
                               : Theme.mantle
                        border.width: cell.activeFocus ? 2 : 1
                        border.color: cell.activeFocus ? Theme.accent : Theme.surface1
                        Behavior on color { ColorAnimation { duration: Theme.durationFast } }
                    }
                }
            }
        }
    }
}
