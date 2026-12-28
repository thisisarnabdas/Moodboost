pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs

Rectangle {
    id: root

    color: Theme.base

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.alpha(Theme.accent, 0.07) }
            GradientStop { position: 0.5; color: Theme.alpha(Theme.accent, 0.0) }
            GradientStop { position: 1.0; color: Theme.alpha(Theme.base, 0.0) }
        }
    }

    PageScroll {
        anchors.fill: parent

        ColumnLayout {
            Layout.fillWidth: true
            Layout.maximumWidth: 660
            Layout.alignment: Qt.AlignHCenter
            spacing: Theme.spaceM

            Image {
                Layout.alignment: Qt.AlignHCenter
                source: "qrc:/icons/app_logo.png"
                sourceSize.width: 68
                sourceSize.height: 68
                fillMode: Image.PreserveAspectFit
                Accessible.role: Accessible.Graphic
                Accessible.name: qsTranslate("WelcomeWidget", "Moodboost logo")
            }

            Text {
                Layout.fillWidth: true
                text: qsTranslate("WelcomeWidget", "Welcome to Moodboost")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.titleSize
                font.weight: Font.DemiBold
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                Accessible.role: Accessible.Heading
            }

            Text {
                Layout.fillWidth: true
                text: qsTranslate("WelcomeWidget", "Private, encrypted mood journal and wellness vault")
                color: Theme.subtext
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }

            AppCard {
                id: card
                Layout.fillWidth: true
                Layout.topMargin: Theme.spaceS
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

                    AppButton {
                        id: openExistingButton
                        Layout.fillWidth: true
                        text: qsTranslate("WelcomeWidget", "Open existing vault…")
                        primary: true
                        focus: true
                        accessibleText: qsTranslate("WelcomeWidget", "Open an existing Moodboost encrypted vault file")
                        onClicked: {
                            openExistingDialog.currentFolder = MainBridge.urlForPath(MainBridge.dataDirectory())
                            openExistingDialog.open()
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        AppButton {
                            Layout.fillWidth: true
                            text: qsTranslate("WelcomeWidget", "Create new vault…")
                            accessibleText: qsTranslate("WelcomeWidget", "Create a new Moodboost encrypted vault")
                            onClicked: {
                                createNewDialog.currentFolder = MainBridge.urlForPath(MainBridge.dataDirectory())
                                createNewDialog.selectedFile = MainBridge.urlForPath(MainBridge.defaultVaultPath())
                                createNewDialog.open()
                            }
                        }

                        AppButton {
                            Layout.fillWidth: true
                            text: qsTranslate("WelcomeWidget", "Import backup…")
                            accessibleText: qsTranslate("WelcomeWidget", "Restore from an encrypted .jwe backup file")
                            onClicked: MainBridge.requestBackupImport()
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        Layout.topMargin: Theme.spaceS
                        visible: MainBridge.welcomeBridge.recentVaults.length > 0
                        text: qsTranslate("WelcomeWidget", "Recent Vaults:")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
                        Accessible.role: Accessible.Heading
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS
                        visible: MainBridge.welcomeBridge.recentVaults.length > 0
                        Accessible.role: Accessible.List
                        Accessible.name: qsTranslate("WelcomeWidget", "Recently opened Moodboost vaults")

                        Repeater {
                            model: MainBridge.welcomeBridge.recentVaults

                            delegate: AppButton {
                                required property var modelData

                                Layout.fillWidth: true
                                text: modelData.name
                                tooltip: modelData.location
                                accessibleText: qsTranslate("WelcomeWidget", "Open recent vault %1").arg(modelData.location)
                                onClicked: MainBridge.openVaultFile(modelData.path)
                            }
                        }
                    }
                }
            }
        }
    }

    FileDialog {
        id: openExistingDialog
        title: qsTranslate("MainWindow", "Open Existing Moodboost Vault")
        fileMode: FileDialog.OpenFile
        nameFilters: [
            qsTranslate("MainWindow", "Moodboost Encrypted Vault (*.jwe)"),
            qsTranslate("MainWindow", "All Files (*)")
        ]
        onAccepted: MainBridge.openVaultFile(MainBridge.localPath(openExistingDialog.selectedFile))
    }

    FileDialog {
        id: createNewDialog
        title: qsTranslate("MainWindow", "Create New Moodboost Vault")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "jwe"
        nameFilters: [
            qsTranslate("MainWindow", "Moodboost Encrypted Vault (*.jwe)")
        ]
        onAccepted: MainBridge.createNewVaultAt(MainBridge.localPath(createNewDialog.selectedFile))
    }

    Component.onCompleted: {
        MainBridge.welcomeBridge.refreshRecentVaults()
        openExistingButton.forceActiveFocus()
    }
}
