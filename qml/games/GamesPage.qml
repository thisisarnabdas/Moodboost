pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

Rectangle {
    id: page

    color: Theme.base
    property var games: MainBridge.gamesBridge
    property int tabIndex: 0
    readonly property var tabTitles: [
        qsTranslate("GamesWidget", "Recommended"),
        qsTranslate("GamesWidget", "All Activities"),
        qsTranslate("GamesWidget", "Achievements")
    ]

    function openToolFromLauncher(toolIndex) {
        page.games.openTool(toolIndex)
        page.tabIndex = 1
    }

    onTabIndexChanged: {
        if (page.tabIndex !== 1 && page.games && page.games.currentTool > 0) {
            page.games.pauseActiveTool()
        }
    }

    Component.onCompleted: {
        page.games.refresh()
        if (page.games.currentTool > 0) {
            page.tabIndex = 1
        }
    }

    Component.onDestruction: {
        if (page.games) {
            page.games.pauseActiveTool()
        }
    }

    Connections {
        target: page.games
        function onCurrentToolChanged() {
            if (page.games.currentTool > 0) {
                page.tabIndex = 1
            }
        }
    }

    Connections {
        target: page.games ? page.games.gratitude : null
        function onSupportRequested() {
            MainBridge.openSupportDialog()
        }
    }

    PageScroll {
        anchors.fill: parent

        ColumnLayout {
            spacing: Theme.spaceL

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spaceM

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spaceS

                    Text {
                        Layout.fillWidth: true
                        text: qsTranslate("GamesWidget", "Mindfulness & Games")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.titleSize
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
                    }

                    Text {
                        Layout.fillWidth: true
                        text: qsTranslate("GamesWidget", "Guided grounding tools and offline mini-games gently tuned to your current mood.")
                        color: Theme.subtext
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        wrapMode: Text.WordWrap
                    }
                }

                AppButton {
                    id: muteButton
                    Layout.alignment: Qt.AlignTop
                    checkable: true
                    checked: page.games.soundMuted
                    text: page.games.soundMuted
                          ? qsTranslate("GamesWidget", "Muted")
                          : qsTranslate("GamesWidget", "Sound On")
                    iconSource: page.games.soundMuted
                                ? "qrc:/icons/ui/sound_off.svg"
                                : "qrc:/icons/ui/sound_on.svg"
                    accessibleText: page.games.soundMuted
                                    ? qsTranslate("GamesWidget", "Muted")
                                    : qsTranslate("GamesWidget", "Sound On")
                    tooltip: page.games.soundMuted
                             ? qsTranslate("GamesWidget", "Turn game sounds on")
                             : qsTranslate("GamesWidget", "Mute game sounds")
                    onClicked: page.games.soundMuted = !page.games.soundMuted
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spaceS

                Repeater {
                    model: 3
                    delegate: AppButton {
                        id: tabButton
                        required property int index
                        text: page.tabTitles[tabButton.index]
                        selected: page.tabIndex === tabButton.index
                        onClicked: page.tabIndex = tabButton.index
                    }
                }

                Item {
                    Layout.fillWidth: true
                }
            }

            // Tab 1: Recommended
            ColumnLayout {
                visible: page.tabIndex === 0
                Layout.fillWidth: true
                spacing: Theme.spaceM

                AppCard {
                    id: bannerCard
                    Layout.fillWidth: true
                    implicitHeight: bannerRow.implicitHeight + bannerCard.padding * 2

                    RowLayout {
                        id: bannerRow
                        anchors.fill: parent
                        anchors.margins: bannerCard.padding
                        spacing: Theme.spaceM

                        Text {
                            visible: page.games.hasLatestMood
                            text: page.games.latestMoodEmoji
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.titleSize
                            Layout.alignment: Qt.AlignTop
                            Accessible.ignored: true
                        }

                        Text {
                            Layout.fillWidth: true
                            text: page.games.moodBanner
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            wrapMode: Text.WordWrap
                            Accessible.name: text
                        }
                    }
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: Theme.spaceM
                    rowSpacing: Theme.spaceM

                    Repeater {
                        model: page.games.recommendedTools
                        delegate: ToolCard {
                            required property var modelData
                            Layout.fillWidth: true
                            iconSource: modelData.icon
                            title: modelData.title
                            subtitle: modelData.subtitle
                            buttonText: qsTranslate("GamesWidget", "Start Activity")
                            onActivated: page.openToolFromLauncher(modelData.index)
                        }
                    }
                }
            }

            // Tab 2: All Activities (launcher grid + active tool view)
            ColumnLayout {
                visible: page.tabIndex === 1
                Layout.fillWidth: true
                spacing: Theme.spaceM

                GridLayout {
                    visible: page.games.currentTool === 0
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: Theme.spaceM
                    rowSpacing: Theme.spaceM

                    Repeater {
                        model: page.games.allTools
                        delegate: ToolCard {
                            required property var modelData
                            Layout.fillWidth: true
                            iconSource: modelData.icon
                            title: modelData.title
                            subtitle: modelData.subtitle
                            buttonText: qsTranslate("GamesWidget", "Open")
                            onActivated: page.openToolFromLauncher(modelData.index)
                        }
                    }
                }

                ColumnLayout {
                    visible: page.games.currentTool > 0
                    Layout.fillWidth: true
                    spacing: Theme.spaceM

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceM

                        AppButton {
                            text: qsTranslate("GamesWidget", "← Back to All Activities")
                            onClicked: page.games.closeTool()
                        }

                        Text {
                            Layout.fillWidth: true
                            text: page.games.currentToolTitle
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.headingSize
                            font.weight: Font.DemiBold
                            wrapMode: Text.WordWrap
                        }
                    }

                    Loader {
                        id: toolLoader
                        Layout.fillWidth: true
                        active: page.tabIndex === 1 && page.games.currentTool > 0
                        sourceComponent: {
                            switch (page.games.currentTool) {
                            case 1: return breathingComponent
                            case 2: return gratitudeComponent
                            case 3: return memoryMatchComponent
                            case 4: return game2048Component
                            case 5: return snakeComponent
                            case 6: return ticTacToeComponent
                            case 7: return minesweeperComponent
                            case 8: return tetrisComponent
                            default: return null
                            }
                        }
                    }
                }
            }

            // Tab 3: Achievements
            ColumnLayout {
                visible: page.tabIndex === 2
                Layout.fillWidth: true
                spacing: Theme.spaceM

                Repeater {
                    model: page.games.achievements
                    delegate: AppCard {
                        id: achievementCard
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: achievementText.implicitHeight + achievementCard.padding * 2

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: achievementCard.padding
                            spacing: Theme.spaceM

                            AppIcon {
                                source: achievementCard.modelData.icon
                                color: achievementCard.modelData.unlocked ? Theme.peach : Theme.subtext
                                Layout.preferredWidth: 24
                                Layout.preferredHeight: 24
                                Layout.alignment: Qt.AlignTop
                                Accessible.ignored: true
                            }

                            Text {
                                id: achievementText
                                Layout.fillWidth: true
                                text: achievementCard.modelData.unlocked
                                      ? qsTranslate("GamesWidget", "%1: %2\nUnlocked %3")
                                            .arg(achievementCard.modelData.title)
                                            .arg(achievementCard.modelData.description)
                                            .arg(achievementCard.modelData.unlockedDate)
                                      : qsTranslate("GamesWidget", "%1: %2\nLocked")
                                            .arg(achievementCard.modelData.title)
                                            .arg(achievementCard.modelData.description)
                                color: achievementCard.modelData.unlocked ? Theme.text : Theme.subtext
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.bodySize
                                wrapMode: Text.WordWrap
                                Accessible.name: text
                            }
                        }
                    }
                }
            }
        }
    }

    Component {
        id: breathingComponent
        BreathingExercise {}
    }

    Component {
        id: gratitudeComponent
        GratitudeJournal {}
    }

    Component {
        id: memoryMatchComponent
        MemoryMatchGame {}
    }

    Component {
        id: game2048Component
        Game2048 {}
    }

    Component {
        id: snakeComponent
        SnakeGame {}
    }

    Component {
        id: ticTacToeComponent
        TicTacToeGame {}
    }

    Component {
        id: minesweeperComponent
        MinesweeperGame {}
    }

    Component {
        id: tetrisComponent
        TetrisGame {}
    }
}
