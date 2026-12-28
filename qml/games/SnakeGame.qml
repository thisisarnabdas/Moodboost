pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: root

    spacing: Theme.spaceM
    focus: true
    readonly property var snake: MainBridge.gamesBridge.snake

    Component.onCompleted: root.forceActiveFocus()

    Keys.onPressed: (event) => {
        var handled = true
        switch (event.key) {
        case Qt.Key_Up:
        case Qt.Key_W:
            root.snake.handleDirection(0, -1)
            break
        case Qt.Key_Down:
        case Qt.Key_S:
            root.snake.handleDirection(0, 1)
            break
        case Qt.Key_Left:
        case Qt.Key_A:
            root.snake.handleDirection(-1, 0)
            break
        case Qt.Key_Right:
        case Qt.Key_D:
            root.snake.handleDirection(1, 0)
            break
        case Qt.Key_Space:
        case Qt.Key_P:
            root.snake.pauseKey()
            break
        case Qt.Key_Return:
        case Qt.Key_Enter:
            root.snake.handleEnter()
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
            text: qsTranslate("SnakeGameWidget", "Score: %1").arg(root.snake.score)
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            font.weight: Font.DemiBold
        }

        Text {
            text: qsTranslate("SnakeGameWidget", "Best: %1").arg(root.snake.highScore)
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            font.weight: Font.DemiBold
        }

        Item {
            Layout.fillWidth: true
        }

        AppButton {
            text: root.snake.actionText
            primary: true
            onClicked: {
                root.snake.togglePause()
                root.forceActiveFocus()
            }
        }

        AppButton {
            text: qsTranslate("SnakeGameWidget", "Reset")
            onClicked: {
                root.snake.resetGame()
                root.forceActiveFocus()
            }
        }
    }

    Rectangle {
        id: board
        Layout.alignment: Qt.AlignHCenter
        readonly property real side: Math.min(root.width, 480)
        readonly property real cellSize: side / 20
        readonly property color gridColor: root.snake.calmPalette
                                             ? Theme.alpha(Theme.teal, 0.25)
                                             : Theme.alpha(Theme.text, 0.08)
        implicitWidth: side
        implicitHeight: side
        radius: Theme.cardRadius
        color: root.snake.calmPalette ? Theme.alpha(Theme.teal, 0.22) : Theme.mantle
        border.width: 2
        border.color: root.snake.calmPalette ? Theme.alpha(Theme.teal, 0.5) : Theme.surface1
        clip: true

        MouseArea {
            id: swipeArea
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
                    root.snake.handleDirection(dx > 0 ? 1 : -1, 0)
                } else {
                    root.snake.handleDirection(0, dy > 0 ? 1 : -1)
                }
            }
        }

        Repeater {
            model: 19
            delegate: Rectangle {
                required property int index
                x: (index + 1) * board.cellSize
                y: 0
                width: 1
                height: board.height
                color: board.gridColor
            }
        }

        Repeater {
            model: 19
            delegate: Rectangle {
                required property int index
                x: 0
                y: (index + 1) * board.cellSize
                width: board.width
                height: 1
                color: board.gridColor
            }
        }

        Rectangle {
            x: root.snake.food.x * board.cellSize + board.cellSize * 0.15
            y: root.snake.food.y * board.cellSize + board.cellSize * 0.15
            width: board.cellSize * 0.7
            height: width
            radius: width / 2
            color: Theme.peach
            Accessible.ignored: true
        }

        Repeater {
            model: root.snake.snakeCells
            delegate: Rectangle {
                id: segment
                required property var modelData
                x: segment.modelData.x * board.cellSize + board.cellSize * 0.08
                y: segment.modelData.y * board.cellSize + board.cellSize * 0.08
                width: board.cellSize * 0.84
                height: width
                radius: Theme.spaceS
                color: segment.modelData.head
                       ? (root.snake.calmPalette ? Theme.teal : Theme.green)
                       : (root.snake.calmPalette
                          ? Theme.alpha(Theme.teal, 0.65)
                          : Theme.alpha(Theme.green, 0.7))
                Accessible.ignored: true
            }
        }

        Rectangle {
            visible: root.snake.gameOver || root.snake.paused
            anchors.fill: parent
            radius: Theme.cardRadius
            color: Theme.alpha(Theme.mantle, 0.84)

            Text {
                anchors.centerIn: parent
                width: parent.width - Theme.spaceL * 2
                text: root.snake.statusText
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.headingSize
                font.weight: Font.DemiBold
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }
        }
    }

    Text {
        Layout.fillWidth: true
        text: qsTranslate("SnakeGameWidget", "Use Arrow keys or WASD to steer, Space to pause/resume.")
        color: Theme.subtext
        font.family: Theme.fontFamily
        font.pixelSize: Theme.bodySize
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
    }

    GridLayout {
        Layout.alignment: Qt.AlignHCenter
        columns: 3
        rowSpacing: Theme.spaceS
        columnSpacing: Theme.spaceS

        Item {
            Layout.preferredWidth: Theme.buttonMinHeight
            Layout.preferredHeight: 1
        }

        AppButton {
            text: "↑"
            accessibleText: qsTranslate("SnakeGameWidget", "Move up")
            tooltip: qsTranslate("SnakeGameWidget", "Move up")
            onClicked: root.snake.handleDirection(0, -1)
        }

        Item {
            Layout.preferredWidth: Theme.buttonMinHeight
            Layout.preferredHeight: 1
        }

        AppButton {
            text: "←"
            accessibleText: qsTranslate("SnakeGameWidget", "Move left")
            tooltip: qsTranslate("SnakeGameWidget", "Move left")
            onClicked: root.snake.handleDirection(-1, 0)
        }

        AppButton {
            text: "↓"
            accessibleText: qsTranslate("SnakeGameWidget", "Move down")
            tooltip: qsTranslate("SnakeGameWidget", "Move down")
            onClicked: root.snake.handleDirection(0, 1)
        }

        AppButton {
            text: "→"
            accessibleText: qsTranslate("SnakeGameWidget", "Move right")
            tooltip: qsTranslate("SnakeGameWidget", "Move right")
            onClicked: root.snake.handleDirection(1, 0)
        }
    }
}
