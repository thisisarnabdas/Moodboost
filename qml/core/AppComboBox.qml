pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic

ComboBox {
    id: root

    property string accessibleText: ""

    implicitWidth: 220
    implicitHeight: Theme.inputMinHeight
    font.family: Theme.fontFamily
    font.pixelSize: Theme.bodySize
    focusPolicy: Qt.StrongFocus
    Accessible.name: accessibleText.length > 0 ? accessibleText : (root.currentText.length > 0 ? root.currentText : qsTranslate("AppComboBox", "Select option"))
    palette.window: Theme.surface0
    palette.windowText: Theme.text
    palette.base: Theme.surface0
    palette.alternateBase: Theme.mantle
    palette.text: Theme.text
    palette.button: Theme.surface0
    palette.buttonText: Theme.text
    palette.brightText: Theme.text
    palette.light: Theme.surface1
    palette.midlight: Theme.surface1
    palette.mid: Theme.surface1
    palette.dark: Theme.overlay
    palette.shadow: Theme.scrim
    palette.highlight: Theme.accentSoft
    palette.highlightedText: Theme.text
    palette.placeholderText: Theme.subtext

    background: Rectangle {
        radius: Theme.inputRadius
        color: root.enabled ? Theme.surface0 : Theme.alpha(Theme.surface0, 0.6)
        border.width: root.activeFocus || root.popup.visible ? 2 : 1
        border.color: root.activeFocus || root.popup.visible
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

    contentItem: Text {
        leftPadding: 12
        rightPadding: root.indicator.width + 12
        text: root.displayText
        color: root.enabled ? Theme.text : Theme.subtext
        font: root.font
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    indicator: Text {
        x: root.width - width - 12
        y: (root.height - height) / 2
        text: "\u25BE"
        color: Theme.subtext
        font.family: Theme.fontFamily
        font.pixelSize: Theme.bodySize
    }

    delegate: ItemDelegate {
        id: option
        required property int index
        required property var modelData

        width: ListView.view ? ListView.view.width : root.width
        height: Theme.buttonMinHeight
        highlighted: root.highlightedIndex === option.index
        font.family: Theme.fontFamily
        font.pixelSize: Theme.bodySize
        text: root.textRole.length > 0 && option.modelData && option.modelData[root.textRole] !== undefined
              ? option.modelData[root.textRole]
              : (option.modelData !== undefined && option.modelData !== null ? String(option.modelData) : "")

        contentItem: Text {
            text: option.text
            color: Theme.text
            font: option.font
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }

        background: Rectangle {
            radius: 8
            color: option.highlighted ? Theme.accentSoft : (option.hovered ? Theme.surface1 : "transparent")
            Behavior on color { ColorAnimation { duration: Theme.durationFast } }
        }
    }
}
