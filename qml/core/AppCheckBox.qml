pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic

CheckBox {
    id: root

    property string accessibleText: ""
    property bool wrapText: true

    implicitHeight: Math.max(32, contentItem.implicitHeight + topPadding + bottomPadding)
    spacing: Theme.spaceS
    padding: 0
    focusPolicy: Qt.StrongFocus
    font.family: Theme.fontFamily
    font.pixelSize: Theme.bodySize
    Accessible.name: accessibleText.length > 0 ? accessibleText : text

    // Android simple toggle: teal pill track, plain thumb, no tickmark.
    indicator: Rectangle {
        implicitWidth: 52
        implicitHeight: 32
        x: 0
        y: (root.height - height) / 2
        radius: height / 2
        color: root.checked ? Theme.accent : Theme.surface2
        border.width: root.checked ? 0 : 2
        border.color: root.activeFocus ? Theme.accent : Theme.overlay
        opacity: root.enabled ? 1.0 : 0.38
        Behavior on color { ColorAnimation { duration: Theme.durationFast } }
        Behavior on border.color { ColorAnimation { duration: Theme.durationFast } }

        Rectangle {
            width: root.checked ? 24 : 16
            height: width
            radius: width / 2
            x: root.checked ? parent.width - width - 4 : 8
            anchors.verticalCenter: parent.verticalCenter
            color: root.checked ? (Theme.dark ? Theme.crust : Theme.onAccent) : Theme.overlay
            Behavior on x { NumberAnimation { duration: Theme.durationFast; easing.type: Easing.OutCubic } }
            Behavior on width { NumberAnimation { duration: Theme.durationFast } }
            Behavior on color { ColorAnimation { duration: Theme.durationFast } }
        }

        Rectangle {
            visible: root.activeFocus
            anchors.fill: parent
            anchors.margins: -3
            radius: (height + 6) / 2
            color: "transparent"
            border.width: Theme.focusRingWidth
            border.color: Theme.alpha(Theme.accent, 0.45)
        }
    }

    contentItem: Text {
        leftPadding: root.indicator.width + root.spacing
        text: root.text
        color: root.enabled ? Theme.text : Theme.subtext
        font: root.font
        verticalAlignment: Text.AlignVCenter
        wrapMode: root.wrapText ? Text.WordWrap : Text.NoWrap
    }
}
