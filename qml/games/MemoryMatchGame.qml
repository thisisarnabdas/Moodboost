pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

ColumnLayout {
    id: root

    spacing: Theme.spaceM
    readonly property var memory: MainBridge.gamesBridge.memoryMatch

    function formatTime(sec) {
        var s = Math.max(0, sec)
        var mm = Math.floor(s / 60)
        var ss = s % 60
        return (mm < 10 ? "0" + mm : String(mm)) + ":" + (ss < 10 ? "0" + ss : String(ss))
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceM

        Text {
            Layout.fillWidth: true
            text: qsTranslate("MemoryMatchWidget", "Pairs: %1/8  ·  Attempts: %2  ·  Time: %3")
                      .arg(root.memory.pairsFound)
                      .arg(root.memory.attempts)
                      .arg(root.formatTime(root.memory.elapsedSeconds))
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            font.weight: Font.DemiBold
            wrapMode: Text.WordWrap
        }

        Text {
            text: root.memory.hasBestTime
                  ? qsTranslate("MemoryMatchWidget", "Best: %1 s").arg(root.memory.bestTimeSeconds.toFixed(1))
                  : qsTranslate("MemoryMatchWidget", "Best: --")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            font.weight: Font.DemiBold
        }

        AppButton {
            text: qsTranslate("MemoryMatchWidget", "New Game")
            primary: true
            onClicked: root.memory.resetGame()
        }
    }

    Item {
        Layout.fillWidth: true
        Layout.preferredHeight: grid.height

        Grid {
            id: grid
            anchors.horizontalCenter: parent.horizontalCenter
            columns: 4
            spacing: Theme.spaceS

            readonly property real cardSize: Math.max(
                56, Math.min(96, Math.floor((root.width - spacing * 3) / 4)))

            Repeater {
                model: root.memory.cards
                delegate: Button {
                    id: card
                    required property var modelData
                    width: grid.cardSize
                    height: grid.cardSize
                    enabled: card.modelData.enabled
                    focusPolicy: Qt.StrongFocus
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.displaySize
                    font.weight: Font.Bold
                    Accessible.name: card.modelData.faceUp
                        ? (card.modelData.matched
                           ? qsTranslate("MemoryMatchWidget", "Matched card: %1").arg(card.modelData.text)
                           : qsTranslate("MemoryMatchWidget", "Card: %1").arg(card.modelData.text))
                        : qsTranslate("MemoryMatchWidget", "Hidden card %1").arg(card.modelData.index + 1)
                    onClicked: root.memory.pickCard(card.modelData.index)

                    contentItem: Text {
                        text: card.modelData.text
                        color: card.modelData.matched ? Theme.green : Theme.text
                        font: card.font
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    background: Rectangle {
                        radius: Theme.buttonRadius
                        color: card.modelData.matched
                               ? Theme.greenSoft
                               : (card.hovered || card.pressed ? Theme.surface1 : Theme.surface0)
                        border.width: card.activeFocus ? 2 : 1
                        border.color: card.activeFocus
                                      ? Theme.accent
                                      : (card.modelData.matched
                                         ? Theme.alpha(Theme.green, 0.6)
                                         : Theme.surface1)
                        Behavior on color { ColorAnimation { duration: Theme.durationFast } }
                        Behavior on border.color { ColorAnimation { duration: Theme.durationFast } }
                    }
                }
            }
        }
    }
}
