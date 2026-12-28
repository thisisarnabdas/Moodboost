pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Button {
    id: root

    property bool primary: false
    property bool danger: false
    property bool selected: false
    property bool quiet: false
    property string iconSource: ""
    // Android mood-cell style: emoji above label in a 72px, radius-14 cell.
    property bool moodCell: false
    property string emoji: ""
    property string tooltip: ""
    property string accessibleText: ""
    readonly property bool filled: root.primary || root.danger

    implicitWidth: Math.max(48, contentRow.implicitWidth + leftPadding + rightPadding)
    // Android Material pill buttons: ~48px tall, fully rounded ends.
    implicitHeight: root.moodCell ? 72
                                  : Math.max(48, contentRow.implicitHeight + topPadding + bottomPadding)
    leftPadding: root.moodCell ? 0 : 24
    rightPadding: root.moodCell ? 0 : 24
    topPadding: root.moodCell ? 0 : 12
    bottomPadding: root.moodCell ? 0 : 12
    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    font.family: Theme.fontFamily
    font.pixelSize: Theme.bodySize
    font.weight: Font.Medium
    scale: pressed && !Theme.reduceMotion ? Theme.pressedScale : 1.0
    Accessible.role: Accessible.Button
    Accessible.name: accessibleText.length > 0
                     ? accessibleText
                     : (text.length > 0 ? text : tooltip)

    Behavior on scale {
        NumberAnimation { duration: 100; easing.type: Easing.OutCubic }
    }

    contentItem: Item {
        implicitWidth: root.moodCell ? moodColumn.implicitWidth : contentRow.implicitWidth
        implicitHeight: root.moodCell ? moodColumn.implicitHeight : contentRow.implicitHeight

        Column {
            id: moodColumn
            visible: root.moodCell
            anchors.centerIn: parent
            spacing: 2

            Text {
                text: root.emoji
                font.pixelSize: 26
                anchors.horizontalCenter: parent.horizontalCenter
            }

            Text {
                text: root.text
                color: Theme.text
                font.pixelSize: 12
                anchors.horizontalCenter: parent.horizontalCenter
            }
        }

        RowLayout {
            id: contentRow
            visible: !root.moodCell
            anchors.centerIn: parent
            spacing: Theme.spaceS

            AppIcon {
                visible: root.iconSource.length > 0
                source: root.iconSource
                color: !root.enabled ? Theme.subtext : (root.filled ? Theme.onAccent : ((root.quiet && !root.selected && !root.checked) ? Theme.accent : Theme.text))
                Layout.preferredWidth: 18
                Layout.preferredHeight: 18
            }

            Text {
                visible: root.text.length > 0
                text: root.text
                color: !root.enabled ? Theme.subtext : (root.filled ? Theme.onAccent : ((root.quiet && !root.selected && !root.checked) ? Theme.accent : Theme.text))
                font: root.font
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                wrapMode: Text.WordWrap
                Behavior on color { ColorAnimation { duration: Theme.durationFast } }
            }
        }
    }

    background: Rectangle {
        id: bg
        implicitWidth: root.implicitWidth
        implicitHeight: root.implicitHeight
        radius: root.moodCell ? 14 : height / 2
        color: !root.enabled && root.filled
               ? Theme.surface2
               : root.primary
               ? (root.pressed ? Qt.darker(Theme.accentHover, 1.08) : (root.hovered ? Theme.accentHover : Theme.accent))
               : root.danger
                 ? (root.hovered || root.pressed ? Qt.darker(Theme.red, 1.08) : Theme.red)
                 : (root.checked || root.selected)
                   ? Theme.accentSoft
                   : root.quiet
                     ? (root.pressed ? Theme.alpha(Theme.accent, 0.16)
                                     : (root.hovered ? Theme.alpha(Theme.accent, 0.08) : "transparent"))
                     : (root.pressed || root.moodCell ? Theme.surface2 : (root.hovered ? Theme.surface1 : Theme.surface0))
        border.width: root.filled ? 0
                      : (root.checked || root.selected) ? 2
                      : root.moodCell ? 1
                      : root.quiet ? 0 : 1
        border.color: root.filled ? "transparent"
                      : (root.checked || root.selected) ? Theme.accent
                      : root.quiet ? "transparent" : Theme.surface1
        opacity: root.enabled || root.filled ? 1.0 : 0.38
        Behavior on color { ColorAnimation { duration: Theme.durationFast } }
        Behavior on border.color { ColorAnimation { duration: Theme.durationFast } }

        Rectangle {
            visible: root.activeFocus
            anchors.fill: parent
            anchors.margins: -3
            radius: root.moodCell ? 17 : (height + 6) / 2
            color: "transparent"
            border.width: Theme.focusRingWidth
            border.color: Theme.accent
        }
    }

    ToolTip.visible: hovered && tooltip.length > 0
    ToolTip.text: tooltip
    ToolTip.delay: 500
    ToolTip.timeout: 5000

    HoverHandler {
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }
}
