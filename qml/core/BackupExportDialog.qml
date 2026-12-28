pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts

AppDialog {
    id: root

    property string destinationPath: ""
    property string errorText: ""

    title: qsTranslate("MainWindow", "Export Encrypted Vault Backup")
    preferredWidth: 560
    dismissible: !MainBridge.backupBusy

    onAboutToShow: {
        destinationPath = MainBridge.defaultBackupPath();
        errorText = "";
    }
    onClosed: {
        errorText = "";
    }

    Connections {
        target: MainBridge
        function onExportFinished(ok, message) {
            if (!root.opened) {
                return;
            }
            if (ok) {
                root.close();
                MainBridge.showMessage(qsTranslate("MainWindow", "Backup Exported"), message);
            } else {
                root.errorText = message;
            }
        }
    }

    FileDialog {
        id: exportFileDialog
        title: qsTranslate("MainWindow", "Export Encrypted Vault Backup")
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
            text: qsTranslate("MainWindow", "Export an exact encrypted copy of the open vault. The backup uses the same passphrase as this vault and can be restored on this or another computer.")
            color: Theme.subtext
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
                    text: root.destinationPath
                    accessibleText: qsTranslate("MainWindow", "Backup destination file")
                }

                AppButton {
                    text: qsTranslate("MainWindow", "Choose File.")
                    enabled: !MainBridge.backupBusy
                    onClicked: exportFileDialog.open()
                }
            }
        }

        AppProgressBar {
            Layout.fillWidth: true
            visible: MainBridge.backupBusy
            indeterminate: true
            accessibleText: qsTranslate("MainWindow", "Backup export progress")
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
                text: qsTranslate("MainWindow", "Export Backup")
                primary: true
                enabled: !MainBridge.backupBusy && root.destinationPath.length > 0
                onClicked: {
                    root.errorText = "";
                    MainBridge.exportBackup(root.destinationPath);
                }
            }
        }
    }
}
