pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Button {
    id: root

    required property string label
    required property string iconSource
    property bool selected: false

    implicitHeight: 44
    leftPadding: 12
    rightPadding: 12
    topPadding: 8
    bottomPadding: 8
    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    Accessible.role: Accessible.PageTab
    Accessible.name: label
    Accessible.checkable: true
    Accessible.checked: selected

    contentItem: Item {
        implicitHeight: contentRow.implicitHeight
        implicitWidth: contentRow.implicitWidth

        RowLayout {
            id: contentRow
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8

            AppIcon {
                source: root.iconSource
                color: Theme.text
                Layout.preferredWidth: 18
                Layout.preferredHeight: 18
                Layout.alignment: Qt.AlignVCenter
            }

            Text {
                Layout.fillWidth: true
                text: root.label
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                font.weight: root.selected || root.checked ? Font.DemiBold : Font.Medium
                wrapMode: Text.NoWrap
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
                Behavior on color { ColorAnimation { duration: Theme.durationFast } }
            }
        }
    }

    background: Rectangle {
        radius: Theme.buttonRadius
        color: root.selected || root.checked
               ? Theme.accentSoft
               : root.down ? Theme.surface1 : (root.hovered ? Theme.alpha(Theme.surface0, 0.8) : "transparent")
        border.width: root.activeFocus ? Theme.focusRingWidth : 0
        border.color: Theme.accent
        Behavior on color { ColorAnimation { duration: Theme.durationFast } }
    }

    HoverHandler {
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }
}
