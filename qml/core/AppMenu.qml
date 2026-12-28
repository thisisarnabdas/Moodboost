pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic

Menu {
    id: root

    implicitWidth: 280
    topPadding: 6
    bottomPadding: 6
    palette.window: Theme.surface0
    palette.windowText: Theme.text
    palette.base: Theme.surface0
    palette.text: Theme.text
    palette.button: Theme.surface0
    palette.buttonText: Theme.text
    palette.highlight: Theme.accentSoft
    palette.highlightedText: Theme.text
    palette.light: Theme.surface1
    palette.midlight: Theme.surface1
    palette.mid: Theme.surface1
    palette.dark: Theme.overlay
    palette.shadow: Theme.scrim

    background: Rectangle {
        implicitWidth: 280
        color: Theme.surface0
        radius: 10
        border.width: 1
        border.color: Theme.surface1
    }
}
