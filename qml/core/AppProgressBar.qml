pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic

ProgressBar {
    id: root

    property string accessibleText: ""

    implicitWidth: 200
    implicitHeight: 8
    Accessible.name: accessibleText

    background: Rectangle {
        implicitWidth: 200
        implicitHeight: 8
        radius: 4
        color: Theme.surface1
    }

    contentItem: Item {
        id: content
        implicitWidth: 200
        implicitHeight: 8
        clip: true

        Rectangle {
            id: bar
            height: parent.height
            radius: 4
            color: root.enabled ? Theme.accent : Theme.overlay
            width: root.indeterminate ? parent.width * 0.32 : parent.width * Math.max(0, Math.min(1, root.visualPosition))
            x: root.indeterminate ? 0 : 0
            visible: !root.indeterminate || root.visible

            NumberAnimation on x {
                running: root.indeterminate && root.visible
                loops: Animation.Infinite
                from: -bar.width
                to: content.width
                duration: 1500
                easing.type: Easing.InOutSine
            }
        }
    }
}
