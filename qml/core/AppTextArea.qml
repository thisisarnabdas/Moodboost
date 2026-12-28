pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic

ScrollView {
    id: root

    property alias textArea: area
    property alias text: area.text
    property alias placeholderText: area.placeholderText
    property alias readOnly: area.readOnly
    property alias textFormat: area.textFormat
    property string accessibleText: placeholderText
    property int preferredHeight: 96
    property alias horizontalAlignment: area.horizontalAlignment
    signal edited()

    implicitWidth: 260
    implicitHeight: preferredHeight
    contentWidth: availableWidth
    clip: true
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
    ScrollBar.vertical.policy: ScrollBar.AsNeeded

    TextArea {
        id: area
        color: root.enabled ? Theme.text : Theme.subtext
        placeholderTextColor: Theme.subtext
        selectionColor: Theme.accent
        selectedTextColor: Theme.onAccent
        font.family: Theme.fontFamily
        font.pixelSize: Theme.bodySize
        wrapMode: TextEdit.Wrap
        selectByMouse: true
        focusPolicy: Qt.StrongFocus
        onTextEdited: root.edited()
        Accessible.name: root.accessibleText
        background: Rectangle {
            radius: Theme.inputRadius
            color: root.enabled ? Theme.surface0 : Theme.alpha(Theme.surface0, 0.6)
            border.width: area.activeFocus ? 2 : 1
            border.color: area.activeFocus ? Theme.accent : Theme.surface1
            Behavior on border.color { ColorAnimation { duration: Theme.durationFast } }

            Rectangle {
                visible: area.activeFocus
                anchors.fill: parent
                anchors.margins: -3
                radius: Theme.inputRadius + 3
                color: "transparent"
                border.width: Theme.focusRingWidth
                border.color: Theme.alpha(Theme.accent, 0.45)
            }
        }
    }
}
