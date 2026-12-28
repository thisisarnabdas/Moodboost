pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts

AppDialog {
    id: root

    property string sourcePath: ""
    property string destinationPath: ""
    property string errorText: ""
    readonly property bool replacingOpenVault: MainBridge.unlocked

    title: qsTranslate("MainWindow", "Import Encrypted Backup")
    preferredWidth: 580
    dismissible: !MainBridge.backupBusy

    onAboutToShow: {
        sourcePath = "";
        destinationPath = replacingOpenVault ? "" : MainBridge.defaultVaultPath();
        errorText = "";
        confirmCheck.checked = false;
        passField.clear();
    }
    onClosed: {
        errorText = "";
        passField.clear();
    }

    Connections {
        target: MainBridge
        function onImportFinished(ok, message) {
            if (!root.opened) {
                return;
            }
            if (ok) {
                root.close();
                MainBridge.showMessage(qsTranslate("MainWindow", "Import Complete"), message);
            } else {
                root.errorText = message;
            }
        }
    }

    FileDialog {
        id: importSourceDialog
        title: qsTranslate("MainWindow", "Select Encrypted Vault Backup")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTranslate("MainWindow", "Moodboost Encrypted Vault (*.jwe)"), qsTranslate("MainWindow", "All Files (*)")]
        onAccepted: root.sourcePath = MainBridge.localPath(selectedFile)
    }

    FileDialog {
        id: importDestinationDialog
        title: qsTranslate("MainWindow", "Choose Destination Vault File")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "jwe"
        nameFilters: [qsTranslate("MainWindow", "Moodboost Encrypted Vault (*.jwe)"), qsTranslate("MainWindow", "All Files (*)")]
        selectedFile: MainBridge.urlForPath(root.destinationPath)
        onAccepted: root.destinationPath = MainBridge.localPath(selectedFile)
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceM

        Text {
            Layout.fillWidth: true
            text: root.replacingOpenVault
                  ? qsTranslate("MainWindow", "Importing a backup will verify its integrity and replace all data in the currently open vault. The backup's passphrase becomes the vault passphrase. Continue?")
                  : qsTranslate("MainWindow", "Restore an encrypted .jwe backup into a vault file, then unlock it. The restored vault keeps the backup's passphrase.")
            color: root.replacingOpenVault ? Theme.peach : Theme.subtext
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            wrapMode: Text.WordWrap
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 6

            Text {
                text: qsTranslate("MainWindow", "Backup file:")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                font.weight: Font.Medium
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spaceS

                AppTextField {
                    Layout.fillWidth: true
                    readOnly: true
                    text: root.sourcePath
                    placeholderText: qsTranslate("MainWindow", "Select a .jwe backup file")
                    accessibleText: qsTranslate("MainWindow", "Backup source file")
                }

                AppButton {
                    text: qsTranslate("MainWindow", "Choose File…")
                    enabled: !MainBridge.backupBusy
                    onClicked: importSourceDialog.open()
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            visible: !root.replacingOpenVault
            spacing: 6

            Text {
                text: qsTranslate("MainWindow", "Destination vault file:")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                font.weight: Font.Medium
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spaceS

                AppTextField {
                    Layout.fillWidth: true
                    readOnly: true
                    text: root.destinationPath
                    accessibleText: qsTranslate("MainWindow", "Destination vault file")
                }

                AppButton {
                    text: qsTranslate("MainWindow", "Choose File…")
                    enabled: !MainBridge.backupBusy
                    onClicked: importDestinationDialog.open()
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 6

            Text {
                Layout.fillWidth: true
                text: qsTranslate("MainWindow", "Enter the passphrase for this .jwe backup file:")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
            }

            PassphraseField {
                id: passField
                Layout.fillWidth: true
                Layout.preferredHeight: 44
                placeholder: qsTranslate("MainWindow", "Vault passphrase")
                enabled: !MainBridge.backupBusy
                fontFamily: Theme.fontFamily
                fontPixelSize: Theme.bodySize
                textColor: Theme.text
                mutedColor: Theme.subtext
                backgroundColor: Theme.surface0
                borderColor: Theme.surface1
                accentColor: Theme.accent
                Accessible.name: qsTranslate("MainWindow", "Backup passphrase")
            }
        }

        AppCheckBox {
            id: confirmCheck
            Layout.fillWidth: true
            visible: root.replacingOpenVault
            text: qsTranslate("MainWindow", "I understand this replaces all data in the currently open vault.")
            enabled: !MainBridge.backupBusy
            accessibleText: qsTranslate("MainWindow", "Confirm replacing the current vault")
        }

        AppProgressBar {
            Layout.fillWidth: true
            visible: MainBridge.backupBusy
            indeterminate: true
            accessibleText: qsTranslate("MainWindow", "Backup import progress")
        }

        Text {
            Layout.fillWidth: true
            visible: root.errorText.length > 0
            text: root.errorText
            color: Theme.red
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceS

            Item { Layout.fillWidth: true }

            AppButton {
                text: qsTranslate("MainWindow", "Cancel")
                enabled: !MainBridge.backupBusy
                onClicked: root.close()
            }

            AppButton {
                text: qsTranslate("MainWindow", "Import Backup")
                primary: true
                enabled: !MainBridge.backupBusy
                         && root.sourcePath.length > 0
                         && (root.replacingOpenVault ? confirmCheck.checked : root.destinationPath.length > 0)
                         && passField.hasText
                onClicked: {
                    root.errorText = "";
                    MainBridge.importBackup(root.sourcePath, root.destinationPath, passField, root.replacingOpenVault);
                }
            }
        }
    }
}
