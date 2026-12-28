pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

AppDialog {
    id: root

    property string message: ""
    property string confirmText: qsTranslate("AppDialog", "OK")
    property string cancelText: qsTranslate("AppDialog", "Cancel")
    property bool showCancel: true

    signal confirmed()
    signal cancelled()

    preferredWidth: 440

    Text {
        Layout.fillWidth: true
        text: root.message
        color: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.bodySize
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceS

        Item {
            Layout.fillWidth: true
        }

        AppButton {
            visible: root.showCancel
            text: root.cancelText
            onClicked: {
                root.close()
                root.cancelled()
            }
        }

        AppButton {
            text: root.confirmText
            primary: true
            onClicked: {
                root.close()
                root.confirmed()
            }
        }
    }
}
