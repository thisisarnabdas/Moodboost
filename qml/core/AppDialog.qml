pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Popup {
    id: root

    property string title: ""
    property string subtitle: ""
    property bool showCloseButton: true
    property bool dismissible: true
    property real preferredWidth: 520
    default property alias dialogContent: body.data

    parent: Overlay.overlay
    anchors.centerIn: Overlay.overlay
    modal: true
    focus: true
    padding: Theme.spaceM
    closePolicy: dismissible ? (Popup.CloseOnEscape | Popup.CloseOnPressOutside) : Popup.CloseOnEscape
    implicitWidth: preferredWidth
    width: Math.min(preferredWidth, parent ? parent.width - Theme.pageMargin * 2 : preferredWidth)

    Overlay.modal: Rectangle {
        color: Theme.scrim
        Behavior on color { ColorAnimation { duration: Theme.durationFast } }
    }

    enter: Transition {
        NumberAnimation {
            property: "opacity"
            from: 0
            to: 1
            duration: Theme.reduceMotion ? Theme.durationFast : 200
            easing.type: Easing.OutCubic
        }
    }
    exit: Transition {
        NumberAnimation {
            property: "opacity"
            from: 1
            to: 0
            duration: Theme.durationFast
            easing.type: Easing.OutCubic
        }
    }

    background: Rectangle {
        color: Theme.surface0
        radius: Theme.cardRadius
        border.width: 1
        border.color: Theme.surface1
        Behavior on color { ColorAnimation { duration: Theme.durationFast } }
    }

    contentItem: ColumnLayout {
        spacing: Theme.spaceM

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceM
            visible: root.title.length > 0 || root.showCloseButton

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                visible: root.title.length > 0

                Text {
                    Layout.fillWidth: true
                    text: root.title
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.dialogTitleSize
                    font.weight: Font.DemiBold
                    wrapMode: Text.WordWrap
                }

                Text {
                    Layout.fillWidth: true
                    visible: root.subtitle.length > 0
                    text: root.subtitle
                    color: Theme.subtext
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.bodySize
                    wrapMode: Text.WordWrap
                }
            }

            AppButton {
                visible: root.showCloseButton
                text: qsTranslate("AppDialog", "Close")
                quiet: true
                accessibleText: qsTranslate("AppDialog", "Close dialog")
                onClicked: root.close()
            }
        }

        ColumnLayout {
            id: body
            Layout.fillWidth: true
            spacing: Theme.spaceM
        }
    }
}
