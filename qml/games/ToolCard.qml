pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

AppCard {
    id: root

    property string iconSource: ""
    property string title: ""
    property string subtitle: ""
    property string buttonText: ""
    property string buttonAccessibleText: ""

    signal activated()

    implicitWidth: 260
    implicitHeight: content.implicitHeight + padding * 2
    padding: Theme.cardPadding

    ColumnLayout {
        id: content
        anchors.fill: parent
        anchors.margins: root.padding
        spacing: Theme.spaceS

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceS

            AppIcon {
                source: root.iconSource
                color: Theme.accent
                Layout.preferredWidth: 22
                Layout.preferredHeight: 22
                Accessible.ignored: true
            }

            Text {
                Layout.fillWidth: true
                text: root.title
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.headingSize
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
            }
        }

        Text {
            Layout.fillWidth: true
            Layout.fillHeight: true
            text: root.subtitle
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            wrapMode: Text.WordWrap
        }

        AppButton {
            Layout.alignment: Qt.AlignLeft
            text: root.buttonText
            accessibleText: root.buttonAccessibleText.length > 0
                            ? root.buttonAccessibleText
                            : (root.title.length > 0 ? root.title + ": " + root.buttonText : root.buttonText)
            onClicked: root.activated()
        }
    }
}
