pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

Item {
    id: root

    required property string message
    property string iconSource: ""
    property string actionText: ""
    property string secondaryText: ""
    signal actionClicked()
    signal secondaryClicked()

    implicitWidth: column.implicitWidth
    implicitHeight: column.implicitHeight

    ColumnLayout {
        id: column
        anchors.centerIn: parent
        width: Math.min(root.width > 0 ? root.width : 480, 480)
        spacing: Theme.spaceM

        AppIcon {
            visible: root.iconSource.length > 0
            source: root.iconSource
            color: Theme.subtext
            Layout.preferredWidth: 36
            Layout.preferredHeight: 36
            Layout.alignment: Qt.AlignHCenter
        }

        Text {
            Layout.fillWidth: true
            text: root.message
            color: Theme.subtext
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
        }

        AppButton {
            visible: root.actionText.length > 0
            Layout.alignment: Qt.AlignHCenter
            text: root.actionText
            onClicked: root.actionClicked()
        }

        AppButton {
            visible: root.secondaryText.length > 0
            Layout.alignment: Qt.AlignHCenter
            text: root.secondaryText
            quiet: true
            onClicked: root.secondaryClicked()
        }
    }
}
