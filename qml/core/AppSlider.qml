pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic

Slider {
    id: root

    property string accessibleText: ""

    implicitWidth: 200
    implicitHeight: 32
    focusPolicy: Qt.StrongFocus
    Accessible.name: accessibleText
    palette.window: Theme.accent
    palette.windowText: Theme.text

    background: Rectangle {
        x: root.leftPadding
        y: root.topPadding + (root.availableHeight - height) / 2
        width: root.availableWidth
        height: 6
        radius: 3
        color: Theme.surface1

        Rectangle {
            width: root.visualPosition * parent.width
            height: parent.height
            radius: 3
            color: root.enabled ? Theme.accent : Theme.overlay
            Behavior on color { ColorAnimation { duration: Theme.durationFast } }
        }
    }

    handle: Rectangle {
        x: root.leftPadding + root.visualPosition * (root.availableWidth - width)
        y: root.topPadding + (root.availableHeight - height) / 2
        implicitWidth: 20
        implicitHeight: 20
        radius: 10
        color: root.pressed ? Theme.accentHover : (root.hovered ? Theme.accentHover : Theme.accent)
        border.width: 1
        border.color: Theme.alpha(Theme.onAccent, 0.25)
        Behavior on color { ColorAnimation { duration: Theme.durationFast } }

        Rectangle {
            visible: root.activeFocus
            anchors.fill: parent
            anchors.margins: -4
            radius: width / 2
            color: "transparent"
            border.width: Theme.focusRingWidth
            border.color: Theme.accent
        }
    }
}
