pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

AppDialog {
    id: root

    preferredWidth: 480
    showCloseButton: false

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceM

        Text {
            Layout.fillWidth: true
            text: MainBridge.messageTitle
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.dialogTitleSize
            font.weight: Font.DemiBold
            wrapMode: Text.WordWrap
        }

        Text {
            Layout.fillWidth: true
            text: MainBridge.messageText
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            wrapMode: Text.WordWrap
            lineHeight: 1.35
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceS

            Item { Layout.fillWidth: true }

            AppButton {
                text: qsTranslate("MainWindow", "Close")
                primary: true
                accessibleText: qsTranslate("AppDialog", "Close dialog")
                onClicked: root.close()
            }
        }
    }
}
