pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: root

    spacing: Theme.spaceM
    readonly property var breathing: MainBridge.gamesBridge.breathing

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceM

        Text {
            text: qsTranslate("BreathingExerciseWidget", "Pattern:")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
        }

        AppComboBox {
            id: patternCombo
            Layout.preferredWidth: 220
            enabled: !root.breathing.running
            accessibleText: qsTranslate("BreathingExerciseWidget", "Pattern:")
            model: [
                qsTranslate("BreathingExerciseWidget", "Box (4-4-4-4)"),
                qsTranslate("BreathingExerciseWidget", "Calm (4-7-8)")
            ]
            currentIndex: root.breathing.pattern
            onActivated: (index) => root.breathing.setPattern(index)
        }

        Item {
            Layout.fillWidth: true
        }

        AppButton {
            text: root.breathing.running
                  ? qsTranslate("BreathingExerciseWidget", "End Session")
                  : qsTranslate("BreathingExerciseWidget", "Start Session")
            primary: true
            onClicked: root.breathing.toggleSession()
        }
    }

    AppCard {
        id: breathCard
        Layout.fillWidth: true
        implicitHeight: breathColumn.implicitHeight + breathCard.padding * 2

        ColumnLayout {
            id: breathColumn
            anchors.fill: parent
            anchors.margins: breathCard.padding
            spacing: Theme.spaceM

            Text {
                Layout.fillWidth: true
                text: root.breathing.phaseLabel
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.headingSize
                font.weight: Font.DemiBold
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            Text {
                Layout.fillWidth: true
                text: root.breathing.running
                      ? String(root.breathing.secondsRemaining)
                      : qsTranslate("BreathingExerciseWidget", "--")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.metricSize
                font.weight: Font.DemiBold
                horizontalAlignment: Text.AlignHCenter
                Accessible.name: text
            }

            Item {
                id: circleArea
                Layout.fillWidth: true
                Layout.preferredHeight: 320

                readonly property real guideDiameter: Math.max(140, Math.min(width - Theme.spaceL, 300, height - Theme.spaceL))
                readonly property real circleDiameter: guideDiameter * (root.breathing.radiusRatio / 0.88)

                Rectangle {
                    anchors.centerIn: parent
                    width: circleArea.guideDiameter
                    height: width
                    radius: width / 2
                    color: "transparent"
                    border.width: 1
                    border.color: Theme.alpha(Theme.teal, 0.35)
                    Accessible.ignored: true
                }

                Rectangle {
                    anchors.centerIn: parent
                    width: circleArea.circleDiameter
                    height: width
                    radius: width / 2
                    color: Theme.alpha(Theme.teal, 0.22)
                    border.width: 2
                    border.color: Theme.alpha(Theme.teal, 0.6)
                    Accessible.ignored: true

                    Rectangle {
                        anchors.centerIn: parent
                        width: parent.width * 0.68
                        height: width
                        radius: width / 2
                        color: Theme.alpha(Theme.teal, 0.28)
                        Accessible.ignored: true
                    }

                    Rectangle {
                        anchors.centerIn: parent
                        width: parent.width * 0.4
                        height: width
                        radius: width / 2
                        color: Theme.alpha(Theme.teal, 0.34)
                        Accessible.ignored: true
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                visible: root.breathing.completedCycles > 0
                text: qsTranslate("BreathingExerciseWidget", "Cycles completed: %1").arg(root.breathing.completedCycles)
                color: Theme.subtext
                font.family: Theme.fontFamily
                font.pixelSize: Theme.smallSize
                horizontalAlignment: Text.AlignHCenter
            }
        }
    }
}
