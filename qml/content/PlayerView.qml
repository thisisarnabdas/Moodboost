pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtMultimedia

ColumnLayout {
    id: root

    required property PlayerBridge playerBridge

    property bool fullscreen: false
    readonly property bool videoActive: playerBridge.isVideo && playerBridge.hasMedia

    spacing: Theme.spaceS

    Component {
        id: videoOutputComponent

        VideoOutput {
            id: videoOut
            anchors.fill: parent
            fillMode: VideoOutput.PreserveAspectFit
            Component.onCompleted: {
                if (root.playerBridge)
                    root.playerBridge.attachVideoOutput(videoOut)
            }
            Component.onDestruction: {
                if (root.playerBridge)
                    root.playerBridge.detachVideoOutput(videoOut)
            }
        }
    }

    component SeekSlider: AppSlider {
        id: seek

        required property PlayerBridge playerBridge

        property bool userSeeking: false
        property real seekValue: 0

        accessibleText: qsTranslate("PlayerWidget", "Media seek slider")
        enabled: playerBridge.durationMs > 0
        from: 0
        to: Math.max(1, playerBridge.durationMs)
        value: userSeeking ? seekValue : Math.min(playerBridge.positionMs, to)

        onPressedChanged: {
            if (pressed) {
                userSeeking = true
                seekValue = value
            } else if (userSeeking) {
                userSeeking = false
                playerBridge.seek(Math.round(seekValue))
            }
        }

        onMoved: {
            if (pressed) {
                seekValue = value
            } else {
                playerBridge.seek(Math.round(value))
            }
        }
    }

    component VolumeSlider: AppSlider {
        id: volumeSlider

        required property PlayerBridge playerBridge

        accessibleText: qsTranslate("PlayerWidget", "Media volume")
        Layout.preferredWidth: 100
        from: 0
        to: 100
        stepSize: 1
        value: Math.round(playerBridge.volume * 100)

        onMoved: playerBridge.setVolume(value / 100.0)
    }

    Connections {
        target: root.playerBridge

        function onIsVideoChanged() {
            if (!root.playerBridge.isVideo)
                root.fullscreen = false
        }

        function onHasMediaChanged() {
            if (!root.playerBridge.hasMedia)
                root.fullscreen = false
        }
    }

    Text {
        Layout.fillWidth: true
        text: root.playerBridge.title
        color: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.bodySize
        font.weight: Font.DemiBold
        wrapMode: Text.WordWrap
    }

    Rectangle {
        visible: root.videoActive
        Layout.fillWidth: true
        Layout.preferredHeight: Math.max(220, Math.round(width * 9 / 16))
        radius: Theme.buttonRadius
        color: Theme.crust
        clip: true

        Loader {
            anchors.fill: parent
            active: root.videoActive && !root.fullscreen
            sourceComponent: videoOutputComponent
        }

        Text {
            visible: root.fullscreen
            anchors.centerIn: parent
            text: qsTranslate("PlayerWidget", "Fullscreen")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
        }
    }

    SeekSlider {
        Layout.fillWidth: true
        playerBridge: root.playerBridge
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceS

        AppButton {
            text: root.playerBridge.playing
                  ? qsTranslate("PlayerWidget", "Pause")
                  : qsTranslate("PlayerWidget", "Play")
            accessibleText: qsTranslate("PlayerWidget", "Play or pause media")
            onClicked: root.playerBridge.togglePlayPause()
        }

        Text {
            text: root.playerBridge.timeText
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
        }

        Item {
            Layout.fillWidth: true
        }

        Text {
            text: qsTranslate("PlayerWidget", "Volume:")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
        }

        VolumeSlider {
            playerBridge: root.playerBridge
        }

        AppButton {
            visible: root.playerBridge.isVideo
            text: root.fullscreen
                  ? qsTranslate("PlayerWidget", "Exit Fullscreen")
                  : qsTranslate("PlayerWidget", "Fullscreen")
            accessibleText: qsTranslate("PlayerWidget", "Toggle fullscreen video")
            onClicked: root.fullscreen = !root.fullscreen
        }
    }

    Window {
        id: fullscreenWindow

        visibility: (root.fullscreen && root.videoActive) ? Window.FullScreen : Window.Hidden
        title: root.playerBridge.title
        color: Theme.crust

        onClosing: function(close) {
            root.fullscreen = false
            close.accepted = true
        }

        Item {
            anchors.fill: parent
            focus: true

            Shortcut {
                sequences: [StandardKey.Cancel]
                onActivated: root.fullscreen = false
            }

            Loader {
                anchors.fill: parent
                active: root.fullscreen && root.videoActive
                sourceComponent: videoOutputComponent
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: fullscreenControls.implicitHeight + Theme.spaceM * 2
                color: Theme.alpha(Theme.mantle, 0.88)

                ColumnLayout {
                    id: fullscreenControls
                    anchors.fill: parent
                    anchors.margins: Theme.spaceM
                    spacing: Theme.spaceS

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        Text {
                            Layout.fillWidth: true
                            text: root.playerBridge.title
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.headingSize
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }

                        AppButton {
                            text: root.playerBridge.playing
                                  ? qsTranslate("PlayerWidget", "Pause")
                                  : qsTranslate("PlayerWidget", "Play")
                            accessibleText: qsTranslate("PlayerWidget", "Play or pause media")
                            onClicked: root.playerBridge.togglePlayPause()
                        }

                        AppButton {
                            text: qsTranslate("PlayerWidget", "Exit Fullscreen")
                            accessibleText: qsTranslate("PlayerWidget", "Toggle fullscreen video")
                            onClicked: root.fullscreen = false
                        }
                    }

                    SeekSlider {
                        Layout.fillWidth: true
                        playerBridge: root.playerBridge
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        Text {
                            text: root.playerBridge.timeText
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                        }

                        Item {
                            Layout.fillWidth: true
                        }

                        Text {
                            text: qsTranslate("PlayerWidget", "Volume:")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                        }

                        VolumeSlider {
                            playerBridge: root.playerBridge
                        }
                    }
                }
            }
        }
    }
}
