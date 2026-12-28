pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root

    color: Theme.base

    function doSubmit() {
        MainBridge.unlockBridge.submit(passField)
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.alpha(Theme.accent, 0.07) }
            GradientStop { position: 0.5; color: Theme.alpha(Theme.accent, 0.0) }
            GradientStop { position: 1.0; color: Theme.alpha(Theme.base, 0.0) }
        }
    }

    Connections {
        target: MainBridge.unlockBridge
        function onBusyChanged() {
            if (!MainBridge.unlockBridge.busy && MainBridge.unlockBridge.error.length > 0) {
                passField.forceActiveFocus()
            }
        }
        function onPrepareRequested() {
            passField.clear()
            passField.forceActiveFocus()
        }
    }

    PageScroll {
        anchors.fill: parent

        ColumnLayout {
            Layout.fillWidth: true
            Layout.maximumWidth: 660
            Layout.alignment: Qt.AlignHCenter
            spacing: Theme.spaceS

            Text {
                Layout.fillWidth: true
                text: qsTranslate("UnlockWidget", "Unlock Moodboost Vault")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.titleSize
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
                Accessible.role: Accessible.Heading
            }

            TextEdit {
                Layout.fillWidth: true
                Layout.preferredHeight: contentHeight
                Layout.bottomMargin: Theme.spaceS
                readOnly: true
                selectByMouse: true
                selectByKeyboard: false
                activeFocusOnTab: false
                cursorVisible: false
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.WrapAnywhere
                text: MainBridge.unlockBridge.vaultPath
                color: Theme.subtext
                selectionColor: Theme.accent
                selectedTextColor: Theme.onAccent
                font.family: Theme.fontFamily
                font.pixelSize: Theme.smallSize
                padding: 0
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            AppCard {
                id: card
                Layout.fillWidth: true
                padding: Theme.spaceL
                implicitHeight: cardLayout.implicitHeight + card.padding * 2

                ColumnLayout {
                    id: cardLayout
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.leftMargin: card.padding
                    anchors.rightMargin: card.padding
                    anchors.topMargin: card.padding
                    spacing: Theme.spaceM

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        Text {
                            Layout.fillWidth: true
                            text: qsTranslate("UnlockWidget", "Enter Password:")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            wrapMode: Text.WordWrap
                        }

                        PassphraseField {
                            id: passField
                            Layout.fillWidth: true
                            Layout.preferredHeight: Theme.inputMinHeight
                            placeholder: ""
                            fontFamily: Theme.fontFamily
                            fontPixelSize: Theme.bodySize
                            textColor: Theme.text
                            mutedColor: Theme.subtext
                            backgroundColor: Theme.surface0
                            borderColor: Theme.surface1
                            accentColor: Theme.accent
                            enabled: !MainBridge.unlockBridge.busy
                            focus: true
                            Accessible.role: Accessible.EditableText
                            Accessible.name: qsTranslate("PassphraseInputWidget", "Passphrase input")
                            onSubmitRequested: root.doSubmit()
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        Item { Layout.fillWidth: true }

                        AppButton {
                            text: qsTranslate("UnlockWidget", "Support resources")
                            quiet: true
                            onClicked: MainBridge.openSupportDialog()
                        }
                    }

                    AppProgressBar {
                        Layout.fillWidth: true
                        visible: MainBridge.unlockBridge.busy
                        indeterminate: true
                        accessibleText: qsTranslate("UnlockWidget", "Unlock progress")
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: MainBridge.unlockBridge.statusText.length > 0
                        text: MainBridge.unlockBridge.statusText
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        wrapMode: Text.WordWrap
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: MainBridge.unlockBridge.error.length > 0
                        text: MainBridge.unlockBridge.error
                        color: Theme.red
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        wrapMode: Text.WordWrap
                        Accessible.role: Accessible.AlertMessage
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: Theme.spaceS
                        spacing: Theme.spaceS

                        Item { Layout.fillWidth: true }

                        AppButton {
                            text: qsTranslate("UnlockWidget", "Unlock")
                            primary: true
                            enabled: MainBridge.unlockBridge.canUnlock && !MainBridge.unlockBridge.busy
                            accessibleText: qsTranslate("UnlockWidget", "Unlock Vault")
                            onClicked: root.doSubmit()
                        }

                        AppButton {
                            text: qsTranslate("UnlockWidget", "Close")
                            enabled: !MainBridge.unlockBridge.busy
                            accessibleText: qsTranslate("UnlockWidget", "Close this vault and return to Welcome screen")
                            onClicked: MainBridge.showWelcomeScreen()
                        }
                    }
                }
            }
        }
    }

    Component.onCompleted: {
        MainBridge.unlockBridge.prepareForShow()
        passField.forceActiveFocus()
    }
}
