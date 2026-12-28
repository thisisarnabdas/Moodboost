pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

Rectangle {
    id: page

    color: Theme.base

    readonly property var streakMilestones: [
        { "days": 3, "emoji": "🔥" },
        { "days": 7, "emoji": "🌟" },
        { "days": 14, "emoji": "💪" },
        { "days": 30, "emoji": "🏆" },
        { "days": 60, "emoji": "💎" },
        { "days": 100, "emoji": "👑" },
        { "days": 365, "emoji": "🌈" }
    ]

    component MetricCard: AppCard {
        id: metricCard

        required property string titleText
        required property string valueText

        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredWidth: 120
        Layout.preferredHeight: 92
        Layout.minimumWidth: 80
        implicitHeight: Math.max(92, metricLayout.implicitHeight + padding * 2)
        padding: Theme.spaceM

        ColumnLayout {
            id: metricLayout
            anchors.fill: parent
            anchors.margins: metricCard.padding
            spacing: 2

            Text {
                Layout.fillWidth: true
                text: metricCard.valueText
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.metricSize
                font.weight: Font.Bold
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }

            Text {
                Layout.fillWidth: true
                text: metricCard.titleText
                color: Theme.subtext
                font.family: Theme.fontFamily
                font.pixelSize: Theme.smallSize
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }
        }
    }

    Connections {
        target: MainBridge
        function onScreenChanged() {
            if (MainBridge.unlocked) {
                MainBridge.analyticsBridge.refreshAnalytics();
            }
        }
    }

    Component.onCompleted: MainBridge.analyticsBridge.refreshAnalytics()


    SectionListView {
        anchors.fill: parent
        sections: [
            analyticsHeaderSection,
            analyticsMetricsSection,
            distributionSection,
            trendSection,
            insightsSection,
            streakSection
        ]

        Component {
            id: analyticsHeaderSection
            ColumnLayout {
                spacing: Theme.spaceS

                Text {
                    Layout.fillWidth: true
                    text: qsTranslate("AnalyticsWidget", "Analytics")
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.titleSize
                    font.weight: Font.DemiBold
                    wrapMode: Text.WordWrap
                }

                Text {
                    Layout.fillWidth: true
                    text: qsTranslate("AnalyticsWidget", "Visual summary of your mood distribution, 7-day valence trend, and streak consistency.")
                    color: Theme.subtext
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.bodySize
                    wrapMode: Text.WordWrap
                }
            }
        }

        Component {
            id: analyticsMetricsSection
            RowLayout {
                spacing: Theme.spaceS

                MetricCard {
                    titleText: qsTranslate("AnalyticsWidget", "Current Streak")
                    valueText: qsTranslate("AnalyticsWidget", "%1 d").arg(MainBridge.analyticsBridge.currentStreak)
                }

                MetricCard {
                    titleText: qsTranslate("AnalyticsWidget", "Longest Streak")
                    valueText: qsTranslate("AnalyticsWidget", "%1 d").arg(MainBridge.analyticsBridge.longestStreak)
                }

                MetricCard {
                    titleText: qsTranslate("AnalyticsWidget", "Total Entries")
                    valueText: String(MainBridge.analyticsBridge.totalEntries)
                }

                MetricCard {
                    titleText: qsTranslate("AnalyticsWidget", "Days Since First Entry")
                    valueText: String(MainBridge.analyticsBridge.daysSinceFirstEntry)
                }

                MetricCard {
                    titleText: qsTranslate("AnalyticsWidget", "Average Entries / Day")
                    valueText: Number(MainBridge.analyticsBridge.averageEntriesPerDay).toFixed(2)
                }
            }
        }

        Component {
            id: distributionSection
            AppCard {
                id: pieCard

                implicitHeight: pieLayout.implicitHeight + padding * 2
                padding: Theme.spaceM

                ColumnLayout {
                    id: pieLayout
                    anchors.fill: parent
                    anchors.margins: pieCard.padding
                    spacing: Theme.spaceM

                    Text {
                        Layout.fillWidth: true
                        text: qsTranslate("AnalyticsWidget", "Mood Distribution")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.headingSize
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
                    }

                    MoodPieChart {
                        Layout.fillWidth: true
                        distribution: MainBridge.analyticsBridge.distribution
                    }
                }
            }
        }

        Component {
            id: trendSection
            AppCard {
                id: trendCard

                implicitHeight: trendLayout.implicitHeight + padding * 2
                padding: Theme.spaceM

                ColumnLayout {
                    id: trendLayout
                    anchors.fill: parent
                    anchors.margins: trendCard.padding
                    spacing: Theme.spaceM

                    Text {
                        Layout.fillWidth: true
                        text: qsTranslate("AnalyticsWidget", "7-Day Mood Trend")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.headingSize
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
                    }

                    Text {
                        Layout.fillWidth: true
                        text: qsTranslate("AnalyticsWidget", "Hover a point for details. The gold ring marks your best day this week.")
                        color: Theme.subtext
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.smallSize
                        wrapMode: Text.WordWrap
                    }

                    MoodTrendChart {
                        Layout.fillWidth: true
                        points: MainBridge.analyticsBridge.trend
                    }
                }
            }
        }

        Component {
            id: insightsSection
            AppCard {
                id: recentCard

                implicitHeight: recentLayout.implicitHeight + padding * 2
                padding: Theme.spaceM

                ColumnLayout {
                    id: recentLayout
                    anchors.fill: parent
                    anchors.margins: recentCard.padding
                    spacing: Theme.spaceM

                    Text {
                        Layout.fillWidth: true
                        text: qsTranslate("AnalyticsWidget", "Recent Entries")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.headingSize
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
                    }

                    EmptyState {
                        visible: MainBridge.analyticsBridge.recentEntries.length === 0
                        Layout.fillWidth: true
                        message: qsTranslate("AnalyticsWidget", "No recent mood entries yet. Log how you feel to see your mood timeline here.")
                        iconSource: "qrc:/icons/analytics.svg"
                        actionText: qsTranslate("AnalyticsWidget", "Log a mood")
                        onActionClicked: MainBridge.navigateTo(1)
                    }

                    ColumnLayout {
                        visible: MainBridge.analyticsBridge.recentEntries.length > 0
                        Layout.fillWidth: true
                        spacing: Theme.spaceS
                        Accessible.role: Accessible.List
                        Accessible.name: qsTranslate("AnalyticsWidget", "Recent mood entries")

                        Repeater {
                            model: MainBridge.analyticsBridge.recentEntries.slice(0, 8)

                            delegate: Rectangle {
                                id: recentRow
                                required property var modelData

                                Layout.fillWidth: true
                                implicitHeight: recentEntryLayout.implicitHeight + Theme.spaceM * 2
                                radius: 10
                                color: recentMouse.containsMouse ? Theme.alpha(Theme.surface1, 0.55) : Theme.mantle
                                border.width: 1
                                border.color: Theme.alpha(Theme.surface1, 0.55)
                                activeFocusOnTab: true
                                Accessible.role: Accessible.Button
                                Accessible.name: recentRow.modelData.label + " " + recentRow.modelData.dateTimeText

                                Behavior on color { ColorAnimation { duration: Theme.durationFast } }

                                Keys.onReturnPressed: MainBridge.navigateTo(1)
                                Keys.onSpacePressed: MainBridge.navigateTo(1)

                                ColumnLayout {
                                    id: recentEntryLayout
                                    anchors.fill: parent
                                    anchors.margins: Theme.spaceM
                                    spacing: Theme.spaceS

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: Theme.spaceS

                                        Text {
                                            text: recentRow.modelData.emoji
                                            color: Theme.text
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.headingSize
                                        }

                                        Text {
                                            Layout.fillWidth: true
                                            text: recentRow.modelData.label
                                            color: Theme.text
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.bodySize
                                            font.weight: Font.DemiBold
                                            wrapMode: Text.WordWrap
                                        }

                                        Text {
                                            text: recentRow.modelData.dateTimeText
                                            color: Theme.text
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.smallSize
                                        }
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        visible: text.length > 0
                                        text: recentRow.modelData.note
                                        color: Theme.text
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.bodySize
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                MouseArea {
                                    id: recentMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: MainBridge.navigateTo(1)
                                }
                            }
                        }
                    }
                }
            }
        }

        Component {
            id: streakSection
            AppCard {
                id: milestonesCard

                implicitHeight: milestonesLayout.implicitHeight + padding * 2
                padding: Theme.spaceM

                ColumnLayout {
                    id: milestonesLayout
                    anchors.fill: parent
                    anchors.margins: milestonesCard.padding
                    spacing: Theme.spaceS

                    Text {
                        Layout.fillWidth: true
                        text: qsTranslate("AnalyticsWidget", "Streak milestones")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.headingSize
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        Repeater {
                            model: page.streakMilestones

                            delegate: Rectangle {
                                id: badge
                                required property var modelData

                                readonly property bool earned: MainBridge.analyticsBridge.longestStreak >= badge.modelData.days

                                width: badgeText.implicitWidth + 22
                                height: 34
                                radius: height / 2
                                color: badge.earned ? Theme.accentSoft : Theme.alpha(Theme.surface1, 0.35)
                                border.width: badge.earned ? 2 : 1
                                border.color: badge.earned ? Theme.accent : Theme.surface1

                                Behavior on color { ColorAnimation { duration: Theme.durationFast } }

                                Text {
                                    id: badgeText
                                    anchors.centerIn: parent
                                    text: (badge.earned ? badge.modelData.emoji : "🔒") + " " + badge.modelData.days + "d"
                                    color: badge.earned ? Theme.text : Theme.subtext
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.bodySize
                                    font.weight: badge.earned ? Font.DemiBold : Font.Normal
                                }
                            }
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        text: qsTranslate("AnalyticsWidget", "Check in daily to grow your streak. Missing a day does not erase your progress. Your longest streak is kept.")
                        color: Theme.subtext
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.smallSize
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }

    }
}
