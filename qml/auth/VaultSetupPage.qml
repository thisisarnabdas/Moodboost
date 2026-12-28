pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root

    color: Theme.base

    function tryCreate() {
        MainBridge.vaultSetupBridge.createVault(firstField, confirmField, displayNameField.text)
    }

    Connections {
        target: MainBridge.vaultSetupBridge
        function onBusyChanged() {
            if (!MainBridge.vaultSetupBridge.busy && MainBridge.vaultSetupBridge.error.length > 0) {
                firstField.forceActiveFocus()
            }
        }
        function onFormReset() {
            displayNameField.text = ""
            firstField.clear()
            confirmField.clear()
            displayNameField.forceActiveFocus()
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
                text: qsTranslate("VaultSetupWidget", "Create Moodboost Vault")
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
                text: MainBridge.vaultSetupBridge.vaultPath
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

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: warningText.implicitHeight + Theme.spaceM * 2
                        radius: Theme.inputRadius
                        color: Theme.peachSoft
                        border.width: 1
                        border.color: Theme.alpha(Theme.peach, 0.35)

                        Text {
                            id: warningText
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.leftMargin: Theme.spaceM
                            anchors.rightMargin: Theme.spaceM
                            anchors.topMargin: Theme.spaceM
                            text: qsTranslate("VaultSetupWidget", "There is no password recovery. Losing your master password permanently locks your vault, so please keep an encrypted backup.")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            wrapMode: Text.WordWrap
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        Text {
                            Layout.fillWidth: true
                            text: qsTranslate("VaultSetupWidget", "Display Name (optional):")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            wrapMode: Text.WordWrap
                        }

                        AppTextField {
                            id: displayNameField
                            Layout.fillWidth: true
                            placeholderText: qsTranslate("VaultSetupWidget", "Optional greeting name")
                            accessibleText: qsTranslate("VaultSetupWidget", "Display name")
                            enabled: !MainBridge.vaultSetupBridge.busy
                            focus: true
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        Text {
                            Layout.fillWidth: true
                            text: qsTranslate("VaultSetupWidget", "Enter Password:")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            wrapMode: Text.WordWrap
                        }

                        PassphraseField {
                            id: firstField
                            Layout.fillWidth: true
                            Layout.preferredHeight: Theme.inputMinHeight
                            placeholder: qsTranslate("VaultSetupWidget", "Minimum 10 characters")
                            fontFamily: Theme.fontFamily
                            fontPixelSize: Theme.bodySize
                            textColor: Theme.text
                            mutedColor: Theme.subtext
                            backgroundColor: Theme.surface0
                            borderColor: Theme.surface1
                            accentColor: Theme.accent
                            enabled: !MainBridge.vaultSetupBridge.busy
                            Accessible.role: Accessible.EditableText
                            Accessible.name: qsTranslate("VaultSetupWidget", "Minimum 10 characters")
                            onEdited: MainBridge.vaultSetupBridge.validateFields(firstField, confirmField)
                        }

                        AppProgressBar {
                            Layout.fillWidth: true
                            from: 0
                            to: 100
                            value: MainBridge.vaultSetupBridge.strengthScore
                            indeterminate: false
                            accessibleText: qsTranslate("VaultSetupWidget", "Passphrase strength meter")
                        }

                        Text {
                            Layout.fillWidth: true
                            text: MainBridge.vaultSetupBridge.strengthText
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            wrapMode: Text.WordWrap
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        Text {
                            Layout.fillWidth: true
                            text: qsTranslate("VaultSetupWidget", "Repeat Password:")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            wrapMode: Text.WordWrap
                        }

                        PassphraseField {
                            id: confirmField
                            Layout.fillWidth: true
                            Layout.preferredHeight: Theme.inputMinHeight
                            placeholder: qsTranslate("VaultSetupWidget", "Repeat master password")
                            fontFamily: Theme.fontFamily
                            fontPixelSize: Theme.bodySize
                            textColor: Theme.text
                            mutedColor: Theme.subtext
                            backgroundColor: Theme.surface0
                            borderColor: Theme.surface1
                            accentColor: Theme.accent
                            enabled: !MainBridge.vaultSetupBridge.busy
                            Accessible.role: Accessible.EditableText
                            Accessible.name: qsTranslate("VaultSetupWidget", "Repeat master password")
                            onEdited: MainBridge.vaultSetupBridge.validateFields(firstField, confirmField)
                            onSubmitRequested: root.tryCreate()
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: MainBridge.vaultSetupBridge.error.length > 0
                        text: MainBridge.vaultSetupBridge.error
                        color: Theme.red
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        wrapMode: Text.WordWrap
                        Accessible.role: Accessible.AlertMessage
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS
                        visible: MainBridge.vaultSetupBridge.busy

                        Text {
                            Layout.fillWidth: true
                            text: qsTranslate("VaultSetupWidget", "Deriving encryption key and initializing your encrypted vault…")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            wrapMode: Text.WordWrap
                        }

                        AppProgressBar {
                            Layout.fillWidth: true
                            indeterminate: true
                            accessibleText: qsTranslate("VaultSetupWidget", "Creating Vault")
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        Item { Layout.fillWidth: true }

                        AppButton {
                            text: qsTranslate("VaultSetupWidget", "Create Vault")
                            primary: true
                            enabled: !MainBridge.vaultSetupBridge.busy && MainBridge.vaultSetupBridge.canCreate
                            accessibleText: qsTranslate("VaultSetupWidget", "Create Encrypted Vault")
                            onClicked: root.tryCreate()
                        }

                        AppButton {
                            text: qsTranslate("VaultSetupWidget", "Close")
                            enabled: !MainBridge.vaultSetupBridge.busy
                            accessibleText: qsTranslate("VaultSetupWidget", "Cancel vault creation and return to Welcome screen")
                            onClicked: MainBridge.showWelcomeScreen()
                        }
                    }
                }
            }
        }
    }

    Component.onCompleted: {
        displayNameField.text = ""
        firstField.clear()
        confirmField.clear()
        MainBridge.vaultSetupBridge.resetForm()
        displayNameField.forceActiveFocus()
    }
}
