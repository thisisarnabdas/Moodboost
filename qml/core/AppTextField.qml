pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic

TextField {
    id: root

    property string accessibleText: ""

    implicitHeight: Math.max(Theme.inputMinHeight, contentHeight + topPadding + bottomPadding)
    leftPadding: 12
    rightPadding: 12
    topPadding: 8
    bottomPadding: 8
    color: enabled ? Theme.text : Theme.subtext
    placeholderTextColor: Theme.subtext
    selectionColor: Theme.accent
    selectedTextColor: Theme.onAccent
    font.family: Theme.fontFamily
    font.pixelSize: Theme.bodySize
    selectByMouse: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: accessibleText.length > 0 ? accessibleText : placeholderText

    background: Rectangle {
        id: bg
        implicitWidth: 180
        implicitHeight: Theme.inputMinHeight
        radius: Theme.inputRadius
        color: root.enabled ? Theme.surface0 : Theme.alpha(Theme.surface0, 0.6)
        border.width: root.activeFocus ? 2 : 1
        border.color: root.activeFocus
                      ? Theme.accent
                      : (root.hovered ? Theme.overlay : Theme.surface1)
        Behavior on border.color { ColorAnimation { duration: Theme.durationFast } }

        Rectangle {
            visible: root.activeFocus
            anchors.fill: parent
            anchors.margins: -3
            radius: Theme.inputRadius + 3
            color: "transparent"
            border.width: Theme.focusRingWidth
            border.color: Theme.alpha(Theme.accent, 0.45)
        }
    }
}
