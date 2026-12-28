pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import App.Companion

Item {
    id: root

    // Chat view supplied by the parent as default children.
    default property alias chatContent: readyHost.data

    // Theme values are injected by the embedding page so this module stays
    // self-contained (no dependency on the Moodboost QML module).
    property color pageColor: systemPalette.window
    property color cardColor: systemPalette.base
    property color borderColor: systemPalette.mid
    property color textColor: systemPalette.windowText
    property color accentColor: systemPalette.highlight
    property color onAccentColor: systemPalette.highlightedText
    property string fontFamily: ""
    property int bodySize: 14
    property int headingSize: Math.round(root.bodySize * 1.29)
    property int cardRadius: 16
    property int buttonRadius: 10
    property int buttonMinHeight: 40
    property int focusRingWidth: 2
    property int spaceS: 8
    property int spaceM: 16
    property int spaceL: 24

    SystemPalette {
        id: systemPalette
        colorGroup: SystemPalette.Active
    }

    readonly property bool ready: AiCompanion.status === AiCompanion.Ready

    // Normal chat interface; only visible once the companion is downloaded
    // and verified.
    Item {
        id: readyHost
        anchors.fill: parent
        visible: root.ready
    }

    // Minimal download gate. Contains ONLY the required prompt/status text,
    // progress bar, and a single action button.
    Rectangle {
        id: gate
        anchors.fill: parent
        visible: !root.ready
        color: root.pageColor

        Rectangle {
            id: card
            anchors.centerIn: parent
            width: Math.min(parent.width - root.spaceL * 2, 420)
            height: gateColumn.implicitHeight + root.spaceL * 2
            radius: root.cardRadius
            color: root.cardColor
            border.width: 1
            border.color: root.borderColor

            ColumnLayout {
                id: gateColumn
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: root.spaceL
                anchors.rightMargin: root.spaceL
                spacing: root.spaceM

                Text {
                    objectName: "companionGatePrompt"
                    Layout.fillWidth: true
                    visible: AiCompanion.status === AiCompanion.NotDownloaded
                             || AiCompanion.status === AiCompanion.Error
                    text: qsTr("Download AI companion for chat (English only)")
                    color: root.textColor
                    font.family: root.fontFamily
                    font.pixelSize: root.headingSize
                    font.weight: Font.DemiBold
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }

                Text {
                    objectName: "companionGateError"
                    Layout.fillWidth: true
                    visible: AiCompanion.status === AiCompanion.Error
                             && AiCompanion.errorMessage.length > 0
                    text: AiCompanion.errorMessage
                    color: root.textColor
                    font.family: root.fontFamily
                    font.pixelSize: root.bodySize
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }

                Text {
                    objectName: "companionGateStatus"
                    Layout.fillWidth: true
                    visible: AiCompanion.status === AiCompanion.Paused
                             || AiCompanion.status === AiCompanion.WaitingForNetwork
                    text: AiCompanion.status === AiCompanion.Paused
                          ? qsTr("Download paused. It will continue where it left off.")
                          : qsTr("Connection lost. Download will resume automatically.")
                    color: root.textColor
                    font.family: root.fontFamily
                    font.pixelSize: root.bodySize
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }

                ProgressBar {
                    objectName: "companionGateProgress"
                    Layout.fillWidth: true
                    visible: AiCompanion.status === AiCompanion.Downloading
                             || AiCompanion.status === AiCompanion.Verifying
                             || AiCompanion.status === AiCompanion.Paused
                             || AiCompanion.status === AiCompanion.WaitingForNetwork
                    from: 0
                    to: 1
                    value: AiCompanion.downloadProgress
                    indeterminate: AiCompanion.status === AiCompanion.Verifying
                    Accessible.name: qsTr("Download progress")
                }

                Text {
                    objectName: "companionGatePercent"
                    Layout.fillWidth: true
                    visible: AiCompanion.status === AiCompanion.Downloading
                             || AiCompanion.status === AiCompanion.Paused
                             || AiCompanion.status === AiCompanion.WaitingForNetwork
                    text: qsTr("%1%").arg(Math.round(AiCompanion.downloadProgress * 100))
                    color: root.textColor
                    font.family: root.fontFamily
                    font.pixelSize: root.bodySize
                    horizontalAlignment: Text.AlignHCenter
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }

                Button {
                    id: pauseResumeButton
                    objectName: "companionGatePauseResume"
                    Layout.alignment: Qt.AlignHCenter
                    Layout.minimumHeight: root.buttonMinHeight
                    visible: AiCompanion.status === AiCompanion.Downloading
                             || AiCompanion.status === AiCompanion.Paused
                             || AiCompanion.status === AiCompanion.WaitingForNetwork
                    text: AiCompanion.status === AiCompanion.Paused
                          ? qsTr("Resume") : qsTr("Pause")
                    hoverEnabled: true
                    focusPolicy: Qt.StrongFocus
                    font.family: root.fontFamily
                    font.pixelSize: root.bodySize
                    font.weight: Font.Medium
                    Accessible.role: Accessible.Button
                    Accessible.name: text
                    onClicked: {
                        if (AiCompanion.status === AiCompanion.Paused) {
                            AiCompanion.resumeDownload();
                        } else {
                            AiCompanion.pauseDownload();
                        }
                    }
                    contentItem: Text {
                        text: pauseResumeButton.text
                        color: root.textColor
                        font: pauseResumeButton.font
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: root.buttonRadius
                        color: "transparent"
                        border.width: 1
                        border.color: root.borderColor
                    }
                    HoverHandler {
                        cursorShape: Qt.PointingHandCursor
                    }
                }

                Button {
                    id: actionButton
                    objectName: "companionGateAction"
                    Layout.alignment: Qt.AlignHCenter
                    Layout.minimumHeight: root.buttonMinHeight
                    Layout.preferredHeight: root.buttonMinHeight
                    Layout.preferredWidth: Math.max(180, Math.ceil(labelMetrics.advanceWidth) + 40)
                    readonly property bool busyState: AiCompanion.status === AiCompanion.Downloading
                                                      || AiCompanion.status === AiCompanion.Verifying
                                                      || AiCompanion.status === AiCompanion.Paused
                                                      || AiCompanion.status === AiCompanion.WaitingForNetwork
                    text: busyState ? qsTr("Cancel") : qsTr("Download for chatting")
                    hoverEnabled: true
                    focusPolicy: Qt.StrongFocus
                    font.family: root.fontFamily
                    font.pixelSize: root.bodySize
                    font.weight: Font.Medium
                    Accessible.role: Accessible.Button
                    Accessible.name: text
                    Accessible.description: text
                    onClicked: {
                        if (busyState) {
                            AiCompanion.cancelDownload();
                        } else {
                            AiCompanion.startDownload();
                        }
                    }

                    TextMetrics {
                        id: labelMetrics
                        font: actionButton.font
                        text: actionButton.text
                    }

                    contentItem: Text {
                        text: actionButton.text
                        color: root.onAccentColor
                        font: actionButton.font
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }

                    background: Rectangle {
                        radius: root.buttonRadius
                        color: actionButton.pressed
                               ? Qt.darker(root.accentColor, 1.08)
                               : (actionButton.hovered ? Qt.lighter(root.accentColor, 1.06)
                                                       : root.accentColor)
                        border.width: 0

                        Rectangle {
                            visible: actionButton.activeFocus
                            anchors.fill: parent
                            anchors.margins: -3
                            radius: root.buttonRadius + 3
                            color: "transparent"
                            border.width: root.focusRingWidth
                            border.color: root.accentColor
                        }
                    }

                    HoverHandler {
                        cursorShape: Qt.PointingHandCursor
                    }
                }
            }
        }
    }
}
